#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "activities/Activity.h"
#include "components/pokemon/PokemonGbUi.h"
namespace pokemon {
int direction(const MappedInputManager& input);
std::unique_ptr<Activity> openingActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& ui);
}  // namespace pokemon
#endif
