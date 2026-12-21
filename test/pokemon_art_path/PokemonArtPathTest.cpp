#include <gtest/gtest.h>

#include "components/pokemon/PokemonArtPath.h"

TEST(PokemonArtPath, BuildsApprovedKantoIconAndHeroPaths) {
  char path[64]{};
  ASSERT_NE(pokemon::pokemonSpeciesArtPath(1, false, path, sizeof(path)), nullptr);
  EXPECT_STREQ(path, "/pokemon/sprites/001.bmp");
  ASSERT_NE(pokemon::pokemonSpeciesArtPath(151, true, path, sizeof(path)), nullptr);
  EXPECT_STREQ(path, "/pokemon/heroes/151.bmp");
}

TEST(PokemonArtPath, RejectsSpeciesOutsideTheOriginal151) {
  char path[64] = "unchanged";
  EXPECT_EQ(pokemon::pokemonSpeciesArtPath(0, false, path, sizeof(path)), nullptr);
  EXPECT_STREQ(path, "");
  EXPECT_EQ(pokemon::pokemonSpeciesArtPath(172, false, path, sizeof(path)), nullptr);
  EXPECT_STREQ(path, "");
}

TEST(PokemonArtPath, BuildsDedicatedOrientationSpecificPokedexPaths) {
  char path[64]{};
  ASSERT_NE(pokemon::pokemonPokedexArtPath(1, false, path, sizeof(path)), nullptr);
  EXPECT_STREQ(path, "/pokemon/pokedex/portrait/001.bmp");
  ASSERT_NE(pokemon::pokemonPokedexArtPath(29, true, path, sizeof(path)), nullptr);
  EXPECT_STREQ(path, "/pokemon/pokedex/landscape/029.bmp");
  ASSERT_NE(pokemon::pokemonPokedexArtPath(151, false, path, sizeof(path)), nullptr);
  EXPECT_STREQ(path, "/pokemon/pokedex/portrait/151.bmp");
}

TEST(PokemonArtPath, BuildsStonePathsButLeavesLinkCableBlank) {
  char path[80]{};
  ASSERT_NE(pokemon::pokemonItemArtPath(pokemon::EvolutionItem::ThunderStone, false, path, sizeof(path)), nullptr);
  EXPECT_STREQ(path, "/pokemon/items/thunder-stone.bmp");
  ASSERT_NE(pokemon::pokemonItemArtPath(pokemon::EvolutionItem::MoonStone, true, path, sizeof(path)), nullptr);
  EXPECT_STREQ(path, "/pokemon/heroes/items/moon-stone.bmp");
  EXPECT_EQ(pokemon::pokemonItemArtPath(pokemon::EvolutionItem::LinkCable, false, path, sizeof(path)), nullptr);
  EXPECT_STREQ(path, "");
}

TEST(PokemonArtPath, RejectsMissingOrTruncatedOutput) {
  char path[8] = "old";
  EXPECT_EQ(pokemon::pokemonSpeciesArtPath(1, true, nullptr, 0), nullptr);
  EXPECT_EQ(pokemon::pokemonPokedexArtPath(4, false, path, sizeof(path)), nullptr);
  EXPECT_STREQ(path, "");
  EXPECT_EQ(pokemon::pokemonSpeciesArtPath(25, true, path, sizeof(path)), nullptr);
  EXPECT_STREQ(path, "");
}

TEST(PokemonArtPath, OptionalUiAndBattleFiles) {
  using namespace pokemon;
  EXPECT_STREQ(pokemonUiArtPath(UiArt::Font), "/pokemon/ui/font.bmp");
  EXPECT_STREQ(pokemonUiArtPath(UiArt::Frame), "/pokemon/ui/frame.bmp");
  EXPECT_STREQ(pokemonUiArtPath(UiArt::Oak), "/pokemon/ui/oak.bmp");
  EXPECT_STREQ(pokemonUiArtPath(UiArt::Ball), "/pokemon/ui/pokeball.bmp");
  EXPECT_STREQ(pokemonUiArtPath(UiArt::Table), "/pokemon/ui/table.bmp");
  EXPECT_STREQ(pokemonUiArtPath(UiArt::SmallTable), "/pokemon/ui/table-small.bmp");
  EXPECT_STREQ(pokemonUiArtPath(UiArt::Badges), "/pokemon/ui/badges.bmp");
  EXPECT_STREQ(pokemonUiArtPath(UiArt::Player), "/pokemon/trainers/red.bmp");
  EXPECT_EQ(pokemonUiArtPath(static_cast<UiArt>(42)), nullptr);
  char path[40];
  EXPECT_STREQ(pokemonGymArtPath(1, path, sizeof(path)), "/pokemon/trainers/gym-01.bmp");
  EXPECT_STREQ(pokemonGymArtPath(13, path, sizeof(path)), "/pokemon/trainers/gym-13.bmp");
  EXPECT_EQ(pokemonGymArtPath(0, path, sizeof(path)), nullptr);
  EXPECT_EQ(pokemonGymArtPath(14, path, sizeof(path)), nullptr);
  EXPECT_STREQ(pokemonTrainerArtPath(0, path, sizeof(path)), "/pokemon/trainers/class-00.bmp");
  EXPECT_STREQ(pokemonTrainerArtPath(7, path, sizeof(path)), "/pokemon/trainers/class-07.bmp");
  EXPECT_STREQ(pokemonTrainerArtPath(17, path, sizeof(path)), "/pokemon/trainers/class-17.bmp");
  EXPECT_EQ(pokemonTrainerArtPath(18, path, sizeof(path)), nullptr);
  EXPECT_STREQ(pokemonBagItemArtPath(6, path, sizeof(path)), "/pokemon/heroes/items/link-cable.bmp");
  EXPECT_STREQ(pokemonBagItemArtPath(10, path, sizeof(path)), "/pokemon/heroes/items/master-ball.bmp");
  EXPECT_STREQ(pokemonBagItemArtPath(15, path, sizeof(path)), "/pokemon/heroes/items/revive.bmp");
  EXPECT_STREQ(pokemonBagItemArtPath(23, path, sizeof(path)), "/pokemon/heroes/items/full-heal.bmp");
  EXPECT_EQ(pokemonBagItemArtPath(99, path, sizeof(path)), nullptr);
  EXPECT_STREQ(pokemonBackArtPath(4, path, sizeof(path)), "/pokemon/backs/004.bmp");
  EXPECT_STREQ(pokemonFrontArtPath(151, 3, path, sizeof(path)), "/pokemon/ui/151-3.bmp");
  EXPECT_EQ(pokemonBackArtPath(152, path, sizeof(path)), nullptr);
  EXPECT_EQ(pokemonBackArtPath(0, path, sizeof(path)), nullptr);
  EXPECT_EQ(pokemonBackArtPath(1, path, 5), nullptr);
  EXPECT_STREQ(path, "");
  EXPECT_EQ(pokemonFrontArtPath(4, 6, path, sizeof(path)), nullptr);
  EXPECT_EQ(pokemonFrontArtPath(4, 4, nullptr, 0), nullptr);
}
