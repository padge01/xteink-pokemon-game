#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)

#include "PokemonBattleTypes.h"
#include "PokemonGyms.generated.h"

namespace pokemon {

const GymData* gymData(const uint8_t gymIndex) {
  if (gymIndex == 0 || gymIndex > GYM_COUNT) return nullptr;
  return &generated::GYMS[gymIndex - 1U];
}

TableView<GymTeamMember> gymTeamFor(const uint8_t gymIndex) {
  if (gymIndex == 0 || gymIndex > GYM_COUNT) return {};
  const GymData& gym = generated::GYMS[gymIndex - 1U];
  return {generated::GYM_TEAM_MEMBERS + gym.teamOffset, gym.teamCount};
}

GymProgress gymProgressFor(const uint16_t battleProgress, const uint8_t gymIndex) {
  if (gymIndex == 0 || gymIndex > GYM_COUNT) return GymProgress::Locked;
  if (battleProgress >= gymIndex) return GymProgress::Defeated;
  return battleProgress + 1U == gymIndex ? GymProgress::Available : GymProgress::Locked;
}

uint8_t gymTeamLevel(const uint8_t gymIndex, const uint8_t slot, const uint16_t battleProgress) {
  const auto team = gymTeamFor(gymIndex);
  if (slot >= team.size()) return 0;
  if (battleProgress < CHAMPION_GYM_INDEX) return team[slot].level;

  // Distribute the level range across the roster, ending with the leader's strongest member.
  static constexpr uint8_t firstLevel[] = {58, 59, 60, 61, 62, 63, 64, 65, 68, 69, 70, 72, 75};
  static_assert(sizeof(firstLevel) == GYM_COUNT);
  const uint8_t spread = gymIndex == CHAMPION_GYM_INDEX ? 5 : 4;
  const uint8_t increase = team.size() > 1 ? slot * spread / (team.size() - 1) : 0;
  return firstLevel[gymIndex - 1U] + increase;
}

GymTeamMember championFinalSlotFor(const uint16_t starterSpeciesId) {
  if (starterSpeciesId >= 4U && starterSpeciesId <= 6U) {
    return GymTeamMember{9U, 65U, {56U, 59U, 44U, 110U}};  // Blastoise: Hydro Pump/Blizzard/Bite/Withdraw
  }
  if (starterSpeciesId >= 7U && starterSpeciesId <= 9U) {
    return GymTeamMember{3U, 65U, {74U, 72U, 75U, 76U}};  // Venusaur: Growth/Mega Drain/Razor Leaf/Solar Beam
  }
  return GymTeamMember{6U, 65U, {126U, 99U, 163U, 83U}};  // Charizard: Fire Blast/Rage/Slash/Fire Spin
}

}  // namespace pokemon

#endif
