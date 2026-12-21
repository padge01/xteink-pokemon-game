#pragma once

#include "PokemonState.h"

namespace pokemon {
constexpr size_t SAVE_HEADER_BYTES = 18;
constexpr size_t MAX_SAVE_BYTES = 16384;

struct SaveHeader {
  uint32_t generation = 0;
  uint32_t crc = 0;
};

bool validGender(uint16_t species, Gender gender);
bool validPokedex(const PokedexBits& seen, const PokedexBits& caught);
bool validSaveState(const PokemonState& state);
bool inspectSave(const uint8_t* bytes, size_t length, SaveHeader& header);
size_t encodeSave(const PokemonState& state, uint32_t rngState, uint32_t generation, uint8_t* bytes, size_t capacity);
// Decode into unpublished heap storage. Discard the output on failure.
bool decodeSave(const uint8_t* bytes, size_t length, PokemonState& state, uint32_t& rngState, SaveHeader& header);
}  // namespace pokemon
