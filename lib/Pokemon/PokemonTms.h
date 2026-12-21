#pragma once

#include <cstdint>

#include "PokemonState.h"

namespace pokemon {

struct TmData {
  const char* code;
  uint8_t moveId;
  uint8_t unlockBadge;  // 1..8
};

uint8_t tmCount();
const TmData* tmData(uint8_t index);
bool isTmUnlocked(uint8_t tmIndex, uint8_t battleProgress);
bool canSpeciesLearnTm(uint16_t speciesId, uint8_t tmIndex);
uint8_t unlockedTmCount(uint8_t battleProgress);
bool teachTm(PokemonState& state, uint8_t partySlot, uint8_t tmIndex, uint8_t replaceSlot);

}  // namespace pokemon
