#pragma once

#include "PokemonState.h"

namespace pokemon {
enum class LegacySaveStatus : uint8_t {
  Absent,
  Ready,
  OlderSnapshotOnly,
  Incompatible,
  ReadError,
};

struct LegacySavePreview {
  uint32_t sequence = 0;
  uint32_t lifetimeMinutes = 0;
  uint16_t leadSpeciesId = 0;
  uint8_t leadLevel = 0;
  uint8_t partyCount = 0;
  uint8_t caughtCount = 0;
};

LegacySaveStatus inspectLegacySave(const uint8_t* bytes, size_t length, LegacySavePreview& preview);
bool peekLegacySave(const uint8_t* bytes, size_t length, LegacySavePreview& preview);
bool importLegacySave(const uint8_t* bytes, size_t length, PokemonState& state, RandomSource& rng);
}  // namespace pokemon
