#include <gtest/gtest.h>

#include <memory>

#include "PokemonGame.h"
#include "PokemonTrainers.h"
namespace {
using namespace pokemon;
constexpr RandomSource low{nullptr, [](void*, uint32_t) { return 0U; }};
constexpr RandomSource high{nullptr, [](void*, uint32_t n) { return n - 1; }};

TEST(PokemonGame, FourStartersAndGenderRolls) {
  for (uint16_t id : {1, 4, 7, 25}) {
    PokemonState s;
    EXPECT_FALSE(startNewGame(s, 2, low));
    ASSERT_TRUE(startNewGame(s, id, low, "Leaf"));
    EXPECT_FALSE(startNewGame(s, id, high));
    const auto& p = s.party.members[0];
    EXPECT_EQ(s.party.count, 1);
    EXPECT_EQ(p.speciesId, id);
    EXPECT_EQ(p.level, 5);
    EXPECT_EQ(p.totalXp, xpRequired(5));
    EXPECT_EQ(p.gender, Gender::Female);
    EXPECT_STREQ(p.nickname, "Leaf");
    EXPECT_EQ(p.hp, recordMaxHp(p));
    EXPECT_EQ(s.map.area, 0);
    EXPECT_TRUE(isSpeciesMarked(s.seen, id) && isSpeciesMarked(s.caught, id));
    EXPECT_EQ(s.bag[BagItem::PokeBall], 10);
    EXPECT_EQ(s.bag[BagItem::Potion], 2);
    for (int i = 0; i < 2; ++i) {
      ASSERT_NE(p.moves[i].moveId, 0);
      EXPECT_EQ(p.moves[i].currentPp, moveData(p.moves[i].moveId)->pp);
    }
    PokemonState other;
    ASSERT_TRUE(startNewGame(other, id, high));
    EXPECT_EQ(other.party.members[0].gender, Gender::Male);
    EXPECT_STREQ(other.party.members[0].nickname, "");
  }
}
TEST(PokemonGame, BankIsAppliedExactlyOnceAndOddMinutesCarryForAllSix) {
  PokemonState s;
  applyCreditedMinutes(s, 11, {});
  ASSERT_TRUE(startNewGame(s, 1, low));
  EXPECT_EQ(s.readingMinutes, 11u);
  EXPECT_EQ(s.bankedMinutes, 0u);
  EXPECT_EQ(s.map.steps, 11);
  EXPECT_EQ(s.party.members[0].totalXp, xpRequired(5) + 5);
  s.party.members.fill(s.party.members[0]);
  s.party.count = 6;
  applyCreditedMinutes(s, 1, high);
  for (const auto& p : s.party.members) EXPECT_EQ(p.totalXp, xpRequired(5) + 6);
}

TEST(PokemonGame, FiftyHoursAndBatchIndependentRolls) {
  PokemonState a;
  startNewGame(a, 4, low);
  a.battleProgress = 8;
  auto b = a;
  applyCreditedMinutes(a, 3000, high);
  for (int i = 0; i < 3000; ++i) applyCreditedMinutes(b, 1, high);
  EXPECT_EQ(a.map.area, MAP_INDIGO_PLATEAU);
  EXPECT_EQ(a.map.area, b.map.area);
  EXPECT_EQ(a.party.members[0].totalXp, xpRequired(5) + 1500);
  EXPECT_EQ(a.party.members[0].totalXp, b.party.members[0].totalXp);
  EXPECT_EQ(a.bag.counts, b.bag.counts);
  for (int i = 0; i < WILD_CAPACITY; ++i) {
    EXPECT_EQ(a.wild[i].speciesId, b.wild[i].speciesId);
    EXPECT_EQ(a.wild[i].level, b.wild[i].level);
  }
}
TEST(PokemonGame, CrossingTownHealsUnlessPaused) {
  for (bool paused : {false, true}) {
    PokemonState s;
    startNewGame(s, 1, low);
    auto& p = s.party.members[0];
    p.status = Ailment::Poison;
    p.hp = 1;
    p.moves[0].currentPp = 0;
    if (paused) s.savedBattle.kind = BattleKind::Wild;
    applyCreditedMinutes(s, 100, low);
    EXPECT_EQ(s.map.area, 3);
    EXPECT_EQ(p.status, paused ? Ailment::Poison : Ailment::None);
    EXPECT_EQ(p.moves[0].currentPp, paused ? 0 : moveData(p.moves[0].moveId)->pp);
    EXPECT_EQ(p.hp == recordMaxHp(p), !paused);
  }
}
TEST(PokemonGame, RouteGuaranteesAndHourlyStonePreference) {
  PokemonState s;
  startNewGame(s, 25, low);
  applyCreditedMinutes(s, 1, high);
  ASSERT_TRUE(toggleCamp(s));
  applyCreditedMinutes(s, 58, high);
  EXPECT_EQ(s.wildCount, 0);
  applyCreditedMinutes(s, 1, high);
  EXPECT_EQ(s.wildCount, 1);
  applyCreditedMinutes(s, 59, high);
  EXPECT_EQ(s.trainerCount, 0);
  applyCreditedMinutes(s, 1, high);
  EXPECT_EQ(s.trainerCount, 1);
  applyCreditedMinutes(s, 60, low);
  EXPECT_EQ(s.bag.counts[3], 1);
  EXPECT_EQ(s.bag[BagItem::PokeBall], 11);
  EXPECT_EQ(s.bag[BagItem::Potion], 3);
  EXPECT_EQ(s.trainerCount, 2);
  EXPECT_EQ(s.map.steps, 1);
}
TEST(PokemonGame, TownOnlyRollsWildAndProtectsUncaughtQueue) {
  PokemonState s;
  startNewGame(s, 1, low);
  toggleCamp(s);
  s.wildCount = 4;
  for (int i = 0; i < 4; ++i) s.wild[i].speciesId = 30 + i;
  applyCreditedMinutes(s, 60, low);
  EXPECT_EQ(s.trainerCount, 0);
  EXPECT_EQ(s.wild[0].speciesId, 30);
  markSpecies(s.caught, 31);
  applyCreditedMinutes(s, 15, low);
  EXPECT_EQ(s.wildCount, 4);
  EXPECT_EQ(s.wild[0].speciesId, 30);
  EXPECT_EQ(s.wild[1].speciesId, 32);
  EXPECT_EQ(s.wild[2].speciesId, 33);
  EXPECT_EQ(s.wild[3].speciesId, 16);
}
TEST(PokemonGame, CaveMewtwoAndFinalMew) {
  PokemonState s;
  startNewGame(s, 1, low);
  EXPECT_FALSE(flyToArea(s, MAP_CERULEAN_CAVE));
  s.battleProgress = 13;
  ASSERT_TRUE(flyToArea(s, MAP_CERULEAN_CAVE));
  applyCreditedMinutes(s, 15, low);
  EXPECT_EQ(s.wild[0].speciesId, 150);
  EXPECT_EQ(s.wild[0].level, 70);
  for (int i = 1; i <= 150; ++i) markSpecies(s.caught, i);
  applyCreditedMinutes(s, 15, low);
  EXPECT_EQ(s.wild[1].speciesId, 151);
  EXPECT_EQ(s.wild[1].level, 70);
}
TEST(PokemonGame, BothPostGameClassesStayWithinRange) {
  for (auto rng : {low, high}) {
    PokemonState s;
    startNewGame(s, 1, low);
    s.battleProgress = 13;
    s.trainerMisses = 3;
    applyCreditedMinutes(s, 30, rng);
    ASSERT_EQ(s.trainerCount, 1);
    const auto t = s.trainers[0];
    EXPECT_EQ(t.level, rng.below == low.below ? 55 : 75);
    EXPECT_EQ(t.trainerClass, rng.below == low.below ? TrainerClass::Ace : TrainerClass::Cooltrainer);
    auto& team = s.savedBattle.team;
    ASSERT_EQ(buildTrainerTeam(t, team), 3);
    for (int i = 0; i < 3; ++i) {
      EXPECT_GE(team[i].level, 55);
      EXPECT_LE(team[i].level, 75);
    }
  }
}
TEST(PokemonGame, MultipleMoveChoicesAndLevelEvolution) {
  PokemonState s;
  startNewGame(s, 1, low);
  auto& p = s.party.members[0];
  EXPECT_FALSE(evolvePokemon(s, 0));
  grantXp(p, xpRequired(27) - p.totalXp);
  EXPECT_EQ(p.hp, recordMaxHp(p));
  EXPECT_EQ(p.moves[2].moveId, 73);
  EXPECT_EQ(p.moves[3].moveId, 22);
  EXPECT_EQ(waitingMove(p), 77);
  EXPECT_FALSE(evolvePokemon(s, 0));
  ASSERT_TRUE(resolveMove(s, 0, 0));
  EXPECT_EQ(p.moves[0].moveId, 77);
  EXPECT_EQ(waitingMove(p), 75);
  ASSERT_TRUE(resolveMove(s, 0, 4));
  ASSERT_TRUE(evolvePokemon(s, 0));
  EXPECT_EQ(p.speciesId, 2);
  EXPECT_TRUE(isSpeciesMarked(s.caught, 2));
  EXPECT_EQ(p.hp, recordMaxHp(p));
  for (int id = 1; id <= 151; ++id) EXPECT_LE(learnsetFor(id).size(), 16u);
}
TEST(PokemonGame, ManagePartyWithoutStrandingPlayer) {
  auto state = std::make_unique<PokemonState>();
  auto& s = *state;
  ASSERT_TRUE(startNewGame(s, 4, low));
  EXPECT_FALSE(deposit(s, 0));
  ASSERT_TRUE(createRecord(s.box.members[0], 25, 11, low));
  s.box.count = 1;
  ASSERT_TRUE(withdraw(s, 0));
  EXPECT_FALSE(withdraw(s, 0));
  ASSERT_TRUE(setLead(s, 1));
  EXPECT_EQ(s.party.members[0].speciesId, 25);
  s.party.members[1].hp = 0;
  EXPECT_FALSE(deposit(s, 0));
  ASSERT_TRUE(deposit(s, 1));
  EXPECT_EQ(s.box.members[0].speciesId, 4);
  EXPECT_FALSE(swapPartyWithBox(s, 0, 0));
  s.savedBattle.kind = BattleKind::Wild;
  EXPECT_FALSE(withdraw(s, 0));
  s.savedBattle.kind = BattleKind::None;
  s.box.count = BOX_SIZE;
  s.box.members[BOX_SIZE - 1] = s.box.members[0];
  ASSERT_TRUE(withdraw(s, BOX_SIZE - 1));
  s.box.count = BOX_SIZE;
  EXPECT_FALSE(deposit(s, 1));
  s.party.count = PARTY_SIZE;
  EXPECT_FALSE(withdraw(s, 0));
}
TEST(PokemonGame, MedicineOutsideBattle) {
  auto state = std::make_unique<PokemonState>();
  auto& s = *state;
  ASSERT_TRUE(startNewGame(s, 4, low));
  auto& p = s.party.members[0];
  EXPECT_FALSE(heal(s, BagItem::Potion, 0));
  p.hp = 0;
  EXPECT_FALSE(heal(s, BagItem::Potion, 0));
  p.hp = recordMaxHp(p) - 1;
  s.savedBattle.kind = BattleKind::Road;
  EXPECT_FALSE(heal(s, BagItem::Potion, 0));
  s.savedBattle.kind = BattleKind::None;
  EXPECT_FALSE(heal(s, BagItem::PokeBall, 0));
  EXPECT_EQ(s.bag[BagItem::Potion], 2);
  ASSERT_TRUE(heal(s, BagItem::Potion, 0));
  EXPECT_EQ(p.hp, recordMaxHp(p));
  EXPECT_EQ(s.bag[BagItem::Potion], 1);
  p.status = Ailment::Burn;
  s.bag[BagItem::FullRestore] = 1;
  ASSERT_TRUE(heal(s, BagItem::FullRestore, 0));
  EXPECT_EQ(p.status, Ailment::None);
}
TEST(PokemonGame, StoneSwapFlyAndForfeit) {
  PokemonState s;
  startNewGame(s, 25, low);
  EXPECT_FALSE(evolvePokemon(s, 0, EvolutionItem::ThunderStone));
  s.bag.counts[3] = 1;
  ASSERT_TRUE(evolvePokemon(s, 0, EvolutionItem::ThunderStone));
  EXPECT_EQ(s.bag.counts[3], 0);
  EXPECT_EQ(s.party.members[0].speciesId, 26);
  createRecord(s.box.members[0], 4, 12, low);
  s.box.count = 1;
  applyCreditedMinutes(s, 120, low);
  s.savedBattle.kind = BattleKind::League;
  s.savedBattle.gymIndex = 13;
  s.gauntletRound = 4;
  EXPECT_FALSE(swapPartyWithBox(s, 0, 0));
  EXPECT_FALSE(flyToArea(s, 0));
  EXPECT_TRUE(forfeitSavedBattle(s));
  EXPECT_EQ(s.gauntletRound, 0);
  EXPECT_FALSE(forfeitSavedBattle(s));
  ASSERT_TRUE(swapPartyWithBox(s, 0, 0));
  EXPECT_EQ(s.party.members[0].speciesId, 4);
  EXPECT_EQ(s.box.members[0].speciesId, 26);
  EXPECT_TRUE(flyToArea(s, 0));
  EXPECT_TRUE(s.map.camping);
  EXPECT_TRUE(flyToArea(s, 3));
  EXPECT_FALSE(s.map.camping);
}
}  // namespace
