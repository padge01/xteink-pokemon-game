#pragma once
#include "PokemonState.h"

namespace pokemon {
struct FixedTrainerData {
  uint8_t id;
  uint8_t areaId;
  TrainerClass trainerClass;
  const char* title;
  uint8_t maxLevel;
  uint16_t memberOffset;
  uint8_t memberCount;
};

uint8_t kantoTrainerCount();
uint8_t defeatedTrainerCount(uint64_t defeatedMask);
const FixedTrainerData* kantoTrainer(uint8_t trainerId);
const FixedTrainerData* nextFixedTrainer(uint8_t areaId, uint64_t defeatedMask,
                                         const std::array<RoadTrainer, TRAINER_CAPACITY>& queued, uint8_t queuedCount);
// Queue fixed trainers on `areaId` whose evenly-spaced step milestones fall in (stepsBefore, stepsAfter].
void queueMilestoneTrainers(PokemonState& state, uint8_t areaId, uint16_t stepsBefore, uint16_t stepsAfter);
bool silphCoAvailable(const PokemonState& state);
uint8_t buildSilphCoTeam(std::array<GymTeamMember, MAX_GYM_TEAM_SIZE>& team);

RoadTrainer rollRoadTrainer(const MapAreaData& area, uint8_t progress, const RandomSource& random);
// Rebuild a queued trainer without drawing from the session random stream.
uint8_t buildTrainerTeam(const RoadTrainer& trainer, std::array<GymTeamMember, MAX_GYM_TEAM_SIZE>& team);
}  // namespace pokemon
