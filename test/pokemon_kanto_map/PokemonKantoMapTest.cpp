#include <gtest/gtest.h>

#include <algorithm>

#include "PokemonKantoMap.h"
#include "PokemonSpecies.h"

namespace pokemon {
namespace {
constexpr RandomSource first{nullptr, [](void*, uint32_t) { return 0U; }};
constexpr RandomSource last{nullptr, [](void*, uint32_t n) { return n - 1; }};

TEST(PokemonKantoMap, MainPathMinutesAndPools) {
  ASSERT_EQ(kantoAreaCount(), 27);
  EXPECT_EQ(kantoArea(27), nullptr);
  EXPECT_TRUE(kantoWildPool(255).empty());
  EXPECT_EQ(kantoArea(1)->stepsToNext, 45);
  EXPECT_EQ(kantoArea(24)->stepsToNext, 225);
  unsigned minutes = 0;
  PokedexBits wild{};
  for (uint8_t id = 0; id < kantoAreaCount(); ++id) {
    const auto* area = kantoArea(id);
    ASSERT_NE(area, nullptr);
    EXPECT_EQ(area->areaId, id);
    EXPECT_EQ(kantoWildPool(id).empty(), area->isTown);
    if (id < MAP_INDIGO_PLATEAU) minutes += area->stepsToNext;
    for (const auto& entry : kantoWildPool(id)) {
      const auto* species = speciesData(entry.speciesId);
      ASSERT_NE(species, nullptr);
      EXPECT_EQ(species->acquisition, Acquisition::Wild);
      markSpecies(wild, entry.speciesId);
      EXPECT_GT(entry.weight, 0);
    }
  }
  EXPECT_EQ(minutes, 1500U);
  PokedexBits obtainable = wild;
  for (uint16_t starter : {1, 4, 7}) markSpecies(obtainable, starter);
  for (uint16_t legendary : {144, 145, 146, 150}) markSpecies(obtainable, legendary);
  // Every Kanto evolution points forward, so a single pass covers each chain.
  for (uint16_t id = 1; id <= 150; ++id) {
    SCOPED_TRACE(id);
    if (id <= 9) {
      EXPECT_FALSE(isSpeciesMarked(wild, id));
    } else {
      EXPECT_EQ(isSpeciesMarked(wild, id), speciesData(id)->acquisition == Acquisition::Wild);
    }
    ASSERT_TRUE(isSpeciesMarked(obtainable, id));
    for (const auto& rule : evolutionsFor(id)) markSpecies(obtainable, rule.targetSpeciesId);
  }
}

TEST(PokemonKantoMap, ExactArrivalsAndSingleMinuteParity) {
  MapPosition map;
  advanceMapSteps(map, 44, 0);
  EXPECT_EQ(map.area, 1);
  EXPECT_EQ(map.steps, 44);
  EXPECT_TRUE(advanceMapSteps(map, 1, 0).arrivedInTown);
  EXPECT_EQ(map.area, 2);
  EXPECT_EQ(map.steps, 0);
  advanceMapSteps(map, 104, 0);
  EXPECT_EQ(map.area, 4);
  const auto arrival = advanceMapSteps(map, 1, 0);
  EXPECT_TRUE(arrival.arrivedInTown);
  EXPECT_TRUE(arrival.blockedByGym);
  EXPECT_EQ(arrival.blockingGymIndex, 1);
  EXPECT_EQ(map.area, 5);
  EXPECT_EQ(map.bankedSteps, 0);
  EXPECT_EQ(advanceMapSteps(map, 165, 1).blockingGymIndex, 2);
  EXPECT_EQ(map.area, 8);
  EXPECT_EQ(advanceMapSteps(map, 1185, 8).currentArea, 25);
  EXPECT_EQ(advanceMapSteps(map, 65535, 13).currentArea, 25);

  MapPosition single;
  for (int minute = 1; minute <= 1500; ++minute) {
    advanceMapSteps(single, 1, 8);
    ASSERT_TRUE(kantoMapValid(single, 8));
    if (minute < 1500) {
      ASSERT_LT(single.area, 25);
    }
  }
  EXPECT_EQ(single.area, map.area);
  EXPECT_EQ(single.steps, 0);
}

TEST(PokemonKantoMap, GateBanksAtMostHalfRouteAndReleasesOnce) {
  MapPosition map;
  EXPECT_TRUE(advanceMapSteps(map, 170, 0).blockedByGym);
  EXPECT_EQ(map.bankedSteps, 20);
  advanceMapSteps(map, 65535, 0);
  EXPECT_EQ(map.bankedSteps, 30);  // 50% of Route 3 (60 min)
  EXPECT_EQ(applyBankedStepsAfterGymWin(map, 1).currentArea, 6);
  EXPECT_EQ(map.steps, 30);
  EXPECT_EQ(map.bankedSteps, 0);
  EXPECT_FALSE(applyBankedStepsAfterGymWin(map, 1).movedArea);
  for (uint8_t gym = 2; gym <= 8; ++gym) {
    const auto stop = advanceMapSteps(map, 65535, gym - 1);
    ASSERT_EQ(stop.blockingGymIndex, gym);
    EXPECT_EQ(map.bankedSteps, kantoArea(map.area + 1)->stepsToNext / 2);
    applyBankedStepsAfterGymWin(map, gym);
    EXPECT_EQ(map.bankedSteps, 0);
  }
  advanceMapSteps(map, 65535, 8);
  EXPECT_EQ(map.area, 25);
}

TEST(PokemonKantoMap, FlyCampAndResume) {
  MapPosition map;
  bool town = false;
  advanceMapSteps(map, 25, 0);
  EXPECT_FALSE(flyToMapArea(map, 2, 0, town));
  EXPECT_TRUE(toggleCamp(map));
  EXPECT_FALSE(advanceMapSteps(map, 500, 0).movedArea);
  EXPECT_EQ(map.steps, 25);
  uint16_t species = 0;
  uint8_t level = 0;
  EXPECT_TRUE(rollAreaWildEncounter(map.area, {}, 0, first, species, level));
  EXPECT_EQ(species, 16);
  EXPECT_EQ(level, 2);
  EXPECT_FALSE(toggleCamp(map));
  advanceMapSteps(map, 150, 0);
  EXPECT_EQ(map.bankedSteps, 25);
  EXPECT_TRUE(flyToMapArea(map, 1, 0, town));
  EXPECT_FALSE(town);
  EXPECT_TRUE(map.camping);
  advanceMapSteps(map, 500, 0);
  EXPECT_EQ(map.area, 1);
  EXPECT_TRUE(flyToMapArea(map, 5, 0, town));
  EXPECT_TRUE(town);
  EXPECT_FALSE(map.camping);
  EXPECT_EQ(applyBankedStepsAfterGymWin(map, 1).currentArea, 6);
  EXPECT_EQ(map.steps, 25);
}

TEST(PokemonKantoMap, CaveRequiresChampionAndNeverLeaksIntoIndigo) {
  MapPosition map;
  advanceMapSteps(map, 1500, 8);
  bool town = false;
  uint16_t species = 0;
  uint8_t level = 0;
  EXPECT_FALSE(flyToMapArea(map, 26, 12, town));
  EXPECT_FALSE(rollAreaWildEncounter(26, {}, 12, first, species, level));
  EXPECT_EQ(map.area, 25);
  ASSERT_TRUE(rollAreaWildEncounter(25, {}, 13, last, species, level));
  EXPECT_EQ(level, 48);
  EXPECT_TRUE(flyToMapArea(map, 26, 13, town));
  EXPECT_FALSE(town);
  EXPECT_EQ(map.highestUnlockedArea, 25);
  EXPECT_FALSE(kantoMapValid(map, 12));
  EXPECT_TRUE(kantoMapValid(map, 13));
  EXPECT_EQ(advanceMapSteps(map, 500, 13).currentArea, 26);
  ASSERT_TRUE(rollAreaWildEncounter(26, {}, 13, first, species, level));
  EXPECT_EQ(species, 150);
  EXPECT_EQ(level, 70);
  ASSERT_TRUE(rollAreaWildEncounter(26, {}, 13, last, species, level));
  EXPECT_EQ(level, 68);
  EXPECT_TRUE(flyToMapArea(map, 25, 14, town));
  EXPECT_TRUE(town);
  const auto* cave = kantoArea(26);
  EXPECT_STREQ(cave->name, "Cerulean Cave");
  EXPECT_EQ(cave->mapX, 55);
  EXPECT_EQ(cave->mapY, 10);
  EXPECT_EQ(cave->minLevel, 55);
  EXPECT_EQ(cave->stepsToNext, 0);
  const auto pool = kantoWildPool(26);
  for (uint16_t id : {132, 113, 112, 82, 143, 148, 65, 94, 68, 76, 40, 49, 64, 42, 26}) {
    EXPECT_TRUE(std::any_of(pool.begin(), pool.end(), [id](const auto& entry) { return entry.speciesId == id; }));
  }
}

TEST(PokemonKantoMap, BirdsStayLocalAndMewRequiresFirst150) {
  PokedexBits caught{};
  uint16_t species = 0;
  uint8_t level = 0;
  // Zapdos in Rock Tunnel requires Badge 5 (Surf / Fuchsia), never ambushing Badge 3 players.
  ASSERT_TRUE(rollAreaWildEncounter(11, caught, 3, first, species, level));
  EXPECT_NE(species, 145);
  EXPECT_LE(level, 21);
  ASSERT_TRUE(rollAreaWildEncounter(11, caught, 4, first, species, level));
  EXPECT_NE(species, 145);
  ASSERT_TRUE(rollAreaWildEncounter(11, caught, 5, first, species, level));
  EXPECT_EQ(species, 145);
  EXPECT_EQ(level, 50);

  for (uint8_t area = 0; area < 26; ++area) {
    ASSERT_TRUE(rollAreaWildEncounter(area, caught, 13, first, species, level));
    uint16_t bird = area == 20 ? 144 : area == 11 ? 145 : area == 24 ? 146 : 0;
    if (bird) {
      EXPECT_EQ(species, bird);
      EXPECT_EQ(level, 50);
    } else {
      EXPECT_LT(level, 50);
    }
  }
  // Once a legendary is caught, it is one-of-a-kind and does not spawn again.
  PokedexBits caughtBirds{};
  for (uint16_t id : {144, 145, 146, 150}) ASSERT_TRUE(markSpecies(caughtBirds, id));
  for (uint8_t area : {11, 20, 24, 26}) {
    ASSERT_TRUE(rollAreaWildEncounter(area, caughtBirds, 13, first, species, level));
    EXPECT_NE(species, 144);
    EXPECT_NE(species, 145);
    EXPECT_NE(species, 146);
    EXPECT_NE(species, 150);
  }
  for (uint16_t id = 1; id < 150; ++id) ASSERT_TRUE(markSpecies(caught, id));
  ASSERT_TRUE(rollAreaWildEncounter(1, caught, 13, first, species, level));
  EXPECT_NE(species, 151);
  ASSERT_TRUE(markSpecies(caught, 150));
  ASSERT_TRUE(rollAreaWildEncounter(1, caught, 13, first, species, level));
  EXPECT_EQ(species, 151);
  EXPECT_EQ(level, 70);
  ASSERT_TRUE(markSpecies(caught, 151));
  ASSERT_TRUE(rollAreaWildEncounter(1, caught, 13, first, species, level));
  EXPECT_NE(species, 151);
}

TEST(PokemonKantoMap, UncaughtSpeciesHaveTripleWeight) {
  // Route 1 has two equal 40-weight entries. Once the entire Pidgey line (16-18) is caught, Rattata starts at 40 of
  // 160.
  PokedexBits caught{};
  markSpecies(caught, 16);
  markSpecies(caught, 17);
  markSpecies(caught, 18);
  uint16_t species = 0;
  uint8_t level = 0;
  const RandomSource boundary{nullptr, [](void*, uint32_t n) { return n == 160 ? 40U : 0U; }};
  ASSERT_TRUE(rollAreaWildEncounter(1, caught, 0, boundary, species, level));
  EXPECT_EQ(species, 19);
}

TEST(PokemonKantoMap, CaughtSpeciesWithUncaughtEvolutionKeepsTripleWeight) {
  // Catching only Pidgey (16) leaves Pidgeotto/Pidgeot uncaught, so Pidgey retains 3x weight (120 of 240).
  PokedexBits caught{};
  markSpecies(caught, 16);
  uint16_t species = 0;
  uint8_t level = 0;
  const RandomSource stillPidgey{nullptr, [](void*, uint32_t n) { return n == 240 ? 119U : 0U; }};
  ASSERT_TRUE(rollAreaWildEncounter(1, caught, 0, stillPidgey, species, level));
  EXPECT_EQ(species, 16);
  const RandomSource nowRattata{nullptr, [](void*, uint32_t n) { return n == 240 ? 120U : 0U; }};
  ASSERT_TRUE(rollAreaWildEncounter(1, caught, 0, nowRattata, species, level));
  EXPECT_EQ(species, 19);
}

TEST(PokemonKantoMap, InvalidInputsPreserveState) {
  MapPosition map;
  map.area = 255;
  EXPECT_FALSE(kantoMapValid(map, 13));
  EXPECT_FALSE(advanceMapSteps(map, 100, 13).movedArea);
  EXPECT_EQ(map.area, 255);
  uint16_t species = 7;
  uint8_t level = 8;
  const RandomSource invalid{nullptr, [](void*, uint32_t n) { return n; }};
  EXPECT_FALSE(rollAreaWildEncounter(1, {}, 0, invalid, species, level));
  EXPECT_FALSE(rollAreaWildEncounter(26, {}, 13, invalid, species, level));
  EXPECT_FALSE(rollAreaWildEncounter(255, {}, 13, first, species, level));
  EXPECT_EQ(species, 7);
  EXPECT_EQ(level, 8);
}

TEST(PokemonKantoMap, BitmapAndCaveRing) {
  const auto art = kantoMapArt();
  ASSERT_NE(art.bits, nullptr);
  ASSERT_EQ(art.width, 160);
  ASSERT_EQ(art.height, 144);
  EXPECT_TRUE(std::any_of(art.bits, art.bits + 2880, [](auto b) { return b != 0; }));
  constexpr uint8_t ring[] = {0, 0x18, 0x24, 0x42, 0x42, 0x24, 0x18, 0};
  for (int row = 0; row < 8; ++row) EXPECT_EQ(art.bits[(16 + row) * 20 + 11], ring[row]);
}
}  // namespace
}  // namespace pokemon
