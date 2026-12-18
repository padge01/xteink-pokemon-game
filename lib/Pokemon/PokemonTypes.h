#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace pokemon {
constexpr uint16_t KANTO_SPECIES_COUNT = 151;

constexpr uint8_t GYM_TOWN_COUNT = 8;
constexpr uint8_t GYM_COUNT = 13;  // Eight badges, Elite Four, then Blue. Progress counts consecutive wins.
constexpr uint8_t CHAMPION_GYM_INDEX = GYM_COUNT;

constexpr bool isStarterSpecies(uint16_t id) { return id == 1 || id == 4 || id == 7 || id == 25; }

// Non-owning ranges into immutable generated tables. An unknown ID yields an empty view.
template <typename T>
struct TableView {
  const T* entries = nullptr;
  std::size_t count = 0;
  constexpr const T* begin() const { return entries; }
  constexpr const T* end() const { return count ? entries + count : entries; }
  constexpr std::size_t size() const { return count; }
  constexpr bool empty() const { return count == 0; }
  constexpr const T& operator[](std::size_t index) const { return entries[index]; }
};

struct RandomSource {
  void* context = nullptr;
  uint32_t (*below)(void*, uint32_t upperExclusive) = nullptr;
};

using PokedexBits = std::array<uint8_t, (KANTO_SPECIES_COUNT + 7U) / 8U>;

constexpr bool markSpecies(PokedexBits& bits, const uint16_t speciesId) {
  if (speciesId == 0 || speciesId > KANTO_SPECIES_COUNT) return false;
  const uint16_t zeroBased = static_cast<uint16_t>(speciesId - 1U);
  bits[zeroBased / 8U] |= static_cast<uint8_t>(1U << (zeroBased % 8U));
  return true;
}

constexpr bool isSpeciesMarked(const PokedexBits& bits, const uint16_t speciesId) {
  if (speciesId == 0 || speciesId > KANTO_SPECIES_COUNT) return false;
  const uint16_t zeroBased = static_cast<uint16_t>(speciesId - 1U);
  return (bits[zeroBased / 8U] & static_cast<uint8_t>(1U << (zeroBased % 8U))) != 0;
}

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
