#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)
#include "PokemonTrainers.h"

#include <algorithm>

#include "PokemonTrainers.generated.h"

namespace pokemon {
namespace {
constexpr uint8_t FIXED_COUNT = static_cast<uint8_t>(std::size(generated::FIXED_TRAINERS));

bool isQueued(const std::array<RoadTrainer, TRAINER_CAPACITY>& queued, uint8_t queuedCount, uint8_t trainerId) {
  for (uint8_t i = 0; i < queuedCount; ++i) {
    if (queued[i].trainerId == trainerId) return true;
  }
  return false;
}
}  // namespace

uint8_t kantoTrainerCount() { return FIXED_COUNT; }

uint8_t defeatedTrainerCount(uint64_t defeatedMask) {
  uint8_t count = 0;
  for (uint8_t i = 0; i < FIXED_COUNT; ++i) {
    if ((defeatedMask & (uint64_t{1} << i)) != 0) ++count;
  }
  return count;
}

const FixedTrainerData* kantoTrainer(uint8_t trainerId) {
  return trainerId < FIXED_COUNT ? &generated::FIXED_TRAINERS[trainerId] : nullptr;
}

const FixedTrainerData* nextFixedTrainer(uint8_t areaId, uint64_t defeatedMask,
                                         const std::array<RoadTrainer, TRAINER_CAPACITY>& queued, uint8_t queuedCount) {
  for (uint8_t i = 0; i < FIXED_COUNT; ++i) {
    const auto& trainer = generated::FIXED_TRAINERS[i];
    if (trainer.areaId != areaId) continue;
    if ((defeatedMask & (uint64_t{1} << trainer.id)) != 0) continue;
    if (isQueued(queued, queuedCount, trainer.id)) continue;
    return &trainer;
  }
  return nullptr;
}

void queueMilestoneTrainers(PokemonState& state, uint8_t areaId, uint16_t stepsBefore, uint16_t stepsAfter) {
  (void)stepsBefore;
  if (state.trainerCount >= TRAINER_CAPACITY) return;
  const auto* area = kantoArea(areaId);
  if (!area || area->isTown || !area->stepsToNext) return;
  uint8_t routeTotal = 0;
  for (uint8_t i = 0; i < FIXED_COUNT; ++i) {
    if (generated::FIXED_TRAINERS[i].areaId == areaId) ++routeTotal;
  }
  if (!routeTotal) return;
  uint8_t index = 0;
  for (uint8_t i = 0; i < FIXED_COUNT && state.trainerCount < TRAINER_CAPACITY; ++i) {
    const auto& trainer = generated::FIXED_TRAINERS[i];
    if (trainer.areaId != areaId) continue;
    const uint16_t milestone = static_cast<uint16_t>((uint32_t{area->stepsToNext} * (index + 1U)) / (routeTotal + 1U));
    ++index;
    if (stepsAfter < milestone) continue;
    if ((state.defeatedTrainers & (uint64_t{1} << trainer.id)) != 0) continue;
    if (isQueued(state.trainers, state.trainerCount, trainer.id)) continue;
    state.trainers[state.trainerCount++] = {0, trainer.trainerClass, trainer.maxLevel, trainer.id};
  }
}

bool silphCoAvailable(const PokemonState& state) {
  return state.savedBattle.kind == BattleKind::None && !state.gauntletRound && state.map.area == MAP_SAFFRON_CITY &&
         (state.defeatedTrainers & (uint64_t{1} << SILPH_CO_TRAINER_ID)) == 0;
}

uint8_t buildSilphCoTeam(std::array<GymTeamMember, MAX_GYM_TEAM_SIZE>& team) {
  // Real Pokemon Red/Blue Silph Co. Giovanni roster.
  static constexpr struct {
    uint16_t speciesId;
    uint8_t level;
  } ROSTER[4] = {{33, 37}, {115, 35}, {111, 37}, {31, 41}};
  for (uint8_t i = 0; i < 4; ++i) {
    auto& member = team[i];
    member.speciesId = ROSTER[i].speciesId;
    member.level = ROSTER[i].level;
    std::array<uint8_t, BATTLE_MOVE_SLOTS> pp{};
    defaultMovesetForLevel(member.speciesId, member.level, member.moves, pp);
  }
  return 4;
}

RoadTrainer rollRoadTrainer(const MapAreaData& area, uint8_t progress, const RandomSource& random) {
  if (!random.below || !mapAllowsRoadTrainers(area.areaId)) return {};
  const bool post = progress >= CHAMPION_GYM_INDEX;
  const auto type =
      static_cast<TrainerClass>(post ? 4 + random.below(random.context, 2) : random.below(random.context, 4));
  const uint8_t level = post ? 55 + random.below(random.context, 21)
                             : area.minLevel + random.below(random.context, 1 + area.maxLevel - area.minLevel);
  return {random.below(random.context, UINT32_MAX), type, level, REMATCH_TRAINER_ID};
}

uint8_t buildTrainerTeam(const RoadTrainer& trainer, std::array<GymTeamMember, MAX_GYM_TEAM_SIZE>& team) {
  if (trainer.trainerId != REMATCH_TRAINER_ID) {
    const auto* fixed = kantoTrainer(trainer.trainerId);
    if (!fixed || !fixed->memberCount || fixed->memberCount > 3) return 0;
    for (uint8_t i = 0; i < fixed->memberCount; ++i) {
      const auto& src = generated::FIXED_TRAINER_MEMBERS[fixed->memberOffset + i];
      auto& member = team[i];
      member.speciesId = src.speciesId;
      member.level = src.level;
      std::array<uint8_t, BATTLE_MOVE_SLOTS> pp{};
      defaultMovesetForLevel(member.speciesId, member.level, member.moves, pp);
    }
    return fixed->memberCount;
  }
  static constexpr uint8_t pools[][6] = {{19, 21, 23, 27, 52, 16},    {10, 13, 46, 48, 123, 127},
                                         {66, 74, 95, 104, 111, 56},  {60, 72, 86, 90, 116, 120},
                                         {149, 131, 143, 65, 68, 94}, {130, 59, 134, 135, 136, 142}};
  const auto index = static_cast<uint8_t>(trainer.trainerClass);
  if (index >= std::size(pools) || trainer.level < 2 || trainer.level > 100) return 0;
  const auto count = trainer.level < 10 ? 1 : trainer.level < 20 ? 2 : 3;
  const bool post = trainer.trainerClass == TrainerClass::Ace || trainer.trainerClass == TrainerClass::Cooltrainer;
  const auto first = trainer.seed % 6;
  const auto stride = (trainer.seed & 8) ? 5 : 1;
  for (int i = 0; i < count; i++) {
    auto& member = team[i];
    member.speciesId = pools[index][(first + i * stride) % 6];
    member.level = std::max(post ? 55 : 2, trainer.level - count + 1 + i);
    std::array<uint8_t, BATTLE_MOVE_SLOTS> pp{};
    defaultMovesetForLevel(member.speciesId, member.level, member.moves, pp);
  }
  return count;
}
}  // namespace pokemon
#endif
