#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonStore.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <PokemonSaveBytes.h>

namespace pokemon {
namespace {
constexpr auto SLEEP_CARD = "/.crosspoint/pokemon-sleep";
constexpr const char* CURRENT[] = {"/.crosspoint/pokemon-save-a.bin", "/.crosspoint/pokemon-save-b.bin"};
constexpr const char* LEGACY[] = {"/.crosspoint/pokemon-a.bin", "/.crosspoint/pokemon-b.bin"};

// One transient 10 KiB buffer shared by both slots and read-back, off the task stack.
std::unique_ptr<uint8_t[]> scratch() {
  auto bytes = makeUniqueNoThrow<uint8_t[]>(MAX_SAVE_BYTES);
  if (!bytes) LOG_ERR("PKMN", "Cannot allocate %zu save bytes", MAX_SAVE_BYTES);
  return bytes;
}

// An I/O failure must never authorize replacing an unread slot.
bool readFile(const char* path, uint8_t* bytes, size_t& length) {
  length = 0;
  if (!Storage.ready()) {
    LOG_ERR("PKMN", "SD unavailable");
    return false;
  }
  if (!Storage.exists(path)) return true;
  FsFile file;
  if (!Storage.openFileForRead("PKMN", path, file)) {
    LOG_ERR("PKMN", "Cannot open %s", path);
    return false;
  }
  const auto size = file.fileSize64();
  if (size <= MAX_SAVE_BYTES) length = size;
  const bool ok = !length || file.read(bytes, length) == static_cast<int>(length);
  if (!file.close() || !ok) {
    LOG_ERR("PKMN", "Cannot read %s", path);
    return false;
  }
  if (!length) LOG_ERR("PKMN", "Invalid size for %s", path);
  return true;
}

bool readCurrent(uint8_t slot, uint8_t* bytes, size_t& length, SaveHeader& header, bool loading = false) {
  if (!readFile(CURRENT[slot], bytes, length)) return false;
  header = {};
  if (!length || inspectSave(bytes, length, header)) return true;
  LOG_ERR("PKMN", "Invalid save header or checksum in %s", CURRENT[slot]);
  // Leave future formats untouched.
  return loading || length < 6 || std::memcmp(bytes, "PKSV", 4) || save::read16(bytes + 4) <= 1;
}

bool same(const SaveHeader& a, const SaveHeader& b) { return a.generation == b.generation && a.crc == b.crc; }

bool legacy(LegacySavePreview& preview, PokemonState* state, RandomSource* rng) {
  auto bytes = scratch();
  if (!bytes) return false;
  LegacySavePreview best;
  uint8_t chosen = 0;
  size_t n = 0;
  for (uint8_t i = 0; i < 2; ++i) {
    if (!readFile(LEGACY[i], bytes.get(), n)) return false;
    if (!n) continue;
    LegacySavePreview candidate;
    if (!peekLegacySave(bytes.get(), n, candidate)) {
      LOG_ERR("PKMN", "Invalid legacy file %s", LEGACY[i]);
      continue;
    }
    if (candidate.sequence > best.sequence) {
      best = candidate;
      chosen = i;
    }
  }
  if (!best.sequence) return false;
  if (state && (!readFile(LEGACY[chosen], bytes.get(), n) || !importLegacySave(bytes.get(), n, *state, *rng))) {
    LOG_ERR("PKMN", "Cannot convert legacy save");
    return false;
  }
  preview = best;
  return true;
}
}  // namespace

bool PokemonStore::sleepCardEnabled() {
  if (!Storage.ready() || !Storage.exists(SLEEP_CARD)) return false;
  FsFile file;
  if (!Storage.openFileForRead("PKMN", SLEEP_CARD, file)) {
    LOG_ERR("PKMN", "Cannot open %s", SLEEP_CARD);
    return false;
  }
  uint8_t value = 0;
  const bool ok = file.fileSize64() == 1 && file.read(&value, 1) == 1 && value <= 1;
  if (!file.close() || !ok) {
    LOG_ERR("PKMN", "Cannot read %s", SLEEP_CARD);
    return false;
  }
  return value == 1;
}

bool PokemonStore::setSleepCardEnabled(bool enabled) {
  // The Hub only offers this after the save directory has been created.
  FsFile file;
  if (!Storage.openFileForWrite("PKMN", SLEEP_CARD, file)) {
    LOG_ERR("PKMN", "Cannot open %s for writing", SLEEP_CARD);
    return false;
  }
  const uint8_t value = enabled;
  const bool ok = file.write(&value, 1) == 1 && file.sync();
  if (!file.close() || !ok) {
    LOG_ERR("PKMN", "Cannot write %s", SLEEP_CARD);
    return false;
  }
  return true;
}

bool PokemonStore::load(PokemonState& state, uint32_t& rng) {
  loaded_ = false;
  attempted_ = {};
  auto bytes = scratch();
  size_t n = 0;
  if (!bytes || !readCurrent(0, bytes.get(), n, slots_[0], true) || !readCurrent(1, bytes.get(), n, slots_[1], true))
    return false;
  active_ = slots_[0].generation > slots_[1].generation ? 0 : 1;
  for (unsigned pass = 0; pass < 2 && generation(); ++pass) {
    if ((pass || !active_) && !readFile(CURRENT[active_], bytes.get(), n)) return false;
    SaveHeader header;
    uint32_t seed = 0;
    if (decodeSave(bytes.get(), n, state, seed, header) && same(header, slots_[active_])) {
      rng = seed;
      loaded_ = true;
      return true;
    }
    LOG_ERR("PKMN", "Invalid save payload in %s", CURRENT[active_]);
    active_ ^= 1;
  }
  if (generation()) return false;
  save::reset(state);
  loaded_ = true;
  return true;
}

bool PokemonStore::save(const PokemonState& state, uint32_t rng) {
  if (!loaded_ || generation() == UINT32_MAX) {
    LOG_ERR("PKMN", "No writable generation");
    return false;
  }
  auto bytes = scratch();
  if (!bytes) return false;
  const uint8_t target = active_ ^ 1;
  size_t n = 0;
  SaveHeader disk;
  // Reject a stale writer, including an import started before another save appeared.
  if (!readCurrent(active_, bytes.get(), n, disk) || !same(disk, slots_[active_]) ||
      !readCurrent(target, bytes.get(), n, disk) ||
      (disk.generation && !same(disk, slots_[target]) && !same(disk, attempted_))) {
    LOG_ERR("PKMN", "Save slots changed or unreadable");
    return false;
  }
  const size_t length = encodeSave(state, rng, generation() + 1, bytes.get(), MAX_SAVE_BYTES);
  if (!length || !Storage.ensureDirectoryExists("/.crosspoint")) {
    LOG_ERR("PKMN", "Cannot prepare save");
    return false;
  }
  FsFile file;
  if (!Storage.openFileForWrite("PKMN", CURRENT[target], file)) {
    LOG_ERR("PKMN", "Cannot write %s", CURRENT[target]);
    return false;
  }
  attempted_ = {generation() + 1, save::read32(bytes.get() + 14)};
  const bool wrote = file.write(bytes.get(), length) == length && file.sync();
  if (!file.close() || !wrote || !readCurrent(target, bytes.get(), n, disk) || n != length || !same(disk, attempted_)) {
    LOG_ERR("PKMN", "Write or verification failed for %s", CURRENT[target]);
    return false;
  }
  slots_[target] = disk;
  active_ = target;
  attempted_ = {};
  return true;
}

bool PokemonStore::peekLegacySave(LegacySavePreview& preview) const { return legacy(preview, nullptr, nullptr); }
bool PokemonStore::importLegacySave(PokemonState& state, RandomSource& rng) const {
  LegacySavePreview preview;
  return legacy(preview, &state, &rng);
}
}  // namespace pokemon
#endif
