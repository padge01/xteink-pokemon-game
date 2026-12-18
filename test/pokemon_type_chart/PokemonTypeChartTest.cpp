#include <gtest/gtest.h>

#include "PokemonTypeChart.h"

namespace pokemon {
using T = PokemonType;

TEST(PokemonTypeChart, GenerationOne) {
  EXPECT_EQ(typeEffectivenessPercent(T::Ghost, T::Psychic), 0);
  EXPECT_EQ(typeEffectivenessPercent(T::Bug, T::Poison), 200);
  EXPECT_EQ(typeEffectivenessPercent(T::Poison, T::Bug), 200);
  EXPECT_EQ(typeEffectivenessPercent(T::Ice, T::Fire), 100);
  EXPECT_EQ(typeEffectivenessPercent(T::Fire, T::Grass), 200);
  EXPECT_EQ(typeEffectivenessPercent(T::Water, T::Grass), 50);
  EXPECT_EQ(typeEffectivenessPercent(T::Dragon, T::Dragon), 200);
  EXPECT_EQ(typeEffectivenessPercent(T::Ghost, T::Normal), 0);
  EXPECT_EQ(typeEffectivenessPercent(T::Normal, T::Ghost), 0);
  EXPECT_EQ(typeEffectivenessPercent(T::Fighting, T::Ghost), 0);
  EXPECT_EQ(typeEffectivenessPercent(T::Ground, T::Flying), 0);
  EXPECT_EQ(typeEffectivenessPercent(T::Electric, T::Ground), 0);
}
TEST(PokemonTypeChart, DualTypes) {
  EXPECT_EQ(typeEffectivenessPercent(T::Ice, T::Flying, T::Dragon), 400);
  EXPECT_EQ(typeEffectivenessPercent(T::Grass, T::Fire, T::Flying), 25);
  EXPECT_EQ(typeEffectivenessPercent(T::Electric, T::Water, T::Ground), 0);
  EXPECT_EQ(typeEffectivenessPercent(T::Fire, T::Grass, T::Water), 100);
  EXPECT_EQ(typeEffectivenessPercent(T::Fire, T::Grass, T::Grass), 200);
  EXPECT_EQ(typeEffectivenessPercent(T::None, T::Water), 100);
  EXPECT_EQ(typeEffectivenessPercent(T::Fire, static_cast<T>(255)), 100);
}
}  // namespace pokemon
