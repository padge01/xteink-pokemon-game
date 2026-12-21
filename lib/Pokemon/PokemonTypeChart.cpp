#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)

#include "PokemonTypeChart.h"

#include <array>

namespace pokemon {
namespace {

// Rows attack columns, both in PokemonType order starting at Normal.
// Gen I: Ghost cannot hit Psychic, Bug and Poison are mutually weak, Fire takes neutral Ice damage.
constexpr std::size_t TYPE_COUNT = static_cast<std::size_t>(PokemonType::Dragon);
constexpr std::array<std::array<uint8_t, TYPE_COUNT>, TYPE_COUNT> TYPE_CHART = {{
    {{100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 50, 0, 100}},     // Normal
    {{100, 50, 50, 100, 200, 200, 100, 100, 100, 100, 100, 200, 50, 100, 50}},      // Fire
    {{100, 200, 50, 100, 50, 100, 100, 100, 200, 100, 100, 100, 200, 100, 50}},     // Water
    {{100, 100, 200, 50, 50, 100, 100, 100, 0, 200, 100, 100, 100, 100, 50}},       // Electric
    {{100, 50, 200, 100, 50, 100, 100, 50, 200, 50, 100, 50, 200, 100, 50}},        // Grass
    {{100, 100, 50, 100, 200, 50, 100, 100, 200, 200, 100, 100, 100, 100, 200}},    // Ice
    {{200, 100, 100, 100, 100, 200, 100, 50, 100, 50, 50, 50, 200, 0, 100}},        // Fighting
    {{100, 100, 100, 100, 200, 100, 100, 50, 50, 100, 100, 200, 50, 50, 100}},      // Poison
    {{100, 200, 100, 200, 50, 100, 100, 200, 100, 0, 100, 50, 200, 100, 100}},      // Ground
    {{100, 100, 100, 50, 200, 100, 200, 100, 100, 100, 100, 200, 50, 100, 100}},    // Flying
    {{100, 100, 100, 100, 100, 100, 200, 200, 100, 100, 50, 100, 100, 100, 100}},   // Psychic
    {{100, 50, 100, 100, 200, 100, 50, 200, 100, 50, 200, 100, 100, 50, 100}},      // Bug
    {{100, 200, 100, 100, 100, 200, 50, 100, 50, 200, 100, 200, 100, 100, 100}},    // Rock
    {{0, 100, 100, 100, 100, 100, 100, 100, 100, 100, 0, 100, 100, 200, 100}},      // Ghost
    {{100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 200}},  // Dragon
}};

uint16_t singleTypeEffectivenessPercent(const PokemonType attackerType, const PokemonType defenderType) {
  if (defenderType == PokemonType::None) return 100;
  const std::size_t attackerIndex = static_cast<std::size_t>(attackerType) - 1U;
  const std::size_t defenderIndex = static_cast<std::size_t>(defenderType) - 1U;
  if (attackerIndex >= TYPE_CHART.size() || defenderIndex >= TYPE_CHART.front().size()) return 100;
  return TYPE_CHART[attackerIndex][defenderIndex];
}

}  // namespace

uint16_t typeEffectivenessPercent(const PokemonType attackerType, const PokemonType defenderPrimary,
                                  const PokemonType defenderSecondary) {
  const uint16_t primaryPercent = singleTypeEffectivenessPercent(attackerType, defenderPrimary);
  if (defenderSecondary == PokemonType::None || defenderSecondary == defenderPrimary) return primaryPercent;
  const uint16_t secondaryPercent = singleTypeEffectivenessPercent(attackerType, defenderSecondary);
  return static_cast<uint16_t>(primaryPercent * secondaryPercent / 100U);
}

}  // namespace pokemon

#endif
