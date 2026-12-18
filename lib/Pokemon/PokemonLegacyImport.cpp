#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)
#include "PokemonLegacyImport.h"

#include "PokemonGame.h"
#include "PokemonSaveBytes.h"
#include "PokemonSaveCodec.h"

namespace pokemon {
namespace {
using save::read16;
using save::read32;
constexpr size_t HEADER = 24, RECORD = 48, EVENT = 10;

struct Legacy {
  LegacySavePreview preview;
  const uint8_t* party = nullptr;
  const uint8_t* tail = nullptr;
  const uint8_t* records = nullptr;
  uint32_t count = 0;
  uint16_t starter = 0;
  PokedexBits seen{}, caught{};

  uint8_t slotFor(uint32_t id) const {
    for (uint8_t i = 0; i < preview.partyCount; ++i)
      if (read32(party + 4 * i) == id) return i;
    return PARTY_SIZE;
  }
};

uint16_t starterFor(uint16_t species) {
  if (species >= 1 && species <= 9) return 1 + 3 * ((species - 1) / 3);
  if (species == 25 || species == 26) return 25;
  return 0;
}
uint8_t levelFor(uint32_t xp) {
  uint8_t level = 1;
  while (level < 100 && xp >= xpRequired(level + 1)) ++level;
  return level;
}

bool validEvents(const uint8_t* event, const uint8_t* end) {
  bool empty = false;
  for (; event < end; event += EVENT) {
    const auto id = read32(event);
    const auto species = read16(event + 4);
    const auto level = event[6], item = event[8], kind = event[9];
    if (kind && empty) return false;
    if (kind == 1) {
      if (id || item || !level || level > 100 || !validGender(species, static_cast<Gender>(event[7]))) return false;
    } else {
      if (level || event[7]) return false;
      if (!kind) {
        if (id || species || item) return false;
        empty = true;
      } else if (kind == 2) {
        if (id || species || !item || item > 6) return false;
      } else if (kind != 3 || !id || !speciesData(species) || item)
        return false;
    }
  }
  return true;
}

// Check every reference, count and record before touching the destination or drawing IVs.
LegacySaveStatus parse(const uint8_t* bytes, size_t length, Legacy& out) {
  if (!bytes || length < HEADER + 4 || std::memcmp(bytes, "PKV2", 4)) return LegacySaveStatus::Absent;
  const auto version = read16(bytes + 4);
  const size_t stateSize = version == 2 ? 116 : 96;
  out.count = read32(bytes + 16);
  auto& p = out.preview;
  p.sequence = read32(bytes + 8);
  if ((version != 1 && version != 2) || read16(bytes + 6) != HEADER || !p.sequence || read16(bytes + 12) != stateSize ||
      read16(bytes + 14) != RECORD || length < HEADER + stateSize + 4)
    return LegacySaveStatus::Absent;
  const size_t availableRecords = (length - HEADER - stateSize - 4) / RECORD;
  if (out.count > availableRecords || read32(bytes + 20) != stateSize + RECORD * out.count ||
      length != HEADER + stateSize + RECORD * out.count + 4 ||
      read32(bytes + length - 4) != save::crc32(bytes, length - 4))
    return LegacySaveStatus::Absent;
  out.party = bytes + HEADER;
  out.records = out.party + stateSize;
  const auto* tail = out.tail = out.records - 62;
  if (!validEvents(out.party + PARTY_SIZE * 4, tail) || read32(tail + 54) != p.sequence || tail[58] >= 60 ||
      tail[59] > 5 || tail[60] > 19 || tail[61] > 3)
    return LegacySaveStatus::Absent;
  bool incompatible = out.count > PARTY_SIZE + BOX_SIZE;
  for (unsigned i = 0; i < 6; ++i)
    if (read16(tail + 2 * i) > UINT8_MAX) incompatible = true;
  std::memcpy(out.seen.data(), tail + 12, out.seen.size());
  std::memcpy(out.caught.data(), tail + 31, out.caught.size());
  if (!validPokedex(out.seen, out.caught)) return LegacySaveStatus::Absent;
  for (uint16_t id = 1; id <= KANTO_SPECIES_COUNT; ++id) p.caughtCount += isSpeciesMarked(out.caught, id);
  p.lifetimeMinutes = read32(tail + 50);
  for (uint8_t i = 0; i < PARTY_SIZE; ++i) {
    const auto id = read32(out.party + 4 * i);
    if (!id) continue;
    if (p.partyCount != i || out.slotFor(id) != PARTY_SIZE) return LegacySaveStatus::Absent;
    ++p.partyCount;
  }
  if (!p.partyCount || out.count < p.partyCount) return LegacySaveStatus::Absent;
  if (out.count - p.partyCount > BOX_SIZE) incompatible = true;
  uint8_t matched = 0;
  for (const auto* r = out.records; r < bytes + length - 4; r += RECORD) {
    const auto id = read32(r), xp = read32(r + 4);
    const auto species = read16(r + 8);
    if (!id || !r[10] || r[10] > 100 || xp < xpRequired(r[10]) || xp > xpRequired(100) ||
        !validGender(species, static_cast<Gender>(r[11])) || !isSpeciesMarked(out.caught, species) ||
        (r[12] != 1 && r[12] != 2) || (r[13] & ~3) || r[46] || r[47])
      return LegacySaveStatus::Absent;
    for (const auto* prev = out.records; prev < r; prev += RECORD)
      if (read32(prev) == id) return LegacySaveStatus::Absent;
    if (r[12] == 2) {
      if (out.starter) return LegacySaveStatus::Absent;
      out.starter = starterFor(species);
      if (!out.starter) return LegacySaveStatus::Absent;
    }
    const auto slot = out.slotFor(id);
    if (slot < PARTY_SIZE) ++matched;
    if (!slot) {
      p.leadSpeciesId = species;
      p.leadLevel = levelFor(xp);
    }
  }
  // A released starter has no record. Recover its line from the permanent dex.
  if (!out.starter) {
    for (uint16_t id : {1, 4, 7, 25})
      if (isSpeciesMarked(out.caught, id)) {
        out.starter = id;
        break;
      }
  }
  if (!out.starter || matched != p.partyCount) return LegacySaveStatus::Absent;
  return incompatible ? LegacySaveStatus::Incompatible : LegacySaveStatus::Ready;
}
}  // namespace

LegacySaveStatus inspectLegacySave(const uint8_t* bytes, size_t length, LegacySavePreview& preview) {
  Legacy source;
  const auto status = parse(bytes, length, source);
  if (status == LegacySaveStatus::Ready || status == LegacySaveStatus::Incompatible) preview = source.preview;
  return status;
}

bool peekLegacySave(const uint8_t* bytes, size_t length, LegacySavePreview& preview) {
  return inspectLegacySave(bytes, length, preview) == LegacySaveStatus::Ready;
}

bool importLegacySave(const uint8_t* bytes, size_t length, PokemonState& state, RandomSource& rng) {
  Legacy source;
  if (!rng.below || parse(bytes, length, source) != LegacySaveStatus::Ready) return false;
  save::reset(state);
  state.starterSpeciesId = source.starter;
  state.party.count = source.preview.partyCount;
  state.seen = source.seen;
  state.caught = source.caught;
  state.readingMinutes = source.preview.lifetimeMinutes;
  for (unsigned i = 0; i < 6; ++i) state.bag.counts[i + 1] = read16(source.tail + 2 * i);
  state.bag[BagItem::PokeBall] = 10;
  state.bag[BagItem::Potion] = 2;
  for (uint32_t i = 0; i < source.count; ++i) {
    const auto* r = source.records + RECORD * i;
    const auto slot = source.slotFor(read32(r));
    auto& p = slot < PARTY_SIZE ? state.party.members[slot] : state.box.members[state.box.count++];
    const auto xp = read32(r + 4);
    if (!createRecord(p, read16(r + 8), levelFor(xp), rng)) return false;
    p.gender = static_cast<Gender>(r[11]);
    p.totalXp = xp;
    std::memcpy(p.nickname, r + 14, sizeof(p.nickname));
  }
  return validSaveState(state);
}
}  // namespace pokemon
#endif
