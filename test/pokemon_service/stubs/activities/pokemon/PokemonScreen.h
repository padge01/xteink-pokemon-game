#pragma once
#include <PokemonGame.h>

class GfxRenderer {};
namespace pokemon {
inline bool drawSleepCard(GfxRenderer&, const PokemonState&) { return true; }
}  // namespace pokemon
