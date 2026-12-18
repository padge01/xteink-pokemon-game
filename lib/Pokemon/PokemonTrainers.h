#pragma once
#include "PokemonState.h"
namespace pokemon {
RoadTrainer rollRoadTrainer(const MapAreaData& area, uint8_t progress, const RandomSource& random);
// Rebuild a queued trainer without drawing from the session random stream.
uint8_t buildTrainerTeam(const RoadTrainer& trainer, std::array<GymTeamMember, MAX_GYM_TEAM_SIZE>& team);
}  // namespace pokemon
