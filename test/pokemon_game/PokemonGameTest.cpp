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
  // Wild check runs every 10 min with 50% hit and guaranteed on 3rd check (30 min).
  applyCreditedMinutes(s, 28, high);
  EXPECT_EQ(s.wildCount, 0);
  applyCreditedMinutes(s, 1, high);
  EXPECT_EQ(s.wildCount, 1);
  // Fixed route trainer #0 on Route 1 enqueues deterministically at 30 min (no miss roll).
  EXPECT_EQ(s.trainerCount, 1);
  EXPECT_EQ(s.trainers[0].trainerId, 0);
  EXPECT_EQ(s.trainers[0].trainerClass, TrainerClass::Youngster);
  // 30-min supply roll with high rng yields no ball/medicine; 60-min mark adds Trainer #1 and checks stone.
  applyCreditedMinutes(s, 30, high);
  EXPECT_EQ(s.trainerCount, 2);
  EXPECT_EQ(s.trainers[1].trainerId, 1);
  EXPECT_EQ(s.trainers[1].trainerClass, TrainerClass::Lass);
  // At 120 min (60 more min with low rng): Thunder Stone pity/preference + 2 supply checks (90m & 120m).
  applyCreditedMinutes(s, 60, low);
  EXPECT_EQ(s.bag.counts[3], 1);
  EXPECT_EQ(s.bag[BagItem::PokeBall], 12);
  EXPECT_EQ(s.bag[BagItem::Potion], 4);
  EXPECT_EQ(s.trainerCount, 2);
  EXPECT_EQ(s.map.steps, 1);
}
struct SupplyTally {
  int poke, great, ultra, potion, super, hyper, revive, restore, fullHeal;
};
// Every percentile once, so the tallies are the exact tier weights.
SupplyTally trailTally(uint8_t wins) {
  SupplyTally total{};
  for (uint32_t roll = 0; roll < 100; ++roll) {
    auto state = std::make_unique<PokemonState>();
    auto& s = *state;
    EXPECT_TRUE(startNewGame(s, 25, low));
    s.battleProgress = wins;
    s.bag = {};
    s.readingMinutes = 29;
    RandomSource rng{&roll, [](void* context, uint32_t n) -> uint32_t {
                       return n == 100 ? *static_cast<uint32_t*>(context) : n == 10 ? 9 : 0;
                     }};
    EXPECT_TRUE(applyCreditedMinutes(s, 1, rng));
    const auto& b = s.bag;
    EXPECT_EQ(b[BagItem::PokeBall] + b[BagItem::GreatBall] + b[BagItem::UltraBall], 1);
    EXPECT_EQ(b[BagItem::Potion] + b[BagItem::SuperPotion] + b[BagItem::HyperPotion] + b[BagItem::Revive] +
                  b[BagItem::FullRestore] + b[BagItem::FullHeal],
              1);
    total.poke += b[BagItem::PokeBall];
    total.great += b[BagItem::GreatBall];
    total.ultra += b[BagItem::UltraBall];
    total.potion += b[BagItem::Potion];
    total.super += b[BagItem::SuperPotion];
    total.hyper += b[BagItem::HyperPotion];
    total.revive += b[BagItem::Revive];
    total.restore += b[BagItem::FullRestore];
    total.fullHeal += b[BagItem::FullHeal];
  }
  return total;
}
TEST(PokemonGame, TrailSuppliesFollowBadges) {
  for (int wins = 0; wins <= GYM_COUNT; ++wins) {
    const SupplyTally want = wins < 3   ? SupplyTally{100, 0, 0, 75, 0, 0, 10, 0, 15}
                             : wins < 6 ? SupplyTally{50, 50, 0, 25, 45, 0, 15, 0, 15}
                             : wins < 8 ? SupplyTally{20, 45, 35, 0, 25, 35, 15, 10, 15}
                                        : SupplyTally{0, 40, 60, 0, 10, 30, 15, 35, 10};
    const auto got = trailTally(wins);
    EXPECT_EQ(got.poke, want.poke) << wins;
    EXPECT_EQ(got.great, want.great) << wins;
    EXPECT_EQ(got.ultra, want.ultra) << wins;
    EXPECT_EQ(got.potion, want.potion) << wins;
    EXPECT_EQ(got.super, want.super) << wins;
    EXPECT_EQ(got.hyper, want.hyper) << wins;
    EXPECT_EQ(got.revive, want.revive) << wins;
    EXPECT_EQ(got.restore, want.restore) << wins;
    EXPECT_EQ(got.fullHeal, want.fullHeal) << wins;
  }
}
TEST(PokemonGame, TrailSuppliesKeepHalfHourCadenceHourlyStonePityAndCap) {
  PokemonState s;
  ASSERT_TRUE(startNewGame(s, 25, low));
  s.battleProgress = 8;
  s.bag = {};
  s.bag[BagItem::UltraBall] = s.bag[BagItem::FullRestore] = 98;
  applyCreditedMinutes(s, 29, low);
  EXPECT_EQ(s.bag[BagItem::UltraBall], 98);
  applyCreditedMinutes(s, 1, low);
  EXPECT_EQ(s.bag[BagItem::UltraBall], 99);
  EXPECT_EQ(s.bag[BagItem::FullRestore], 99);
  applyCreditedMinutes(s, 30, low);
  EXPECT_EQ(s.bag[BagItem::UltraBall], 99);
  EXPECT_EQ(s.bag[BagItem::FullRestore], 99);
  // Nine dry hours (18 half-hour checks) guarantee the tenth hourly stone without touching balls or medicine.
  s.bag = {};
  s.stoneMisses = 0;
  applyCreditedMinutes(s, 9 * 60, high);
  EXPECT_EQ(s.stoneMisses, 9);
  EXPECT_EQ(s.bag.counts, PokemonBag{}.counts);
  applyCreditedMinutes(s, 60, high);
  EXPECT_EQ(s.stoneMisses, 0);
  EXPECT_EQ(s.bag.counts[6], 1);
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
  applyCreditedMinutes(s, 10, low);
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
  applyCreditedMinutes(s, 10, low);
  EXPECT_EQ(s.wild[0].speciesId, 150);
  EXPECT_EQ(s.wild[0].level, 70);
  for (int i = 1; i <= 150; ++i) markSpecies(s.caught, i);
  applyCreditedMinutes(s, 10, low);
  EXPECT_EQ(s.wild[1].speciesId, 151);
  EXPECT_EQ(s.wild[1].level, 70);
}
TEST(PokemonGame, FixedTrainersSkipRevisitAndPostGameRematches) {
  EXPECT_EQ(kantoTrainerCount(), 42);
  PokemonState s;
  startNewGame(s, 1, low);
  ASSERT_TRUE(applyCreditedMinutes(s, 1, low));  // Route 1
  toggleCamp(s);
  ASSERT_TRUE(applyCreditedMinutes(s, 29, high));
  ASSERT_EQ(s.trainerCount, 1);
  EXPECT_EQ(s.trainers[0].trainerId, 0);
  // Skip without setting defeated bit -> re-encounters Trainer #0 on next check.
  ASSERT_TRUE(dismissRoadTrainer(s, 0));
  EXPECT_EQ(defeatedTrainerCount(s.defeatedTrainers), 0);
  ASSERT_TRUE(applyCreditedMinutes(s, 30, high));
  ASSERT_EQ(s.trainerCount, 1);
  EXPECT_EQ(s.trainers[0].trainerId, 0);
  // Defeating both Route 1 trainers prevents further pre-Champion spawns there.
  s.defeatedTrainers = (uint64_t{1} << 0) | (uint64_t{1} << 1);
  ASSERT_TRUE(dismissRoadTrainer(s, 0));
  EXPECT_EQ(defeatedTrainerCount(s.defeatedTrainers), 2);
  ASSERT_TRUE(applyCreditedMinutes(s, 60, high));
  EXPECT_EQ(s.trainerCount, 0);
  // Post-Champion on a cleared route falls back to repeatable Lv55-75 Ace/Cooltrainer rematches.
  for (auto rng : {low, high}) {
    PokemonState post;
    startNewGame(post, 1, low);
    post.battleProgress = CHAMPION_GYM_INDEX;
    post.defeatedTrainers = (uint64_t{1} << 0) | (uint64_t{1} << 1);
    post.trainerMisses = 3;
    applyCreditedMinutes(post, 30, rng);
    ASSERT_EQ(post.trainerCount, 1);
    const auto t = post.trainers[0];
    EXPECT_EQ(t.trainerId, REMATCH_TRAINER_ID);
    EXPECT_EQ(t.level, rng.below == low.below ? 55 : 75);
    EXPECT_EQ(t.trainerClass, rng.below == low.below ? TrainerClass::Ace : TrainerClass::Cooltrainer);
    auto& team = post.savedBattle.team;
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
TEST(PokemonGame, ReleaseFromBoxKeepsPokedexAndOrder) {
  auto state = std::make_unique<PokemonState>();
  auto& s = *state;
  ASSERT_TRUE(startNewGame(s, 4, low));
  EXPECT_FALSE(releaseFromBox(s, 0));
  const uint16_t ids[] = {19, 25, 133};
  for (uint16_t id : ids) {
    ASSERT_TRUE(createRecord(s.box.members[s.box.count++], id, 9, low));
    markSpecies(s.seen, id);
    markSpecies(s.caught, id);
  }
  const auto seen = s.seen, caught = s.caught;
  s.savedBattle.kind = BattleKind::Wild;
  EXPECT_FALSE(releaseFromBox(s, 1));
  EXPECT_EQ(s.box.count, 3);
  s.savedBattle.kind = BattleKind::None;
  EXPECT_FALSE(releaseFromBox(s, 3));
  EXPECT_FALSE(releaseFromBox(s, UINT8_MAX));
  ASSERT_TRUE(releaseFromBox(s, 1));
  ASSERT_EQ(s.box.count, 2);
  EXPECT_EQ(s.box.members[0].speciesId, 19);
  EXPECT_EQ(s.box.members[1].speciesId, 133);
  EXPECT_EQ(s.box.members[2].speciesId, 0);
  EXPECT_EQ(s.party.count, 1);
  EXPECT_EQ(s.seen, seen);
  EXPECT_EQ(s.caught, caught);
  ASSERT_TRUE(releaseFromBox(s, 1));
  ASSERT_TRUE(releaseFromBox(s, 0));
  EXPECT_FALSE(releaseFromBox(s, 0));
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
  // Revive works only on fainted Pokemon and restores half max HP (min 1) while clearing status.
  s.bag[BagItem::Revive] = 1;
  EXPECT_FALSE(heal(s, BagItem::Revive, 0));
  p.hp = 0;
  p.status = Ailment::Poison;
  ASSERT_TRUE(heal(s, BagItem::Revive, 0));
  EXPECT_EQ(p.hp, std::max<uint16_t>(1, recordMaxHp(p) / 2));
  EXPECT_EQ(p.status, Ailment::None);
  EXPECT_EQ(s.bag[BagItem::Revive], 0);
  // Full Heal cures any status on conscious Pokemon only.
  s.bag[BagItem::FullHeal] = 1;
  EXPECT_FALSE(heal(s, BagItem::FullHeal, 0));
  p.status = Ailment::Paralysis;
  p.hp = 0;
  EXPECT_FALSE(heal(s, BagItem::FullHeal, 0));
  p.hp = recordMaxHp(p);
  ASSERT_TRUE(heal(s, BagItem::FullHeal, 0));
  EXPECT_EQ(p.status, Ailment::None);
  EXPECT_EQ(s.bag[BagItem::FullHeal], 0);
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
TEST(PokemonGame, EvolutionSafetyGrantsDamagingMoveWithoutOverwriting) {
  // Harden-only Metapod evolving into Butterfree past level 10 should get Confusion in an empty slot.
  PokemonState s;
  ASSERT_TRUE(startNewGame(s, 1, low));
  auto& metapod = s.party.members[0];
  metapod = {};
  metapod.speciesId = 11;
  metapod.level = 12;
  metapod.totalXp = xpRequired(12);
  metapod.gender = Gender::Male;
  metapod.hp = recordMaxHp(metapod);
  metapod.moves[0] = {106, moveData(106)->pp};  // Harden only
  ASSERT_TRUE(evolvePokemon(s, 0));
  EXPECT_EQ(s.party.members[0].speciesId, 12);
  bool hasDamage = false;
  for (const auto& m : s.party.members[0].moves) {
    if (const auto* data = moveData(m.moveId); data && data->power > 0) hasDamage = true;
  }
  EXPECT_TRUE(hasDamage);
  EXPECT_EQ(s.party.members[0].moves[0].moveId, 106);

  // Teleport-only Abra with 4 non-damaging moves evolving into Kadabra should queue a damaging pendingMove.
  auto& abra = s.party.members[0];
  abra = {};
  abra.speciesId = 63;
  abra.level = 20;
  abra.totalXp = xpRequired(20);
  abra.gender = Gender::Male;
  abra.hp = recordMaxHp(abra);
  abra.moves[0] = {100, moveData(100)->pp};  // Teleport
  abra.moves[1] = {106, moveData(106)->pp};  // Harden
  abra.moves[2] = {45, moveData(45)->pp};    // Growl
  abra.moves[3] = {39, moveData(39)->pp};    // Tail Whip
  ASSERT_TRUE(evolvePokemon(s, 0));
  EXPECT_EQ(s.party.members[0].speciesId, 64);
  EXPECT_EQ(s.party.members[0].moves[0].moveId, 100);
  const uint8_t pending = waitingMove(s.party.members[0]);
  ASSERT_NE(pending, 0);
  EXPECT_GT(moveData(pending)->power, 0);
}
TEST(PokemonGame, HugeBankedMinutesAreBounded) {
  PokemonState s;
  EXPECT_TRUE(applyCreditedMinutes(s, UINT32_MAX, {}));
  EXPECT_EQ(s.bankedMinutes, MAX_BANKED_MINUTES);
  s.bankedMinutes = UINT32_MAX;
  ASSERT_TRUE(startNewGame(s, 4, low));
  EXPECT_EQ(s.bankedMinutes, 0U);
  EXPECT_EQ(s.readingMinutes, MAX_BANKED_MINUTES);
}
TEST(PokemonGame, QueueEvictionProtectsLegendariesAndDuplicatesEvictFirst) {
  // 1. Caught legendary is NOT evicted by an incoming non-legendary.
  {
    PokemonState s;
    ASSERT_TRUE(startNewGame(s, 1, low));
    toggleCamp(s);
    s.wildCount = WILD_CAPACITY;
    s.wild[0] = {144, 50, Gender::Genderless};  // Articuno (Legendary)
    s.wild[1] = {30, 5, Gender::Female};
    s.wild[2] = {31, 5, Gender::Female};
    s.wild[3] = {32, 5, Gender::Male};
    markSpecies(s.caught, 144);
    applyCreditedMinutes(s, 15, low);  // Rolls uncaught 16 (Pidgey)
    EXPECT_EQ(s.wildCount, WILD_CAPACITY);
    EXPECT_EQ(s.wild[0].speciesId, 144);
    EXPECT_EQ(s.wild[1].speciesId, 30);
    EXPECT_EQ(s.wild[2].speciesId, 31);
    EXPECT_EQ(s.wild[3].speciesId, 32);
  }
  // 2. Duplicate non-legendary is evicted when no caught non-legendary exists, even with caught legendary present.
  {
    PokemonState s;
    ASSERT_TRUE(startNewGame(s, 1, low));
    toggleCamp(s);
    s.wildCount = WILD_CAPACITY;
    s.wild[0] = {144, 50, Gender::Genderless};
    s.wild[1] = {30, 5, Gender::Female};
    s.wild[2] = {32, 5, Gender::Male};
    s.wild[3] = {30, 6, Gender::Female};
    markSpecies(s.caught, 144);
    applyCreditedMinutes(s, 15, low);
    EXPECT_EQ(s.wildCount, WILD_CAPACITY);
    EXPECT_EQ(s.wild[0].speciesId, 144);
    EXPECT_EQ(s.wild[1].speciesId, 32);
    EXPECT_EQ(s.wild[2].speciesId, 30);
    EXPECT_EQ(s.wild[3].speciesId, 16);
  }
  // 3. Caught non-legendary takes priority over duplicate non-legendary.
  {
    PokemonState s;
    ASSERT_TRUE(startNewGame(s, 1, low));
    toggleCamp(s);
    s.wildCount = WILD_CAPACITY;
    s.wild[0] = {30, 5, Gender::Female};
    s.wild[1] = {30, 6, Gender::Female};
    s.wild[2] = {32, 5, Gender::Male};
    s.wild[3] = {33, 5, Gender::Male};
    markSpecies(s.caught, 32);
    applyCreditedMinutes(s, 15, low);
    EXPECT_EQ(s.wildCount, WILD_CAPACITY);
    EXPECT_EQ(s.wild[0].speciesId, 30);
    EXPECT_EQ(s.wild[1].speciesId, 30);
    EXPECT_EQ(s.wild[2].speciesId, 33);
    EXPECT_EQ(s.wild[3].speciesId, 16);
  }
  // 4. Incoming legendary (Mewtwo) can evict an uncaught non-legendary when none are caught or duplicate.
  {
    PokemonState s;
    ASSERT_TRUE(startNewGame(s, 1, low));
    s.battleProgress = CHAMPION_GYM_INDEX;
    ASSERT_TRUE(flyToArea(s, MAP_CERULEAN_CAVE));
    toggleCamp(s);
    s.wildCount = WILD_CAPACITY;
    s.wild[0] = {144, 50, Gender::Genderless};
    s.wild[1] = {30, 50, Gender::Female};
    s.wild[2] = {31, 50, Gender::Female};
    s.wild[3] = {32, 50, Gender::Male};
    applyCreditedMinutes(s, 15, low);  // Rolls Mewtwo (150) at Cerulean Cave
    EXPECT_EQ(s.wildCount, WILD_CAPACITY);
    EXPECT_EQ(s.wild[0].speciesId, 144);
    EXPECT_EQ(s.wild[1].speciesId, 31);
    EXPECT_EQ(s.wild[2].speciesId, 32);
    EXPECT_EQ(s.wild[3].speciesId, 150);
  }
  // 5. All uncaught legendaries refuse eviction even for an incoming legendary.
  {
    PokemonState s;
    ASSERT_TRUE(startNewGame(s, 1, low));
    s.battleProgress = CHAMPION_GYM_INDEX;
    ASSERT_TRUE(flyToArea(s, MAP_CERULEAN_CAVE));
    toggleCamp(s);
    s.wildCount = WILD_CAPACITY;
    s.wild[0] = {144, 50, Gender::Genderless};
    s.wild[1] = {145, 50, Gender::Genderless};
    s.wild[2] = {146, 50, Gender::Genderless};
    s.wild[3] = {150, 70, Gender::Genderless};
    for (int id = 1; id <= 150; ++id) {
      if (id != 144 && id != 145 && id != 146 && id != 150) markSpecies(s.caught, id);
    }
    applyCreditedMinutes(s, 15, low);
    EXPECT_EQ(s.wild[0].speciesId, 144);
    EXPECT_EQ(s.wild[1].speciesId, 145);
    EXPECT_EQ(s.wild[2].speciesId, 146);
    EXPECT_EQ(s.wild[3].speciesId, 150);
  }
}
TEST(PokemonGame, PartyNeedsRestAndRestInTown) {
  PokemonState s;
  EXPECT_FALSE(restInTown(s));  // No starter yet
  ASSERT_TRUE(startNewGame(s, 4, low));
  auto& p = s.party.members[0];
  EXPECT_FALSE(partyNeedsRest(s.party));
  p.hp -= 1;
  EXPECT_TRUE(partyNeedsRest(s.party));
  ASSERT_TRUE(restInTown(s));
  EXPECT_FALSE(partyNeedsRest(s.party));
  p.status = Ailment::Poison;
  EXPECT_TRUE(partyNeedsRest(s.party));
  ASSERT_TRUE(restInTown(s));
  EXPECT_EQ(p.status, Ailment::None);
  p.moves[0].currentPp -= 1;
  EXPECT_TRUE(partyNeedsRest(s.party));
  ASSERT_TRUE(restInTown(s));
  EXPECT_FALSE(partyNeedsRest(s.party));
  // Refused during paused battle, gauntlet, or outside a town.
  p.hp = 1;
  s.savedBattle.kind = BattleKind::Wild;
  EXPECT_FALSE(restInTown(s));
  s.savedBattle.kind = BattleKind::None;
  s.map.area = s.map.highestUnlockedArea = 25;
  s.gauntletRound = 1;
  EXPECT_FALSE(restInTown(s));
  s.gauntletRound = 0;
  s.map.area = s.map.highestUnlockedArea = 1;  // Route 1
  EXPECT_FALSE(restInTown(s));
  EXPECT_EQ(p.hp, 1);
}
}  // namespace
