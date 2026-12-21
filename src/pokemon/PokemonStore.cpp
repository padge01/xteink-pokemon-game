#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonStore.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <PokemonSaveBytes.h>

namespace pokemon {
namespace {
constexpr auto SLEEP_CARD = "/.crosspoint/pokemon-sleep";
constexpr auto SLOT_FILE = "/.crosspoint/pokemon-slot";
constexpr auto RECAP_FILE = "/.crosspoint/pokemon-recap";
constexpr const char* SLOT_FILES[SAVE_SLOT_COUNT][2] = {
    {"/.crosspoint/pokemon-save-a.bin", "/.crosspoint/pokemon-save-b.bin"},
    {"/.crosspoint/pokemon-save2-a.bin", "/.crosspoint/pokemon-save2-b.bin"},
    {"/.crosspoint/pokemon-save3-a.bin", "/.crosspoint/pokemon-save3-b.bin"},
};
constexpr const char* LEGACY[] = {"/.crosspoint/pokemon-a.bin", "/.crosspoint/pokemon-b.bin"};

// One transient 16 KiB buffer shared by both slots and read-back, off the task stack.
std::unique_ptr<uint8_t[]> scratch() {
  auto bytes = makeUniqueNoThrow<uint8_t[]>(MAX_SAVE_BYTES);
  if (!bytes) LOG_ERR("PKMN", "Cannot allocate %zu save bytes", MAX_SAVE_BYTES);
  return bytes;
}

enum class ReadStatus : uint8_t { Absent, Ok, Oversized, Error };

// An I/O failure or oversized file must never authorize replacing an unread slot.
ReadStatus readFile(const char* path, uint8_t* bytes, size_t& length) {
  length = 0;
  if (!Storage.ready()) {
    LOG_ERR("PKMN", "SD unavailable");
    return ReadStatus::Error;
  }
  if (!Storage.exists(path)) return ReadStatus::Absent;
  FsFile file;
  if (!Storage.openFileForRead("PKMN", path, file)) {
    LOG_ERR("PKMN", "Cannot open %s", path);
    return ReadStatus::Error;
  }
  const auto size = file.fileSize64();
  if (size > MAX_SAVE_BYTES) {
    const bool ok = file.read(bytes, 6) == 6;
    if (!file.close() || !ok) {
      LOG_ERR("PKMN", "Cannot read oversized header %s", path);
      return ReadStatus::Error;
    }
    length = 6;
    LOG_ERR("PKMN", "Oversized save %s (%llu bytes)", path, static_cast<unsigned long long>(size));
    return ReadStatus::Oversized;
  }
  length = static_cast<size_t>(size);
  const bool ok = !length || file.read(bytes, length) == static_cast<int>(length);
  if (!file.close() || !ok) {
    LOG_ERR("PKMN", "Cannot read %s", path);
    return ReadStatus::Error;
  }
  if (!length) LOG_ERR("PKMN", "Invalid size for %s", path);
  return ReadStatus::Ok;
}

bool isKnownOldOrCorruptCurrent(const uint8_t* bytes, size_t length, bool oversized) {
  if (length < 6) return !oversized;
  if (std::memcmp(bytes, "PKSV", 4) != 0) return !oversized;
  return save::read16(bytes + 4) <= 3;
}

bool readCurrent(uint8_t slotIndex, uint8_t bank, uint8_t* bytes, size_t& length, SaveHeader& header,
                 bool loading = false, bool* sawOversizedProtected = nullptr) {
  const char* path = SLOT_FILES[slotIndex][bank];
  const auto status = readFile(path, bytes, length);
  if (status == ReadStatus::Error) return false;
  header = {};
  if (status == ReadStatus::Absent) return true;
  if (status == ReadStatus::Oversized) {
    const bool safeToReplace = isKnownOldOrCorruptCurrent(bytes, length, true);
    if (!safeToReplace && sawOversizedProtected) *sawOversizedProtected = true;
    // On load, skip the oversized slot so another valid v1/v2 slot can still load.
    // On save, refuse to overwrite future versions or unprovable oversized files.
    return loading || safeToReplace;
  }
  if (!length || inspectSave(bytes, length, header)) return true;
  LOG_ERR("PKMN", "Invalid save header or checksum in %s", path);
  // Leave future formats untouched.
  return loading || isKnownOldOrCorruptCurrent(bytes, length, false);
}

bool same(const SaveHeader& a, const SaveHeader& b) { return a.generation == b.generation && a.crc == b.crc; }

bool isOversizedLegacyHeader(const uint8_t* bytes, size_t length) {
  return length >= 6 && std::memcmp(bytes, "PKV2", 4) == 0 &&
         (save::read16(bytes + 4) == 1 || save::read16(bytes + 4) == 2);
}

LegacySaveStatus legacy(LegacySavePreview& preview, PokemonState* state, RandomSource* rng, uint32_t expectedSequence) {
  auto bytes = scratch();
  if (!bytes) return LegacySaveStatus::ReadError;
  LegacySavePreview bestImportable{};
  LegacySavePreview bestIncompatible{};
  uint32_t highestValidSequence = 0;
  bool highestValidIncompatible = false;
  bool sawOversizedIncompatible = false;
  uint8_t chosen = 0;
  size_t n = 0;
  for (uint8_t i = 0; i < 2; ++i) {
    const auto status = readFile(LEGACY[i], bytes.get(), n);
    if (status == ReadStatus::Error) return LegacySaveStatus::ReadError;
    if (status == ReadStatus::Absent) continue;
    if (status == ReadStatus::Oversized) {
      if (isOversizedLegacyHeader(bytes.get(), n)) {
        sawOversizedIncompatible = true;
      } else {
        LOG_ERR("PKMN", "Oversized non-legacy file %s", LEGACY[i]);
      }
      continue;
    }
    if (!n) continue;
    LegacySavePreview candidate;
    const auto inspected = pokemon::inspectLegacySave(bytes.get(), n, candidate);
    if (inspected == LegacySaveStatus::Ready) {
      if (candidate.sequence > bestImportable.sequence) {
        bestImportable = candidate;
        chosen = i;
      }
      if (candidate.sequence > highestValidSequence) {
        highestValidSequence = candidate.sequence;
        highestValidIncompatible = false;
      }
    } else if (inspected == LegacySaveStatus::Incompatible) {
      if (candidate.sequence > bestIncompatible.sequence) bestIncompatible = candidate;
      if (candidate.sequence > highestValidSequence) {
        highestValidSequence = candidate.sequence;
        highestValidIncompatible = true;
      }
    } else {
      LOG_ERR("PKMN", "Invalid legacy file %s", LEGACY[i]);
    }
  }
  if (!bestImportable.sequence) {
    if (bestIncompatible.sequence || sawOversizedIncompatible) {
      preview = bestIncompatible;
      return LegacySaveStatus::Incompatible;
    }
    return LegacySaveStatus::Absent;
  }
  const auto resultStatus = (highestValidIncompatible || sawOversizedIncompatible) ? LegacySaveStatus::OlderSnapshotOnly
                                                                                   : LegacySaveStatus::Ready;
  if (state) {
    if (expectedSequence && bestImportable.sequence != expectedSequence) {
      LOG_ERR("PKMN", "Legacy save sequence changed (%u != %u)", bestImportable.sequence, expectedSequence);
      return LegacySaveStatus::ReadError;
    }
    if (readFile(LEGACY[chosen], bytes.get(), n) != ReadStatus::Ok || !n ||
        save::read32(bytes.get() + 8) != bestImportable.sequence || !importLegacySave(bytes.get(), n, *state, *rng)) {
      LOG_ERR("PKMN", "Cannot convert legacy save");
      return LegacySaveStatus::ReadError;
    }
  }
  preview = bestImportable;
  return resultStatus;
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

uint8_t PokemonStore::activeSlot() {
  if (!Storage.ready() || !Storage.exists(SLOT_FILE)) return 0;
  FsFile file;
  if (!Storage.openFileForRead("PKMN", SLOT_FILE, file)) {
    LOG_ERR("PKMN", "Cannot open %s", SLOT_FILE);
    return 0;
  }
  uint8_t value = 0;
  const bool ok = file.fileSize64() == 1 && file.read(&value, 1) == 1 && value < SAVE_SLOT_COUNT;
  if (!file.close() || !ok) {
    LOG_ERR("PKMN", "Cannot read %s", SLOT_FILE);
    return 0;
  }
  return value;
}

bool PokemonStore::setActiveSlot(uint8_t slot) {
  if (slot >= SAVE_SLOT_COUNT || !Storage.ensureDirectoryExists("/.crosspoint")) return false;
  FsFile file;
  if (!Storage.openFileForWrite("PKMN", SLOT_FILE, file)) {
    LOG_ERR("PKMN", "Cannot open %s for writing", SLOT_FILE);
    return false;
  }
  const bool ok = file.write(&slot, 1) == 1 && file.sync();
  if (!file.close() || !ok) {
    LOG_ERR("PKMN", "Cannot write %s", SLOT_FILE);
    return false;
  }
  return true;
}

bool PokemonStore::peekSlot(uint8_t slot, SaveSlotSummary& out) {
  out = {};
  if (slot >= SAVE_SLOT_COUNT) return false;
  auto bytes = scratch();
  if (!bytes) return false;
  SaveHeader headers[2]{};
  size_t n = 0;
  bool sawOversizedProtected = false;
  if (!readCurrent(slot, 0, bytes.get(), n, headers[0], true, &sawOversizedProtected) ||
      !readCurrent(slot, 1, bytes.get(), n, headers[1], true, &sawOversizedProtected))
    return false;
  uint8_t bank = headers[0].generation > headers[1].generation ? 0 : 1;
  if (!headers[bank].generation) return true;
  auto temp = makeUniqueNoThrow<PokemonState>();
  if (!temp) {
    LOG_ERR("PKMN", "Cannot allocate %zu peek state bytes", sizeof(PokemonState));
    return false;
  }
  for (unsigned pass = 0; pass < 2 && headers[bank].generation; ++pass) {
    if ((pass || !bank) && readFile(SLOT_FILES[slot][bank], bytes.get(), n) != ReadStatus::Ok) return false;
    SaveHeader header;
    uint32_t seed = 0;
    if (decodeSave(bytes.get(), n, *temp, seed, header) && same(header, headers[bank])) {
      if (temp->starterSpeciesId && temp->party.count) {
        out.occupied = true;
        out.leadSpeciesId = temp->party.members[0].speciesId;
        out.leadLevel = temp->party.members[0].level;
        out.badges = temp->battleProgress > GYM_TOWN_COUNT ? GYM_TOWN_COUNT : temp->battleProgress;
        uint16_t caught = 0;
        for (uint16_t id = 1; id <= KANTO_SPECIES_COUNT; ++id) caught += isSpeciesMarked(temp->caught, id);
        out.caught = caught;
        out.readingMinutes = temp->readingMinutes;
      }
      return true;
    }
    bank ^= 1;
  }
  return true;
}

void PokemonStore::loadRecap(uint8_t slot, uint32_t& minutes, uint32_t& xp) {
  minutes = 0;
  xp = 0;
  if (!Storage.ready() || !Storage.exists(RECAP_FILE)) return;
  FsFile file;
  if (!Storage.openFileForRead("PKMN", RECAP_FILE, file)) return;
  uint8_t buf[9]{};
  const bool ok = file.fileSize64() == sizeof(buf) && file.read(buf, sizeof(buf)) == static_cast<int>(sizeof(buf));
  file.close();
  if (!ok || buf[0] != slot) return;
  minutes = save::read32(buf + 1);
  xp = save::read32(buf + 5);
}

void PokemonStore::saveRecap(uint8_t slot, uint32_t minutes, uint32_t xp) {
  if (!Storage.ready() || !Storage.ensureDirectoryExists("/.crosspoint")) return;
  if (!minutes) {
    clearRecap();
    return;
  }
  FsFile file;
  if (!Storage.openFileForWrite("PKMN", RECAP_FILE, file)) return;
  uint8_t buf[9]{};
  buf[0] = slot;
  save::write32(buf + 1, minutes);
  save::write32(buf + 5, xp);
  file.write(buf, sizeof(buf));
  file.sync();
  file.close();
}

void PokemonStore::clearRecap() {
  if (!Storage.ready() || !Storage.exists(RECAP_FILE)) return;
  FsFile file;
  if (!Storage.openFileForWrite("PKMN", RECAP_FILE, file)) return;
  const uint8_t zeros[9]{};
  file.write(zeros, sizeof(zeros));
  file.sync();
  file.close();
}

bool PokemonStore::load(PokemonState& state, uint32_t& rng) {
  loaded_ = false;
  attempted_ = {};
  slotIndex_ = activeSlot();
  auto bytes = scratch();
  size_t n = 0;
  bool sawOversizedProtected = false;
  if (!bytes || !readCurrent(slotIndex_, 0, bytes.get(), n, slots_[0], true, &sawOversizedProtected) ||
      !readCurrent(slotIndex_, 1, bytes.get(), n, slots_[1], true, &sawOversizedProtected))
    return false;
  active_ = slots_[0].generation > slots_[1].generation ? 0 : 1;
  for (unsigned pass = 0; pass < 2 && generation(); ++pass) {
    if ((pass || !active_) && readFile(SLOT_FILES[slotIndex_][active_], bytes.get(), n) != ReadStatus::Ok) return false;
    SaveHeader header;
    uint32_t seed = 0;
    if (decodeSave(bytes.get(), n, state, seed, header) && same(header, slots_[active_])) {
      rng = seed;
      loaded_ = true;
      return true;
    }
    LOG_ERR("PKMN", "Invalid save payload in %s", SLOT_FILES[slotIndex_][active_]);
    active_ ^= 1;
  }
  if (generation() || sawOversizedProtected) return false;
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
  if (!readCurrent(slotIndex_, active_, bytes.get(), n, disk) || !same(disk, slots_[active_]) ||
      !readCurrent(slotIndex_, target, bytes.get(), n, disk) ||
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
  if (!Storage.openFileForWrite("PKMN", SLOT_FILES[slotIndex_][target], file)) {
    LOG_ERR("PKMN", "Cannot write %s", SLOT_FILES[slotIndex_][target]);
    return false;
  }
  attempted_ = {generation() + 1, save::read32(bytes.get() + 14)};
  const bool wrote = file.write(bytes.get(), length) == length && file.sync();
  if (!file.close() || !wrote || !readCurrent(slotIndex_, target, bytes.get(), n, disk) || n != length ||
      !same(disk, attempted_)) {
    LOG_ERR("PKMN", "Write or verification failed for %s", SLOT_FILES[slotIndex_][target]);
    return false;
  }
  slots_[target] = disk;
  active_ = target;
  attempted_ = {};
  return true;
}

LegacySaveStatus PokemonStore::inspectLegacySave(LegacySavePreview& preview) const {
  return legacy(preview, nullptr, nullptr, 0);
}
bool PokemonStore::peekLegacySave(LegacySavePreview& preview) const {
  const auto status = inspectLegacySave(preview);
  return status == LegacySaveStatus::Ready || status == LegacySaveStatus::OlderSnapshotOnly;
}
bool PokemonStore::importLegacySave(PokemonState& state, RandomSource& rng, uint32_t expectedSequence) const {
  LegacySavePreview preview;
  const auto status = legacy(preview, &state, &rng, expectedSequence);
  return status == LegacySaveStatus::Ready || status == LegacySaveStatus::OlderSnapshotOnly;
}
}  // namespace pokemon
#endif
