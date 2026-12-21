#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)
#include "PokemonGame.h"

#include <algorithm>
#include <cstring>

#include "PokemonTrainers.h"

namespace pokemon {
namespace {
bool battling(const PokemonState& s) { return s.savedBattle.kind != BattleKind::None; }
Gender rollGender(const SpeciesData& species, const RandomSource& rng) {
  if (species.genderRate == 255) return Gender::Genderless;
  return rng.below(rng.context, 8) < species.genderRate ? Gender::Female : Gender::Male;
}

void refreshHp(PokemonRecord& p, uint16_t oldMax) {
  if (p.hp) p.hp = std::clamp<int>(p.hp + recordMaxHp(p) - oldMax, 1, recordMaxHp(p));
}

void learnAtLevel(PokemonRecord& p) {
  const auto list = learnsetFor(p.speciesId);
  for (size_t i = 0; i < list.size(); ++i) {
    const auto& entry = list[i];
    if (entry.level != p.level) continue;
    BattleMoveSlot* empty = nullptr;
    bool known = false;
    for (auto& slot : p.moves) {
      if (slot.moveId == entry.moveId) known = true;
      if (!slot.moveId && !empty) empty = &slot;
    }
    if (known) continue;
    if (empty)
      *empty = {entry.moveId, moveData(entry.moveId)->pp};
    else if (i < 16)
      p.pendingMoves |= 1U << i;
  }
}

bool checkDue(uint8_t& misses, const RandomSource& rng) {
  if (misses >= 3 || rng.below(rng.context, 5) < 2) {
    misses = 0;
    return true;
  }
  ++misses;
  return false;
}

bool checkWildDue(uint8_t& misses, const RandomSource& rng) {
  if (misses >= 2 || rng.below(rng.context, 2) == 0) {
    misses = 0;
    return true;
  }
  ++misses;
  return false;
}

template <typename T, size_t N>
bool removeAt(std::array<T, N>& queue, uint8_t& count, uint8_t slot) {
  if (slot >= count) return false;
  for (uint8_t i = slot + 1; i < count; ++i) queue[i - 1] = queue[i];
  queue[--count] = {};
  return true;
}

bool isLegendarySpecies(uint16_t id) {
  const auto* data = speciesData(id);
  return data && data->acquisition == Acquisition::Legendary;
}

bool isDuplicateWild(const PokemonState& s, uint8_t index) {
  const uint16_t id = s.wild[index].speciesId;
  for (uint8_t i = 0; i < s.wildCount; ++i) {
    if (i != index && s.wild[i].speciesId == id) return true;
  }
  return false;
}

void findWild(PokemonState& s, const RandomSource& rng) {
  if (!checkWildDue(s.wildMisses, rng)) return;
  WildEncounter entry;
  if (!rollAreaWildEncounter(s.map.area, s.caught, s.battleProgress, rng, entry.speciesId, entry.level)) return;
  const bool incomingLegendary = isLegendarySpecies(entry.speciesId);
  if (incomingLegendary) {
    for (uint8_t i = 0; i < s.wildCount; ++i) {
      if (s.wild[i].speciesId == entry.speciesId) return;
    }
  }
  if (s.wildCount == WILD_CAPACITY) {
    if (isSpeciesMarked(s.caught, entry.speciesId)) return;
    uint8_t victim = s.wildCount;
    for (uint8_t i = 0; i < s.wildCount; ++i) {
      const uint16_t id = s.wild[i].speciesId;
      if (!isLegendarySpecies(id) && isSpeciesMarked(s.caught, id)) {
        victim = i;
        break;
      }
    }
    if (victim == s.wildCount) {
      for (uint8_t i = 0; i < s.wildCount; ++i) {
        if (!isLegendarySpecies(s.wild[i].speciesId) && isDuplicateWild(s, i)) {
          victim = i;
          break;
        }
      }
    }
    if (victim == s.wildCount && incomingLegendary) {
      for (uint8_t i = 0; i < s.wildCount; ++i) {
        if (!isLegendarySpecies(s.wild[i].speciesId)) {
          victim = i;
          break;
        }
      }
    }
    if (victim == s.wildCount || !removeAt(s.wild, s.wildCount, victim)) return;
  }
  entry.gender = rollGender(*speciesData(entry.speciesId), rng);
  s.wild[s.wildCount++] = entry;
}

uint8_t neededStones(const PokemonState& s) {
  uint8_t mask = 0;
  auto scan = [&](const auto& collection) {
    for (uint8_t i = 0; i < collection.count; ++i) {
      for (const auto& rule : evolutionsFor(collection.members[i].speciesId)) {
        if (rule.trigger == EvolutionTrigger::Item && !isSpeciesMarked(s.caught, rule.targetSpeciesId))
          mask |= 1U << static_cast<uint8_t>(rule.item);
      }
    }
  };
  scan(s.party);
  scan(s.box);
  return mask;
}

struct SupplyChance {
  BagItem item;
  uint8_t percent;
};
// Each row adds up to 100. Rows follow supplyTier().
constexpr SupplyChance TRAIL_BALLS[][5] = {
    {{BagItem::PokeBall, 100}},
    {{BagItem::GreatBall, 50}, {BagItem::PokeBall, 50}},
    {{BagItem::UltraBall, 35}, {BagItem::GreatBall, 45}, {BagItem::PokeBall, 20}},
    {{BagItem::UltraBall, 60}, {BagItem::GreatBall, 40}},
};
constexpr SupplyChance TRAIL_MEDICINE[][5] = {
    {{BagItem::Potion, 75}, {BagItem::FullHeal, 15}, {BagItem::Revive, 10}},
    {{BagItem::SuperPotion, 45}, {BagItem::Potion, 25}, {BagItem::FullHeal, 15}, {BagItem::Revive, 15}},
    {{BagItem::HyperPotion, 35},
     {BagItem::SuperPotion, 25},
     {BagItem::FullRestore, 10},
     {BagItem::FullHeal, 15},
     {BagItem::Revive, 15}},
    {{BagItem::FullRestore, 35},
     {BagItem::HyperPotion, 30},
     {BagItem::SuperPotion, 10},
     {BagItem::FullHeal, 10},
     {BagItem::Revive, 15}},
};

uint8_t supplyTier(uint8_t wins) { return wins >= 8 ? 3 : wins >= 6 ? 2 : wins >= 3 ? 1 : 0; }

void addSupply(PokemonBag& bag, const SupplyChance (&row)[5], const RandomSource& rng) {
  uint8_t choice = 0;
  // The first tier ball row has nothing to choose between, so it makes no extra draw.
  if (row[0].percent < 100) {
    auto roll = rng.below(rng.context, 100);
    while (choice < 4 && row[choice + 1].percent > 0 && roll >= row[choice].percent) roll -= row[choice++].percent;
  }
  addToBag(bag, static_cast<uint8_t>(row[choice].item));
}

void trailItems(PokemonState& s, const RandomSource& rng) {
  const uint8_t tier = supplyTier(s.battleProgress);
  if (rng.below(rng.context, 2) == 0) addSupply(s.bag, TRAIL_BALLS[tier], rng);
  if (rng.below(rng.context, 5) < 2) addSupply(s.bag, TRAIL_MEDICINE[tier], rng);
}

void rollTrailStone(PokemonState& s, const RandomSource& rng) {
  if (s.stoneMisses < STONE_PITY_MISSES && rng.below(rng.context, 5) != 0) {
    ++s.stoneMisses;
    return;
  }
  s.stoneMisses = 0;
  const uint8_t mask = neededStones(s);
  uint8_t choice = 1 + rng.below(rng.context, 6);
  if (mask && rng.below(rng.context, 4) != 3) {
    // Reservoir sampling gives each needed item an equal chance.
    uint8_t count = 0;
    for (uint8_t id = 1; id <= 6; ++id)
      if ((mask & (1U << id)) && rng.below(rng.context, ++count) == 0) choice = id;
  }
  addToBag(s.bag, choice);
}

}  // namespace

void addToBag(PokemonBag& bag, uint8_t itemId, uint8_t amount) {
  auto& count = bag.counts[itemId];
  if (count < BAG_ITEM_LIMIT) count = std::min<int>(BAG_ITEM_LIMIT, count + amount);
}

uint16_t recordMaxHp(const PokemonRecord& p) {
  const auto* stats = baseStatsFor(p.speciesId);
  return stats ? battleMaxHp(stats->hp, p.level, p.iv[0]) : 0;
}

void healParty(PokemonParty& party) {
  for (uint8_t i = 0; i < party.count; ++i) {
    auto& p = party.members[i];
    p.hp = recordMaxHp(p);
    p.status = Ailment::None;
    p.statusTurns = 0;
    for (auto& move : p.moves)
      if (auto* data = moveData(move.moveId)) move.currentPp = data->pp;
  }
}

bool partyNeedsRest(const PokemonParty& party) {
  for (uint8_t i = 0; i < party.count; ++i) {
    const auto& p = party.members[i];
    if (p.hp < recordMaxHp(p) || p.status != Ailment::None) return true;
    for (const auto& move : p.moves) {
      if (const auto* data = moveData(move.moveId); data && move.currentPp < data->pp) return true;
    }
  }
  return false;
}

bool restInTown(PokemonState& s) {
  const auto* area = kantoArea(s.map.area);
  if (!s.starterSpeciesId || battling(s) || s.gauntletRound || !area || !area->isTown) return false;
  healParty(s.party);
  return true;
}

bool createRecord(PokemonRecord& p, uint16_t id, uint8_t level, const RandomSource& rng) {
  auto* species = speciesData(id);
  if (!species || !level || level > 100 || !rng.below) return false;
  p = {};
  p.speciesId = id;
  p.gender = rollGender(*species, rng);
  p.level = level;
  p.totalXp = xpRequired(level);
  rollIvSet(rng, p.iv);
  p.hp = recordMaxHp(p);
  std::array<uint8_t, BATTLE_MOVE_SLOTS> moves{}, pp{};
  defaultMovesetForLevel(id, level, moves, pp);
  for (size_t i = 0; i < moves.size(); ++i) p.moves[i] = {moves[i], pp[i]};
  return true;
}

void grantXp(PokemonRecord& p, uint32_t xp) {
  if (!p.level || p.level >= 100) return;
  p.totalXp += std::min<uint32_t>(xp, xpRequired(100) - p.totalXp);
  if (p.totalXp < xpRequired(p.level + 1)) return;
  const auto oldMax = recordMaxHp(p);
  while (p.level < 100 && p.totalXp >= xpRequired(p.level + 1)) {
    ++p.level;
    learnAtLevel(p);
  }
  refreshHp(p, oldMax);
}

void grantPartyXp(PokemonState& s, uint8_t slot, uint16_t xp) {
  if (!xp || slot >= s.party.count) return;
  auto& p = s.party.members[slot];
  const auto previous = p.level;
  grantXp(p, xp);
  if (!battling(s) || s.savedBattle.playerSlot != slot || previous == p.level) return;
  // Preserve stages, temporary moves and spent PP while adding newly learned moves.
  auto& player = s.savedBattle.player;
  player.level = p.level;
  player.currentHp = p.hp;
  player.maxHp = recordMaxHp(p);
  for (size_t j = 0; j < p.moves.size(); ++j) {
    if (player.transformed) {
      player.originalPp[j] = p.moves[j].currentPp;
    } else if (!player.moves[j].moveId) {
      player.moves[j] = p.moves[j];
    }
  }
}

static bool recordKnowsMove(const PokemonRecord& p, uint8_t moveId) {
  for (const auto& m : p.moves) {
    if (m.moveId == moveId) return true;
  }
  return false;
}

static void clearPendingMoveId(PokemonRecord& p, uint8_t moveId) {
  if (!p.pendingMoves || !moveId) return;
  const auto list = learnsetFor(p.speciesId);
  for (size_t i = 0; i < list.size() && i < 16; ++i) {
    if (list[i].moveId == moveId) p.pendingMoves &= static_cast<uint16_t>(~(1U << i));
  }
}

uint8_t waitingMove(const PokemonRecord& p) {
  if (!p.pendingMoves) return 0;
  const auto list = learnsetFor(p.speciesId);
  for (size_t i = 0; i < list.size() && i < 16; ++i) {
    if ((p.pendingMoves & (1U << i)) && !recordKnowsMove(p, list[i].moveId)) return list[i].moveId;
  }
  return 0;
}

bool resolveMove(PokemonState& s, uint8_t slot, uint8_t replace) {
  if (battling(s) || slot >= s.party.count || replace > BATTLE_MOVE_SLOTS) return false;
  auto& p = s.party.members[slot];
  // First prune any pending bits for moves already taught via TM or Relearn.
  const auto list = learnsetFor(p.speciesId);
  for (size_t i = 0; i < list.size() && i < 16; ++i) {
    if ((p.pendingMoves & (1U << i)) && recordKnowsMove(p, list[i].moveId)) {
      p.pendingMoves &= static_cast<uint16_t>(~(1U << i));
    }
  }
  const uint8_t id = waitingMove(p);
  if (!id) return false;
  if (replace < BATTLE_MOVE_SLOTS) p.moves[replace] = {id, moveData(id)->pp};
  p.pendingMoves &= p.pendingMoves - 1;
  clearPendingMoveId(p, id);
  return true;
}

bool hasDamagingMove(const PokemonRecord& p) {
  for (const auto& m : p.moves) {
    if (const auto* data = moveData(m.moveId); data && data->power > 0) return true;
  }
  return false;
}

void ensureDamagingMoveOnEvolution(PokemonRecord& p) {
  if (hasDamagingMove(p)) return;
  const auto list = learnsetFor(p.speciesId);
  size_t bestIndex = list.size();
  uint8_t bestLevel = 0;
  for (size_t i = 0; i < list.size() && i < 16; ++i) {
    const auto& entry = list[i];
    if (entry.level > p.level) continue;
    const auto* data = moveData(entry.moveId);
    if (!data || data->power == 0) continue;
    if (bestIndex == list.size() || entry.level >= bestLevel) {
      bestIndex = i;
      bestLevel = entry.level;
    }
  }
  if (bestIndex == list.size()) return;
  const auto& entry = list[bestIndex];
  BattleMoveSlot* empty = nullptr;
  for (auto& slot : p.moves) {
    if (slot.moveId == entry.moveId) return;
    if (!slot.moveId && !empty) empty = &slot;
  }
  if (empty) {
    *empty = {entry.moveId, moveData(entry.moveId)->pp};
  } else {
    p.pendingMoves |= 1U << bestIndex;
  }
}

bool evolvePokemon(PokemonState& s, uint8_t slot, EvolutionItem item) {
  if (battling(s) || slot >= s.party.count) return false;
  auto& p = s.party.members[slot];
  if (p.pendingMoves) return false;
  for (const auto& rule : evolutionsFor(p.speciesId)) {
    if (rule.item != item || p.level < rule.minimumLevel) continue;
    if (rule.trigger == EvolutionTrigger::Item) {
      auto& count = s.bag.counts[static_cast<uint8_t>(item)];
      if (!count) return false;
      --count;
    }
    const auto oldMax = recordMaxHp(p);
    p.speciesId = rule.targetSpeciesId;
    refreshHp(p, oldMax);
    learnAtLevel(p);
    ensureDamagingMoveOnEvolution(p);
    markSpecies(s.seen, p.speciesId);
    markSpecies(s.caught, p.speciesId);
    return true;
  }
  return false;
}

uint8_t availableEvolutionItems(const PokemonState& s, uint8_t slot, EvolutionItem* outItems, uint8_t maxOut) {
  if (slot >= s.party.count) return 0;
  const auto& p = s.party.members[slot];
  if (p.pendingMoves) return 0;
  uint8_t count = 0;
  for (const auto& rule : evolutionsFor(p.speciesId)) {
    if (rule.trigger != EvolutionTrigger::Item || p.level < rule.minimumLevel) continue;
    if (!s.bag.counts[static_cast<uint8_t>(rule.item)]) continue;
    bool duplicate = false;
    const uint8_t written = outItems ? std::min(count, maxOut) : 0;
    for (uint8_t i = 0; i < written; ++i) {
      if (outItems[i] == rule.item) duplicate = true;
    }
    if (duplicate) continue;
    if (outItems) {
      if (count >= maxOut) break;
      outItems[count] = rule.item;
    }
    ++count;
  }
  return count;
}

static bool applyNickname(PokemonRecord& p, const char* nickname) {
  const size_t length = nickname ? std::strlen(nickname) : 0;
  if (length >= sizeof(p.nickname)) return false;
  std::memset(p.nickname, 0, sizeof(p.nickname));
  if (length) std::memcpy(p.nickname, nickname, length);
  return true;
}

bool renamePokemon(PokemonState& s, uint8_t slot, const char* nickname) {
  if (battling(s) || slot >= s.party.count) return false;
  return applyNickname(s.party.members[slot], nickname);
}

bool renameBoxPokemon(PokemonState& s, uint8_t boxSlot, const char* nickname) {
  if (battling(s) || boxSlot >= s.box.count) return false;
  return applyNickname(s.box.members[boxSlot], nickname);
}

uint8_t relearnableMoves(const PokemonRecord& p, uint8_t* outMoveIds, uint8_t maxOut) {
  const auto list = learnsetFor(p.speciesId);
  uint8_t count = 0;
  for (size_t i = 0; i < list.size(); ++i) {
    const auto& entry = list[i];
    if (entry.level > p.level) continue;
    if (recordKnowsMove(p, entry.moveId)) continue;
    bool dup = false;
    const uint8_t written = outMoveIds ? std::min(count, maxOut) : 0;
    for (uint8_t j = 0; j < written; ++j) {
      if (outMoveIds[j] == entry.moveId) dup = true;
    }
    if (dup) continue;
    if (outMoveIds) {
      if (count >= maxOut) break;
      outMoveIds[count] = entry.moveId;
    }
    ++count;
  }
  return count;
}

bool relearnMove(PokemonState& s, uint8_t slot, uint8_t moveId, uint8_t replaceSlot) {
  if (battling(s) || slot >= s.party.count || replaceSlot >= BATTLE_MOVE_SLOTS || !moveId) return false;
  auto& p = s.party.members[slot];
  const auto* data = moveData(moveId);
  if (!data || recordKnowsMove(p, moveId)) return false;
  bool eligible = false;
  for (const auto& entry : learnsetFor(p.speciesId)) {
    if (entry.moveId == moveId && entry.level <= p.level) {
      eligible = true;
      break;
    }
  }
  if (!eligible) return false;
  for (auto& m : p.moves) {
    if (!m.moveId) {
      m = {moveId, data->pp};
      clearPendingMoveId(p, moveId);
      return true;
    }
  }
  p.moves[replaceSlot] = {moveId, data->pp};
  clearPendingMoveId(p, moveId);
  return true;
}

bool startNewGame(PokemonState& s, uint16_t starter, const RandomSource& rng, const char* nickname) {
  auto& p = s.party.members[0];
  if (s.starterSpeciesId || s.party.count || !isStarterSpecies(starter) || !rng.below) return false;
  const size_t length = nickname ? std::strlen(nickname) : 0;
  if (length >= sizeof(p.nickname) || !createRecord(p, starter, 5, rng)) return false;
  if (length) std::memcpy(p.nickname, nickname, length);
  s.party.count = 1;
  s.starterSpeciesId = starter;
  s.map = {};
  markSpecies(s.seen, starter);
  markSpecies(s.caught, starter);
  s.bag[BagItem::PokeBall] = 10;
  s.bag[BagItem::Potion] = 2;
  s.bankedMinutes = 0;
  return true;
}

bool applyCreditedMinutes(PokemonState& s, uint32_t minutes, const RandomSource& rng) {
  if (!minutes) return true;
  if (!s.starterSpeciesId) return true;
  if (minutes > MAX_BANKED_MINUTES) minutes = MAX_BANKED_MINUTES;
  if (!rng.below || minutes > UINT32_MAX - s.readingMinutes || !kantoMapValid(s.map, s.battleProgress)) return false;
  // Split at the next roll so changing the polling cadence never changes its area or RNG order.
  while (minutes) {
    const uint16_t delta =
        std::min<uint32_t>(minutes, ENCOUNTER_CHECK_MINUTES - s.readingMinutes % ENCOUNTER_CHECK_MINUTES);
    const uint8_t areaBefore = s.map.area;
    const uint16_t stepsBefore = s.map.steps;
    const bool wasCamping = s.map.camping;
    const auto walked = advanceMapSteps(s.map, delta, s.battleProgress);
    if (walked.arrivedInTown && !battling(s)) healParty(s.party);
    const auto before = cumulativeReadingXp(s.readingMinutes);
    s.readingMinutes += delta;
    minutes -= delta;
    const uint16_t xp = static_cast<uint16_t>(cumulativeReadingXp(s.readingMinutes) - before);
    for (uint8_t i = 0; i < s.party.count; ++i) grantPartyXp(s, i, xp);
    if (s.readingMinutes % ENCOUNTER_CHECK_MINUTES == 0) findWild(s, rng);
    if (!wasCamping && mapAllowsRoadTrainers(areaBefore)) {
      const auto* prevRoad = kantoArea(areaBefore);
      const uint16_t stepsAfter = s.map.area == areaBefore ? s.map.steps : (prevRoad ? prevRoad->stepsToNext : 0);
      queueMilestoneTrainers(s, areaBefore, stepsBefore, stepsAfter);
    }
    if (!wasCamping && s.map.area != areaBefore && mapAllowsRoadTrainers(s.map.area)) {
      queueMilestoneTrainers(s, s.map.area, 0, s.map.steps);
    }
    if (s.readingMinutes % TRAINER_CHECK_MINUTES == 0 && mapAllowsRoadTrainers(s.map.area) &&
        s.trainerCount < TRAINER_CAPACITY) {
      if (s.map.camping) {
        if (const auto* fixed = nextFixedTrainer(s.map.area, s.defeatedTrainers, s.trainers, s.trainerCount)) {
          s.trainers[s.trainerCount++] = {0, fixed->trainerClass, fixed->maxLevel, fixed->id};
        } else if (s.battleProgress >= CHAMPION_GYM_INDEX && checkDue(s.trainerMisses, rng)) {
          s.trainers[s.trainerCount++] = rollRoadTrainer(*kantoArea(s.map.area), s.battleProgress, rng);
        }
      } else if (s.battleProgress >= CHAMPION_GYM_INDEX &&
                 !nextFixedTrainer(s.map.area, s.defeatedTrainers, s.trainers, s.trainerCount) &&
                 checkDue(s.trainerMisses, rng)) {
        s.trainers[s.trainerCount++] = rollRoadTrainer(*kantoArea(s.map.area), s.battleProgress, rng);
      }
    }
    if (s.readingMinutes % SUPPLY_CHECK_MINUTES == 0) trailItems(s, rng);
    if (s.readingMinutes % STONE_CHECK_MINUTES == 0) rollTrailStone(s, rng);
  }
  return true;
}

bool flyToArea(PokemonState& s, uint8_t area) {
  bool town = false;
  if (!s.starterSpeciesId || battling(s) || s.gauntletRound || !flyToMapArea(s.map, area, s.battleProgress, town))
    return false;
  if (town) healParty(s.party);
  return true;
}
bool toggleCamp(PokemonState& s) {
  if (!s.starterSpeciesId || battling(s)) return false;
  toggleCamp(s.map);
  return true;  // The service tracks accepted actions, including leaving camp.
}
bool applyMedicine(PokemonState& s, BagItem item, uint8_t slot, BattleCombatant* active) {
  if (slot >= s.party.count) return false;
  auto& p = s.party.members[slot];
  auto& count = s.bag[item];
  if (!count) return false;
  const auto maxHp = recordMaxHp(p);
  if (item == BagItem::Revive) {
    if (p.hp) return false;
    --count;
    p.hp = std::max<uint16_t>(1, maxHp / 2);
    p.status = Ailment::None;
    p.statusTurns = 0;
    if (active) {
      active->currentHp = p.hp;
      active->status = Ailment::None;
      active->statusTurns = active->toxicCounter = 0;
    }
    return true;
  }
  if (item == BagItem::FullHeal) {
    const auto status = active ? active->status : p.status;
    if (!p.hp || status == Ailment::None) return false;
    --count;
    p.status = Ailment::None;
    p.statusTurns = 0;
    if (active) {
      active->status = Ailment::None;
      active->statusTurns = active->toxicCounter = 0;
    }
    return true;
  }
  if (item != BagItem::Potion && item != BagItem::SuperPotion && item != BagItem::HyperPotion &&
      item != BagItem::FullRestore)
    return false;
  const bool cure = item == BagItem::FullRestore;
  if (!p.hp || (p.hp == maxHp && (!cure || (active ? active->status : p.status) == Ailment::None))) return false;
  --count;
  p.hp = cure ? maxHp : std::min<int>(maxHp, p.hp + itemData(static_cast<uint8_t>(item))->effectValue);
  if (cure) {
    p.status = Ailment::None;
    p.statusTurns = 0;
  }
  if (active) {
    active->currentHp = p.hp;
    if (cure) {
      active->status = Ailment::None;
      active->statusTurns = active->toxicCounter = 0;
    }
  }
  return true;
}
bool heal(PokemonState& s, BagItem item, uint8_t slot) { return !battling(s) && applyMedicine(s, item, slot, nullptr); }
bool setLead(PokemonState& s, uint8_t slot) {
  if (battling(s) || !slot || slot >= s.party.count || !s.party.members[slot].hp) return false;
  std::swap(s.party.members[0], s.party.members[slot]);
  return true;
}
static bool ableWithout(const PokemonParty& party, uint8_t slot) {
  for (uint8_t i = 0; i < party.count; ++i)
    if (i != slot && party.members[i].hp) return true;
  return false;
}
bool deposit(PokemonState& s, uint8_t slot) {
  if (battling(s) || slot >= s.party.count || s.box.count >= BOX_SIZE || !ableWithout(s.party, slot)) return false;
  s.box.members[s.box.count++] = s.party.members[slot];
  return removeAt(s.party.members, s.party.count, slot);
}
bool withdraw(PokemonState& s, uint8_t slot) {
  if (battling(s) || slot >= s.box.count || s.party.count >= PARTY_SIZE) return false;
  s.party.members[s.party.count++] = s.box.members[slot];
  return removeAt(s.box.members, s.box.count, slot);
}
bool swapPartyWithBox(PokemonState& s, uint8_t slot, uint8_t boxSlot) {
  if (battling(s) || slot >= s.party.count || boxSlot >= s.box.count) return false;
  if (!s.box.members[boxSlot].hp && !ableWithout(s.party, slot)) return false;
  std::swap(s.party.members[slot], s.box.members[boxSlot]);
  return true;
}
bool releaseFromBox(PokemonState& s, uint8_t slot) {
  return !battling(s) && removeAt(s.box.members, s.box.count, slot);
}
bool dismissWildEncounter(PokemonState& s, uint8_t slot) { return removeAt(s.wild, s.wildCount, slot); }
bool dismissRoadTrainer(PokemonState& s, uint8_t slot) { return removeAt(s.trainers, s.trainerCount, slot); }
TownGiftInfo availableTownGift(const PokemonState& s) {
  if (battling(s) || s.gauntletRound) return {};
  if (s.map.area == MAP_CERULEAN_CITY) {
    // Cerulean City caretaker gives Bulbasaur (Lv10, available before Misty).
    if (!isSpeciesMarked(s.caught, 1)) return {1, 10};
    // Route 24 boy just north of Cerulean gives Charmander (Lv10, fallback if storage was full after Misty).
    if (s.battleProgress >= 2 && !isSpeciesMarked(s.caught, 4)) return {4, 10};
  } else if (s.map.area == MAP_VERMILION_CITY && s.battleProgress >= 3) {
    // Officer Jenny in Vermilion City gives Squirtle (Lv10, fallback if storage was full after Lt. Surge).
    if (!isSpeciesMarked(s.caught, 7)) return {7, 10};
  }
  return {};
}

GiftClaimResult grantGiftPokemon(PokemonState& s, uint16_t speciesId, uint8_t level, const RandomSource& rng) {
  if (!speciesId || !level || !rng.below || isSpeciesMarked(s.caught, speciesId)) return {};
  const bool toParty = s.party.count < PARTY_SIZE;
  if (!toParty && s.box.count >= BOX_SIZE) return {0, 0, false, true};
  auto& dest = toParty ? s.party.members[s.party.count] : s.box.members[s.box.count];
  if (!createRecord(dest, speciesId, level, rng)) return {};
  if (toParty)
    ++s.party.count;
  else
    ++s.box.count;
  markSpecies(s.seen, speciesId);
  markSpecies(s.caught, speciesId);
  return {speciesId, level, toParty, false};
}

GiftClaimResult claimTownGift(PokemonState& s, const RandomSource& rng) {
  const auto info = availableTownGift(s);
  if (!info.speciesId) return {};
  return grantGiftPokemon(s, info.speciesId, info.level, rng);
}

bool forfeitSavedBattle(PokemonState& s) {
  if (!battling(s)) return false;
  if (s.savedBattle.gymIndex >= MAP_LEAGUE_GYM_INDEX) s.gauntletRound = 0;
  clearSavedBattle(s.savedBattle);
  return true;
}
}  // namespace pokemon
#endif
