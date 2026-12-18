#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)
#include "PokemonTrainers.h"

#include <algorithm>

namespace pokemon {
RoadTrainer rollRoadTrainer(const MapAreaData& area, uint8_t progress, const RandomSource& random) {
  if (!random.below || !mapAllowsRoadTrainers(area.areaId)) return {};
  const bool post = progress >= CHAMPION_GYM_INDEX;
  const auto type =
      static_cast<TrainerClass>(post ? 4 + random.below(random.context, 2) : random.below(random.context, 4));
  const uint8_t level = post ? 55 + random.below(random.context, 21)
                             : area.minLevel + random.below(random.context, 1 + area.maxLevel - area.minLevel);
  return {random.below(random.context, UINT32_MAX), type, level};
}
uint8_t buildTrainerTeam(const RoadTrainer& trainer, std::array<GymTeamMember, MAX_GYM_TEAM_SIZE>& team) {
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
