#pragma once

#include "PokemonSpecies.h"

namespace pokemon {
// Combined percent multiplier (0, 25, 50, 100, 200 or 400). None and unknown types are neutral.
uint16_t typeEffectivenessPercent(PokemonType attackerType, PokemonType defenderPrimary,
                                  PokemonType defenderSecondary = PokemonType::None);
}  // namespace pokemon
