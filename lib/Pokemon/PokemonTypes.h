#pragma once

#include <cstdint>

namespace pokemon {
constexpr uint16_t KANTO_SPECIES_COUNT = 151;

enum class EvolutionItem : uint8_t {
  None = 0,
  MoonStone = 1,
  FireStone = 2,
  ThunderStone = 3,
  WaterStone = 4,
  LeafStone = 5,
  LinkCable = 6,
};
}  // namespace pokemon
