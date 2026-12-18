#pragma once

#include "PokemonState.h"

namespace pokemon {
struct LegacySavePreview {
  uint32_t sequence = 0;
  uint32_t lifetimeMinutes = 0;
  uint16_t leadSpeciesId = 0;
  uint8_t leadLevel = 0;
  uint8_t partyCount = 0;
  uint8_t caughtCount = 0;
};

bool peekLegacySave(const uint8_t* bytes, size_t length, LegacySavePreview& preview);
bool importLegacySave(const uint8_t* bytes, size_t length, PokemonState& state, RandomSource& rng);
}  // namespace pokemon
