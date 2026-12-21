#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)

#include <PokemonTypes.h>

#include <cstddef>
#include <cstdint>

namespace pokemon {

enum class UiArt { Font, Frame, Oak, Ball, Table, SmallTable, Badges, Player };
const char* pokemonUiArtPath(UiArt asset);
const char* pokemonGymArtPath(uint8_t gymIndex, char* output, size_t size);
const char* pokemonTrainerArtPath(uint8_t trainerClassIndex, char* output, size_t size);
const char* pokemonBackArtPath(uint16_t id, char* output, size_t size);
const char* pokemonFrontArtPath(uint16_t id, int scale, char* output, size_t size);
const char* pokemonSpeciesArtPath(uint16_t speciesId, bool hero, char* output, size_t outputSize);
const char* pokemonPokedexArtPath(uint16_t speciesId, bool landscape, char* output, size_t outputSize);
const char* pokemonItemArtPath(EvolutionItem item, bool hero, char* output, size_t outputSize);
const char* pokemonBagItemArtPath(uint8_t itemId, char* output, size_t outputSize);

}  // namespace pokemon
#endif
