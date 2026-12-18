#include <gtest/gtest.h>

#include "PokemonBattleTypes.h"

namespace pokemon {
TEST(PokemonData, SpeciesStatsAndLearnsets) {
  for (uint16_t id : {0, 152, 65535}) {
    EXPECT_EQ(speciesData(id), nullptr);
    EXPECT_EQ(baseStatsFor(id), nullptr);
    EXPECT_TRUE(evolutionsFor(id).empty());
    EXPECT_TRUE(learnsetFor(id).empty());
  }
  for (uint16_t id = 1; id <= KANTO_SPECIES_COUNT; ++id) {
    SCOPED_TRACE(id);
    const auto* species = speciesData(id);
    ASSERT_NE(species, nullptr);
    EXPECT_EQ(species->speciesId, id);
    EXPECT_NE(species->primaryType, PokemonType::None);
    EXPECT_LE(species->primaryType, PokemonType::Dragon);
    EXPECT_LE(species->secondaryType, PokemonType::Dragon);
    const auto* stats = baseStatsFor(id);
    ASSERT_NE(stats, nullptr);
    EXPECT_TRUE(stats->hp && stats->attack && stats->defense && stats->special && stats->speed);
    EXPECT_FALSE(learnsetFor(id).empty());
    uint8_t previous = 0;
    for (const auto& move : learnsetFor(id)) {
      EXPECT_NE(moveData(move.moveId), nullptr);
      EXPECT_GE(move.level, previous);
      EXPECT_GE(move.level, 1);
      EXPECT_LE(move.level, 100);
      previous = move.level;
    }
    for (const auto& rule : evolutionsFor(id)) {
      EXPECT_GT(rule.targetSpeciesId, id);
      EXPECT_NE(speciesData(rule.targetSpeciesId), nullptr);
      EXPECT_EQ(rule.item == EvolutionItem::None, rule.trigger == EvolutionTrigger::Level);
    }
    EXPECT_EQ(isStarterSpecies(id), id == 1 || id == 4 || id == 7 || id == 25);
  }
  EXPECT_EQ(baseStatsFor(6)->special, 85);
  EXPECT_EQ(baseStatsFor(25)->defense, 30);
  EXPECT_EQ(baseStatsFor(113)->special, 105);
  EXPECT_EQ(speciesData(35)->primaryType, PokemonType::Normal);
  EXPECT_EQ(speciesData(81)->secondaryType, PokemonType::None);
}

TEST(PokemonData, StarterAndBranchingEvolutions) {
  for (uint16_t id : {1, 4, 7}) {
    ASSERT_EQ(evolutionsFor(id).size(), 1U);
    EXPECT_EQ(evolutionsFor(id)[0].targetSpeciesId, id + 1);
    EXPECT_EQ(evolutionsFor(id)[0].minimumLevel, 16);
    ASSERT_EQ(evolutionsFor(id + 1).size(), 1U);
    EXPECT_EQ(evolutionsFor(id + 1)[0].targetSpeciesId, id + 2);
    EXPECT_EQ(evolutionsFor(id + 1)[0].minimumLevel, id == 1 ? 32 : 36);
    EXPECT_TRUE(evolutionsFor(id + 2).empty());
  }
  ASSERT_EQ(evolutionsFor(25).size(), 1U);
  EXPECT_EQ(evolutionsFor(25)[0].item, EvolutionItem::ThunderStone);
  EXPECT_EQ(evolutionsFor(25)[0].targetSpeciesId, 26);
  const auto branches = evolutionsFor(133);
  ASSERT_EQ(branches.size(), 3U);
  EXPECT_EQ(branches[0].item, EvolutionItem::WaterStone);
  EXPECT_EQ(branches[1].item, EvolutionItem::ThunderStone);
  EXPECT_EQ(branches[2].item, EvolutionItem::FireStone);
}

TEST(PokemonData, MovesAndItems) {
  EXPECT_EQ(moveData(0), nullptr);
  EXPECT_EQ(moveData(MOVE_COUNT + 1), nullptr);
  for (uint8_t i = 1; i <= MOVE_COUNT; ++i) {
    const auto* move = moveData(i);
    ASSERT_NE(move, nullptr);
    EXPECT_EQ(move->moveId, i);
    EXPECT_LE(move->type, PokemonType::Dragon);
    EXPECT_LE(move->accuracy, 100);
    EXPECT_GT(move->pp, 0);
    EXPECT_LE(move->ailmentChance, 100);
  }
  EXPECT_EQ(moveData(33)->power, 35);
  EXPECT_EQ(moveData(33)->accuracy, 95);
  EXPECT_EQ(moveData(44)->type, PokemonType::Normal);
  EXPECT_EQ(moveData(7)->category, MoveCategory::Special);
  EXPECT_EQ(moveData(85)->power, 95);
  EXPECT_EQ(itemData(0), nullptr);
  EXPECT_EQ(itemData(ITEM_COUNT + 1), nullptr);
  for (uint8_t i = 1; i <= ITEM_COUNT; ++i) {
    const auto* item = itemData(i);
    ASSERT_NE(item, nullptr);
    EXPECT_EQ(item->itemId, i);
    EXPECT_EQ(item->category == ItemCategory::Stone, i <= 6);
    EXPECT_EQ(item->category == ItemCategory::Machine, moveData(item->teachesMoveId) != nullptr);
  }
  EXPECT_EQ(itemData(7)->category, ItemCategory::Ball);
  EXPECT_EQ(itemData(11)->effectValue, 20);
}

TEST(PokemonData, GymOrderTeamsAndRematches) {
  for (uint8_t id : {0, 14, 255}) {
    EXPECT_EQ(gymData(id), nullptr);
    EXPECT_TRUE(gymTeamFor(id).empty());
    EXPECT_EQ(gymTeamLevel(id, 0, 13), 0);
  }
  uint8_t previous = 0;
  for (uint8_t id = 1; id <= GYM_COUNT; ++id) {
    ASSERT_NE(gymData(id), nullptr);
    const auto team = gymTeamFor(id);
    ASSERT_FALSE(team.empty());
    EXPECT_LE(team.size(), MAX_GYM_TEAM_SIZE);
    EXPECT_EQ(gymProgressFor(id - 1, id), GymProgress::Available);
    EXPECT_EQ(gymProgressFor(id, id), GymProgress::Defeated);
    if (id > 1) {
      EXPECT_EQ(gymProgressFor(id - 2, id), GymProgress::Locked);
    }
    EXPECT_GT(gymTeamLevel(id, 0, 13), previous);
    previous = gymTeamLevel(id, 0, 13);
    for (uint8_t slot = 0; slot < team.size(); ++slot) {
      const auto& member = team[slot];
      EXPECT_NE(speciesData(member.speciesId), nullptr);
      EXPECT_NE(member.moves[0], 0);
      for (auto move : member.moves) EXPECT_LE(move, MOVE_COUNT);
      EXPECT_EQ(gymTeamLevel(id, slot, 12), member.level);
      EXPECT_GT(gymTeamLevel(id, slot, 13), member.level);
      EXPECT_LE(gymTeamLevel(id, slot, 13), 80);
    }
    EXPECT_EQ(gymTeamLevel(id, team.size(), 13), 0);
  }
  EXPECT_STREQ(gymData(1)->leaderName, "Brock");
  EXPECT_STREQ(gymData(13)->leaderName, "Blue");
  EXPECT_EQ(gymTeamLevel(1, 0, 13), 58);
  EXPECT_EQ(gymTeamLevel(1, 1, 13), 62);
  EXPECT_EQ(gymTeamLevel(13, 0, 13), 75);
  EXPECT_EQ(gymTeamLevel(13, 5, 13), 80);
  EXPECT_EQ(championFinalSlotFor(1).speciesId, 6);
  EXPECT_EQ(championFinalSlotFor(4).speciesId, 9);
  EXPECT_EQ(championFinalSlotFor(7).speciesId, 3);
}
}  // namespace pokemon
