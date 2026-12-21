#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)
#include "PokemonSaveCodec.h"

#include "PokemonGame.h"
#include "PokemonSaveBytes.h"
#include "PokemonTrainers.h"

namespace pokemon {
namespace {
constexpr uint16_t VERSION_V1 = 1;
constexpr uint16_t VERSION_V2 = 2;
constexpr uint16_t VERSION = 3;
constexpr size_t CRC_OFFSET = SAVE_HEADER_BYTES - 4;
uint32_t checksum(const uint8_t* bytes, size_t length) {
  return save::crc32(bytes + SAVE_HEADER_BYTES, length - SAVE_HEADER_BYTES, save::crc32(bytes, CRC_OFFSET));
}

// Use one field list for both directions. Only byte arrays are copied verbatim.
struct Writer {
  uint8_t* next;
  size_t left;
  bool bytes(const void* data, size_t n) {
    if (n > left) return false;
    std::memcpy(next, data, n);
    next += n;
    left -= n;
    return true;
  }
  template <class T>
  bool field(T value) {
    static_assert(sizeof(T) <= 4);
    uint8_t le[4];
    save::write32(le, static_cast<uint32_t>(value));
    return bytes(le, sizeof(T));
  }
  template <class... T>
  bool operator()(T... values) {
    return (field(values) && ...);
  }
};

struct Reader {
  const uint8_t* next;
  size_t left;
  bool bytes(void* data, size_t n) {
    if (n > left) return false;
    std::memcpy(data, next, n);
    next += n;
    left -= n;
    return true;
  }
  template <class T>
  bool field(T& value) {
    static_assert(sizeof(T) <= 4);
    uint8_t le[4]{};
    if (!bytes(le, sizeof(T))) return false;
    if constexpr (std::is_same_v<T, bool>) {
      if (le[0] > 1) return false;
    }
    if constexpr (std::is_same_v<T, int8_t>)
      std::memcpy(&value, le, 1);
    else
      value = static_cast<T>(save::read32(le));
    return true;
  }
  template <class... T>
  bool operator()(T&... values) {
    return (field(values) && ...);
  }
};

template <class IO, class Fighter>
bool moves(IO& io, Fighter& p) {
  for (auto& m : p.moves)
    if (!io(m.moveId, m.currentPp)) return false;
  return true;
}
template <class IO, class Collection>
bool records(IO& io, Collection& c) {
  if (!io(c.count) || c.count > c.members.size()) return false;
  for (uint8_t i = 0; i < c.count; ++i) {
    auto& p = c.members[i];
    if (!io(p.speciesId, p.totalXp, p.hp, p.level, p.gender, p.status, p.statusTurns) ||
        !io.bytes(p.iv.data(), p.iv.size()) || !moves(io, p) || !io(p.pendingMoves) ||
        !io.bytes(p.nickname, sizeof(p.nickname)))
      return false;
  }
  return true;
}
template <class IO, class Fighter>
bool fighter(IO& io, Fighter& f) {
  return io(f.speciesId, f.level, f.currentHp, f.maxHp, f.status, f.statusTurns, f.toxicCounter) && moves(io, f) &&
         io(f.aiSkill, f.attackStage, f.defenseStage, f.specialStage, f.speedStage, f.accuracyStage, f.evasionStage) &&
         io.bytes(f.iv.data(), f.iv.size()) && io.bytes(f.ev.data(), f.ev.size()) &&
         io(f.lastPhysicalDamageTaken, f.focusEnergy, f.mistActive, f.flinched, f.forcedMoveId, f.forcedTurnsRemaining,
            f.invulnerable) &&
         io(f.bideDamageStored, f.bideTurnsRemaining, f.seeded, f.reflectActive, f.lightScreenActive,
            f.disabledMoveSlot, f.disableTurnsRemaining, f.substituteHp, f.lastMoveUsedAgainstMe) &&
         io(f.mimicActive, f.mimicSlot, f.mimicOriginalPp, f.transformed) &&
         io.bytes(f.originalPp.data(), f.originalPp.size()) &&
         io(f.transformedFromSpeciesId, f.conversionType1, f.conversionType2, f.enraged, f.mustRecharge,
            f.trappedTurnsRemaining, f.badgeBoostMask);
}
template <class IO, class State>
bool payload(IO& io, State& s, uint32_t& rng, uint16_t version) {
  auto& m = s.map;
  auto& b = s.savedBattle;
  if (!io(rng, s.bankedMinutes, s.readingMinutes, s.starterSpeciesId, s.battleProgress, s.gauntletRound) ||
      !io(m.area, m.highestUnlockedArea, m.steps, m.bankedSteps, m.camping) ||
      !io.bytes(s.seen.data(), s.seen.size()) || !io.bytes(s.caught.data(), s.caught.size()) ||
      !io.bytes(s.bag.counts.data(), s.bag.counts.size()) || !records(io, s.party) || !records(io, s.box) ||
      !io(s.wildMisses, s.trainerMisses, s.stoneMisses, s.wildCount, s.trainerCount) || s.wildCount > WILD_CAPACITY ||
      s.trainerCount > TRAINER_CAPACITY)
    return false;
  if (version >= VERSION_V2) {
    uint32_t lo = static_cast<uint32_t>(s.defeatedTrainers);
    uint32_t hi = static_cast<uint32_t>(s.defeatedTrainers >> 32);
    if (!io(lo, hi)) return false;
    if constexpr (!std::is_const_v<State>) s.defeatedTrainers = uint64_t(lo) | (uint64_t(hi) << 32);
  } else if constexpr (!std::is_const_v<State>) {
    s.defeatedTrainers = 0;
  }
  for (uint8_t i = 0; i < s.wildCount; ++i) {
    auto& w = s.wild[i];
    if (!io(w.speciesId, w.level, w.gender)) return false;
  }
  for (uint8_t i = 0; i < s.trainerCount; ++i) {
    auto& t = s.trainers[i];
    if (!io(t.seed, t.trainerClass, t.level)) return false;
    if (version >= VERSION_V2) {
      if (!io(t.trainerId)) return false;
    } else if constexpr (!std::is_const_v<State>) {
      t.trainerId = REMATCH_TRAINER_ID;
    }
  }
  if (!io(b.kind)) return false;
  if (b.kind == BattleKind::None) return true;
  if (!io(b.wildGender, b.gymIndex, b.playerSlot, b.foeSlot, b.foeCount, b.participants, b.runAttempts) ||
      b.foeCount > b.team.size())
    return false;
  if (version >= VERSION_V2) {
    if (!io(b.trainerId)) return false;
  } else if constexpr (!std::is_const_v<State>) {
    b.trainerId = REMATCH_TRAINER_ID;
  }
  for (uint8_t i = 0; i < b.foeCount; ++i) {
    auto& foe = b.team[i];
    if (!io(foe.speciesId, foe.level) || !io.bytes(foe.moves.data(), foe.moves.size())) return false;
  }
  return fighter(io, b.player) && fighter(io, b.opponent);
}

bool validLevel(uint8_t level) { return level && level <= 100; }
bool validMove(uint8_t id, uint8_t pp) {
  const auto* data = moveData(id);
  return id ? data && pp <= data->pp : pp == 0;
}
template <class T>
bool validStats(const T& p) {
  for (auto v : p.iv)
    if (v > 15) return false;
  for (auto m : p.moves)
    if (!validMove(m.moveId, m.currentPp)) return false;
  return p.status <= Ailment::Confusion && p.statusTurns <= 7;
}
bool validRecord(const PokemonRecord& p, const PokedexBits& caught) {
  if (!validGender(p.speciesId, p.gender) || !isSpeciesMarked(caught, p.speciesId) || !validLevel(p.level) ||
      p.totalXp < xpRequired(p.level) || p.totalXp > xpRequired(100) ||
      (p.level < 100 && p.totalXp >= xpRequired(p.level + 1)) || p.hp > recordMaxHp(p) || !validStats(p) ||
      p.status == Ailment::Confusion || p.nickname[32])
    return false;
  if (p.pendingMoves) {
    const auto list = learnsetFor(p.speciesId);
    for (unsigned i = 0; i < 16; ++i)
      if ((p.pendingMoves & (1U << i)) && (i >= list.size() || list[i].level > p.level)) return false;
  }
  return true;
}
bool validFighter(const BattleCombatant& f, uint16_t id, uint8_t level) {
  if (!speciesData(f.speciesId) || f.realSpeciesId() != id || f.level != level ||
      f.transformedFromSpeciesId != (f.transformed ? id : 0) || !validStats(f) ||
      f.maxHp != battleMaxHp(baseStatsFor(id)->hp, level, f.iv[0], f.ev[0]) || f.currentHp > f.maxHp ||
      f.disabledMoveSlot >= BATTLE_MOVE_SLOTS || f.mimicSlot >= BATTLE_MOVE_SLOTS || f.forcedMoveId > MOVE_COUNT ||
      f.lastMoveUsedAgainstMe > MOVE_COUNT || f.aiSkill > 3 || f.conversionType1 > PokemonType::Dragon ||
      f.conversionType2 > PokemonType::Dragon || f.badgeBoostMask > 15 || f.substituteHp > f.maxHp ||
      f.forcedTurnsRemaining > 4 || f.bideTurnsRemaining > 3 || f.trappedTurnsRemaining > 5 ||
      f.disableTurnsRemaining > 8)
    return false;
  for (auto stage : {f.attackStage, f.defenseStage, f.specialStage, f.speedStage, f.accuracyStage, f.evasionStage})
    if (stage < -6 || stage > 6) return false;
  return true;
}
bool validBattle(const PokemonState& s) {
  const auto& b = s.savedBattle;
  if (b.kind == BattleKind::None) return !b.foeCount && !b.participants;
  if (b.kind > BattleKind::League || b.playerSlot >= s.party.count || b.foeCount > b.team.size() ||
      b.foeSlot >= b.foeCount || (b.participants >> s.party.count) ||
      (b.player.currentHp && !(b.participants & (1U << b.playerSlot))) || !b.opponent.currentHp)
    return false;
  if (b.kind == BattleKind::Wild) {
    if (b.foeCount != 1 || !validGender(b.team[0].speciesId, b.wildGender)) return false;
  } else if (b.wildGender != Gender::Unknown || b.runAttempts)
    return false;
  if (b.kind == BattleKind::League) {
    if (!gymData(b.gymIndex) || gymTeamFor(b.gymIndex).size() != b.foeCount ||
        (b.gymIndex > GYM_TOWN_COUNT
             ? b.gymIndex != MAP_LEAGUE_GYM_INDEX + s.gauntletRound || s.battleProgress < GYM_TOWN_COUNT
             : s.gauntletRound || (s.battleProgress < GYM_COUNT && b.gymIndex != s.battleProgress + 1)))
      return false;
  } else if (b.gymIndex || s.gauntletRound || b.foeCount > (b.trainerId == SILPH_CO_TRAINER_ID ? 4 : 3))
    return false;
  if (b.kind == BattleKind::Road) {
    if (b.trainerId != REMATCH_TRAINER_ID && b.trainerId != SILPH_CO_TRAINER_ID && b.trainerId >= kantoTrainerCount())
      return false;
  } else if (b.trainerId != REMATCH_TRAINER_ID) {
    return false;
  }
  for (uint8_t i = 0; i < b.foeCount; ++i) {
    const auto& foe = b.team[i];
    if (!speciesData(foe.speciesId) || !validLevel(foe.level)) return false;
    for (auto id : foe.moves)
      if (id > MOVE_COUNT) return false;
  }
  bool able = false;
  for (uint8_t i = 0; i < s.party.count; ++i) able |= s.party.members[i].hp != 0;
  const auto& p = s.party.members[b.playerSlot];
  const auto& foe = b.team[b.foeSlot];
  if (!able || !validFighter(b.player, p.speciesId, p.level) || !validFighter(b.opponent, foe.speciesId, foe.level) ||
      b.player.currentHp != p.hp || b.player.maxHp != recordMaxHp(p) || b.player.iv != p.iv)
    return false;
  for (uint8_t i = 0; i < BATTLE_MOVE_SLOTS; ++i) {
    if (p.moves[i].currentPp != b.player.permanentPp(i) || !validMove(foe.moves[i], b.opponent.permanentPp(i)))
      return false;
  }
  return true;
}
}  // namespace

bool validGender(uint16_t species, Gender gender) {
  const auto* data = speciesData(species);
  if (!data) return false;
  if (data->genderRate == 255) return gender == Gender::Genderless;
  return (gender == Gender::Male && data->genderRate < 8) || (gender == Gender::Female && data->genderRate > 0);
}

bool validPokedex(const PokedexBits& seen, const PokedexBits& caught) {
  if (seen.back() & 0x80) return false;
  for (size_t i = 0; i < seen.size(); ++i)
    if (caught[i] & ~seen[i]) return false;
  return true;
}

bool validSaveState(const PokemonState& s) {
  if (s.party.count > PARTY_SIZE || s.box.count > BOX_SIZE || !validPokedex(s.seen, s.caught) ||
      s.battleProgress > GYM_COUNT || s.gauntletRound > GYM_COUNT - MAP_LEAGUE_GYM_INDEX ||
      (s.gauntletRound && (s.battleProgress < GYM_TOWN_COUNT + s.gauntletRound || s.map.area != MAP_INDIGO_PLATEAU)) ||
      !kantoMapValid(s.map, s.battleProgress) || s.wildCount > WILD_CAPACITY || s.trainerCount > TRAINER_CAPACITY ||
      s.wildMisses > 3 || s.trainerMisses > 3 || s.stoneMisses > 9 || s.bag.counts[0])
    return false;
  if (!s.starterSpeciesId) {
    if (s.party.count || s.box.count || s.readingMinutes || s.battleProgress || s.wildCount || s.trainerCount ||
        s.map.highestUnlockedArea || s.map.camping || s.defeatedTrainers)
      return false;
  } else if (!isStarterSpecies(s.starterSpeciesId) || !s.party.count || s.bankedMinutes)
    return false;
  const uint64_t routeBits = s.defeatedTrainers & ~(uint64_t{1} << SILPH_CO_TRAINER_ID);
  if (kantoTrainerCount() < 64 && (routeBits >> kantoTrainerCount()) != 0) return false;
  for (uint8_t i = 0; i < s.party.count; ++i)
    if (!validRecord(s.party.members[i], s.caught)) return false;
  for (uint8_t i = 0; i < s.box.count; ++i)
    if (!validRecord(s.box.members[i], s.caught)) return false;
  for (uint8_t i = 0; i < s.wildCount; ++i)
    if (!validGender(s.wild[i].speciesId, s.wild[i].gender) || !validLevel(s.wild[i].level)) return false;
  for (uint8_t i = 0; i < s.trainerCount; ++i) {
    const auto& t = s.trainers[i];
    if (t.trainerClass > LAST_TRAINER_CLASS || t.level < 2 || t.level > 100 ||
        (t.trainerId != REMATCH_TRAINER_ID && t.trainerId >= kantoTrainerCount()))
      return false;
  }
  return validBattle(s);
}

bool inspectSave(const uint8_t* bytes, size_t length, SaveHeader& header) {
  if (!bytes || length < SAVE_HEADER_BYTES || length > MAX_SAVE_BYTES || std::memcmp(bytes, "PKSV", 4)) return false;
  const uint16_t version = save::read16(bytes + 4);
  if ((version < VERSION_V1 || version > VERSION) || !save::read32(bytes + 6) ||
      save::read32(bytes + 10) != length - SAVE_HEADER_BYTES ||
      save::read32(bytes + CRC_OFFSET) != checksum(bytes, length))
    return false;
  header = {save::read32(bytes + 6), save::read32(bytes + CRC_OFFSET)};
  return true;
}

size_t encodeSave(const PokemonState& s, uint32_t rng, uint32_t generation, uint8_t* bytes, size_t capacity) {
  if (!bytes || capacity < SAVE_HEADER_BYTES || !generation || !validSaveState(s)) return 0;
  Writer out{bytes, capacity};
  if (!out.bytes("PKSV", 4) || !out(VERSION, generation, uint32_t{0}, uint32_t{0}) || !payload(out, s, rng, VERSION))
    return 0;
  const size_t length = capacity - out.left;
  save::write32(bytes + 10, length - SAVE_HEADER_BYTES);
  save::write32(bytes + CRC_OFFSET, checksum(bytes, length));
  return length;
}

bool decodeSave(const uint8_t* bytes, size_t length, PokemonState& s, uint32_t& rng, SaveHeader& header) {
  if (!inspectSave(bytes, length, header)) return false;
  const uint16_t version = save::read16(bytes + 4);
  save::reset(s);
  Reader in{bytes + SAVE_HEADER_BYTES, length - SAVE_HEADER_BYTES};
  if (!payload(in, s, rng, version) || in.left) return false;
  if (version < VERSION) {
    // v1/v2 saves used the 50-hour map (2x route steps and 100% gym bank cap).
    // Scale proportionally to the 25-hour map and 50% bank cap on load.
    if (const auto* area = kantoArea(s.map.area)) {
      if (area->stepsToNext)
        s.map.steps = std::min<uint16_t>(s.map.steps / 2, static_cast<uint16_t>(area->stepsToNext - 1));
    }
    const uint16_t cap = kantoGymBankCap(s.map.highestUnlockedArea);
    s.map.bankedSteps = std::min<uint16_t>(s.map.bankedSteps / 2, cap);
  }
  return validSaveState(s);
}
}  // namespace pokemon
#endif
