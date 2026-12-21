#include <gtest/gtest.h>

#include <algorithm>

#include "PokemonBattleSession.h"
#include "PokemonGame.h"
#include "PokemonSaveCodec.h"
#include "PokemonTrainers.h"
namespace {
using namespace pokemon;
constexpr RandomSource low{nullptr, [](void*, uint32_t) { return 0U; }};
constexpr RandomSource high{nullptr, [](void*, uint32_t n) { return n - 1; }};
class PokemonBattleSessionTest : public ::testing::Test {
 protected:
  PokemonState s;
  PokemonBattleSession session{s};
  PokemonRecord& lead = s.party.members[0];
  SavedBattle& b = s.savedBattle;
  void SetUp() override {
    ASSERT_TRUE(startNewGame(s, 4, low));
    ASSERT_TRUE(createRecord(lead, 150, 40, low));
    lead.moves[0] = {94, 10};
  }
  bool wild(uint16_t species = 19, uint8_t level = 40) {
    s.wild[0] = {species, level, Gender::Female};
    s.wildCount = 1;
    return session.startWild(0, low);
  }
  void harmless() {
    b.opponent.moves = {};
    b.opponent.moves[0] = {150, 40};
  }
  void winTeam() {
    // Isolate roster transitions. Dragon Rage bypasses stat and type variation.
    const auto count = b.foeCount;
    for (uint8_t i = 0; i < count; ++i) {
      ASSERT_EQ(b.foeSlot, i);
      EXPECT_TRUE(isSpeciesMarked(s.seen, b.opponent.speciesId));
      harmless();
      b.opponent.currentHp = 1;
      lead.moves[0] = b.player.moves[0] = {82, 10};
      auto result = session.useMove(0, low);
      ASSERT_TRUE(result.accepted);
      ASSERT_EQ(result.phase, i + 1 == count ? BattlePhase::Won : BattlePhase::AwaitingAction);
    }
    EXPECT_EQ(b.kind, BattleKind::None);
  }
};

TEST_F(PokemonBattleSessionTest, CatchAndKnockoutGiveSameScaledXp) {
  auto xp = lead.totalXp;
  ASSERT_TRUE(wild());
  EXPECT_EQ(s.wildCount, 0);
  EXPECT_TRUE(isSpeciesMarked(s.seen, 19));
  auto caught = session.throwBall(BagItem::PokeBall, low);
  ASSERT_EQ(caught.phase, BattlePhase::Caught);
  EXPECT_EQ(s.bag[BagItem::PokeBall], 9);
  EXPECT_EQ(lead.totalXp - xp, 34);
  ASSERT_EQ(s.party.count, 2);
  EXPECT_EQ(s.party.members[1].speciesId, 19);
  EXPECT_EQ(s.party.members[1].gender, Gender::Female);
  EXPECT_EQ(s.party.members[1].totalXp, xpRequired(40));
  EXPECT_TRUE(isSpeciesMarked(s.caught, 19));
  ASSERT_TRUE(wild());
  b.opponent.currentHp = 1;
  EXPECT_EQ(session.useMove(0, low).phase, BattlePhase::Won);
  EXPECT_EQ(lead.totalXp - xp, 68);
  EXPECT_FALSE(session.resume());
}
TEST_F(PokemonBattleSessionTest, CatchOverflowToPcAndFullBoxRejectsWithoutSpending) {
  s.party.members.fill(lead);
  s.party.count = 6;
  ASSERT_TRUE(wild(25, 5));
  b.opponent.currentHp = 1;
  b.opponent.status = Ailment::Paralysis;
  b.opponent.moves[0].currentPp = 1;
  s.bag[BagItem::UltraBall] = 2;
  EXPECT_EQ(session.throwBall(BagItem::UltraBall, low).phase, BattlePhase::Caught);
  ASSERT_EQ(s.box.count, 1);
  EXPECT_EQ(s.box.members[0].speciesId, 25);
  // Caught Pokemon overflowing to PC Box are auto-healed (HP, status, PP).
  EXPECT_EQ(s.box.members[0].hp, recordMaxHp(s.box.members[0]));
  EXPECT_EQ(s.box.members[0].status, Ailment::None);
  EXPECT_EQ(s.box.members[0].moves[0].currentPp, moveData(s.box.members[0].moves[0].moveId)->pp);
  ASSERT_TRUE(wild());
  s.box.count = BOX_SIZE;
  EXPECT_FALSE(session.throwBall(BagItem::UltraBall, low).accepted);
  EXPECT_EQ(s.bag[BagItem::UltraBall], 1);
}
TEST_F(PokemonBattleSessionTest, ParticipantsSharePerFoeAndBenchGetsNothing) {
  s.party.members.fill(lead);
  s.party.count = 3;
  const auto xp = lead.totalXp;
  ASSERT_TRUE(wild());
  harmless();
  EXPECT_FALSE(session.switchPokemon(0, low).accepted);
  ASSERT_TRUE(session.switchPokemon(1, low).accepted);
  EXPECT_EQ(b.participants, 3);
  ASSERT_EQ(session.throwBall(BagItem::PokeBall, low).phase, BattlePhase::Caught);
  EXPECT_EQ(lead.totalXp, xp + 17);
  EXPECT_EQ(s.party.members[1].totalXp, xp + 17);
  EXPECT_EQ(s.party.members[2].totalXp, xp);
}
TEST_F(PokemonBattleSessionTest, RoadTrainerBonusAndNoTrainerEscape) {
  s.trainers[0] = {17, TrainerClass::Youngster, 42};
  s.trainerCount = 1;
  ASSERT_TRUE(session.startRoadTrainer(0));
  ASSERT_EQ(b.opponent.level, 40);
  EXPECT_FALSE(session.run(low).accepted);
  EXPECT_FALSE(session.throwBall(BagItem::PokeBall, low).accepted);
  const auto xp = lead.totalXp;
  b.opponent.currentHp = 1;
  ASSERT_TRUE(session.useMove(0, low).accepted);
  EXPECT_EQ(lead.totalXp - xp, 51);
  EXPECT_EQ(b.foeSlot, 1);
  EXPECT_EQ(s.trainerCount, 0);
  EXPECT_EQ(victoryShare(40, 40, true, 3), 17);
  EXPECT_EQ(victoryShare(40, 40, false, 1), 34);
  EXPECT_GT(victoryShare(40, 20, false, 1), 34);
  EXPECT_LT(victoryShare(40, 80, false, 1), 34);
}
TEST_F(PokemonBattleSessionTest, AllGymsAndGauntletWithFirstWinAndRematchLevels) {
  ASSERT_FALSE(session.startLeague(1));
  s.defeatedTrainers |= (uint64_t{1} << SILPH_CO_TRAINER_ID);
  for (int pass = 0; pass < 2; ++pass) {
    for (uint8_t gym = 1; gym <= 13; ++gym) {
      uint8_t area = 0;
      while (kantoArea(area)->gymIndex != std::min<uint8_t>(gym, 9)) ++area;
      s.map = {area, area};
      EXPECT_FALSE(session.startLeague(gym + 1));
      ASSERT_TRUE(session.startLeague(gym));
      const auto last = b.foeCount - 1;
      EXPECT_EQ(b.opponent.level, gymTeamLevel(gym, 0, pass ? 13 : 0));
      EXPECT_EQ(b.team[last].level, gymTeamLevel(gym, last, pass ? 13 : 0));
      if (gym == 1 && pass) {
        EXPECT_EQ(b.opponent.level, 58);
        EXPECT_EQ(b.team[last].level, 62);
      }
      if (gym == 13) {
        EXPECT_EQ(b.team[last].speciesId, 9);
        EXPECT_EQ(b.opponent.level, pass ? 75 : 61);
        EXPECT_EQ(b.team[last].level, pass ? 80 : 65);
      }
      winTeam();
      ASSERT_EQ(s.battleProgress, pass ? 13 : gym);
      EXPECT_EQ(s.gauntletRound, gym >= 9 && gym < 13 ? gym - 8 : 0);
    }
  }
}
TEST_F(PokemonBattleSessionTest, LeagueVictorySuppliesAndCap) {
  const auto supplies = [](uint8_t gym) {
    PokemonBag bag{};
    if (gym <= 3) {
      bag[BagItem::PokeBall] = 3;
      bag[gym == 3 ? BagItem::SuperPotion : BagItem::Potion] = 2;
    } else if (gym <= 6) {
      bag[BagItem::GreatBall] = 3;
      bag[BagItem::SuperPotion] = 2;
    } else if (gym <= 8) {
      bag[BagItem::UltraBall] = 3;
      bag[BagItem::HyperPotion] = 2;
      bag[BagItem::FullRestore] = 1;
    } else
      bag[BagItem::UltraBall] = bag[BagItem::FullRestore] = 2;
    return bag.counts;
  };
  // Rematches pay the same supplies as the first win.
  s.defeatedTrainers |= (uint64_t{1} << SILPH_CO_TRAINER_ID);
  for (int pass = 0; pass < 2; ++pass) {
    for (uint8_t gym = 1; gym <= GYM_COUNT; ++gym) {
      uint8_t area = 0;
      while (kantoArea(area)->gymIndex != std::min<uint8_t>(gym, 9)) ++area;
      s.map = {area, area};
      s.bag = {};
      ASSERT_TRUE(session.startLeague(gym));
      winTeam();
      EXPECT_EQ(s.bag.counts, supplies(gym)) << int(gym) << " pass=" << pass;
    }
  }
  s.map = {25, 25};
  s.bag[BagItem::UltraBall] = 98;
  s.bag[BagItem::FullRestore] = 99;
  ASSERT_TRUE(session.startLeague(9));
  winTeam();
  EXPECT_EQ(s.bag[BagItem::UltraBall], 99);
  EXPECT_EQ(s.bag[BagItem::FullRestore], 99);
  const auto& rewards = session.lastRewards();
  EXPECT_EQ(rewards[0].itemId, static_cast<uint8_t>(BagItem::UltraBall));
  EXPECT_EQ(rewards[0].count, 1);
  EXPECT_EQ(rewards[1].itemId, 0);
  EXPECT_EQ(rewards[1].count, 0);
  EXPECT_EQ(rewards[2].itemId, 0);
  EXPECT_EQ(rewards[2].count, 0);
  // A subsequent wild victory clears stale League rewards.
  s.gauntletRound = 0;
  ASSERT_TRUE(wild());
  winTeam();
  EXPECT_EQ(session.lastRewards()[0].count, 0);
}
TEST_F(PokemonBattleSessionTest, FixedTrainerAndRematchPaySingleSupplyAndTrackDefeat) {
  s.bag = {};
  ASSERT_TRUE(wild());
  winTeam();
  EXPECT_EQ(s.bag.counts, PokemonBag{}.counts);
  // Fixed route trainer #0 sets defeated bit and drops +1 supply reward.
  s.trainers[0] = {0, TrainerClass::Youngster, 3, 0};
  s.trainerCount = 1;
  ASSERT_TRUE(session.startRoadTrainer(0));
  winTeam();
  EXPECT_EQ(s.defeatedTrainers, uint64_t{1});
  EXPECT_EQ(session.lastRewards()[0].itemId, static_cast<uint8_t>(BagItem::PokeBall));
  EXPECT_EQ(session.lastRewards()[0].count, 1);
  EXPECT_EQ(s.bag[BagItem::PokeBall], 1);
  // Post-game rematch drops +1 supply reward without setting new fixed trainer bits.
  s.bag = {};
  s.trainers[0] = {17, TrainerClass::Youngster, 42, REMATCH_TRAINER_ID};
  s.trainerCount = 1;
  ASSERT_TRUE(session.startRoadTrainer(0));
  winTeam();
  EXPECT_EQ(s.defeatedTrainers, uint64_t{1});
  EXPECT_EQ(session.lastRewards()[0].count, 1);
  // Losing pays nothing.
  s.bag = {};
  s.map = {5, 5};
  ASSERT_TRUE(session.startLeague(1));
  b.player.currentHp = lead.hp = 1;
  b.opponent.moves = {};
  b.opponent.moves[0] = {98, 1};
  ASSERT_EQ(session.useMove(0, low).phase, BattlePhase::Lost);
  EXPECT_EQ(s.bag.counts, PokemonBag{}.counts);
}
TEST_F(PokemonBattleSessionTest, ReleasingFromFullBoxAllowsCatchingAgain) {
  s.party.members.fill(lead);
  s.party.count = PARTY_SIZE;
  s.box.members.fill(lead);
  s.box.count = BOX_SIZE;
  markSpecies(s.caught, 150);
  ASSERT_TRUE(wild(25, 5));
  EXPECT_FALSE(session.throwBall(BagItem::PokeBall, low).accepted);
  ASSERT_TRUE(session.pause());
  EXPECT_FALSE(releaseFromBox(s, 0));
  EXPECT_EQ(s.box.count, BOX_SIZE);
  ASSERT_TRUE(session.resume());
  ASSERT_EQ(session.run(low).phase, BattlePhase::Fled);
  EXPECT_FALSE(releaseFromBox(s, BOX_SIZE));
  ASSERT_TRUE(releaseFromBox(s, BOX_SIZE - 1));
  EXPECT_TRUE(isSpeciesMarked(s.caught, 150));
  ASSERT_TRUE(wild(25, 5));
  ASSERT_EQ(session.throwBall(BagItem::PokeBall, low).phase, BattlePhase::Caught);
  EXPECT_EQ(s.box.count, BOX_SIZE);
  EXPECT_EQ(s.box.members[BOX_SIZE - 1].speciesId, 25);
}
TEST_F(PokemonBattleSessionTest, GymWinReleasesHalfRouteBankAndQueuesMilestones) {
  applyCreditedMinutes(s, 210, low);
  ASSERT_EQ(s.map.area, 5);
  ASSERT_EQ(s.map.bankedSteps, 30);
  s.trainerCount = 0;
  ASSERT_TRUE(session.startLeague(1));
  winTeam();
  EXPECT_EQ(s.map.area, 6);
  EXPECT_EQ(s.map.steps, 30);
  EXPECT_EQ(s.map.bankedSteps, 0);
  // Route 3 (60 min, 3 trainers) has milestones at 15, 30, 45 min -> 2 trainers queued!
  EXPECT_EQ(s.trainerCount, 2);
}
TEST_F(PokemonBattleSessionTest, LossAfterFirstFoeKeepsXpAndBadgesAndResetsGauntlet) {
  s.map = {25, 25};
  s.battleProgress = 10;
  s.gauntletRound = 2;
  ASSERT_TRUE(session.startLeague(11));
  const auto xp = lead.totalXp;
  harmless();
  b.opponent.currentHp = 1;
  ASSERT_TRUE(session.useMove(0, low).accepted);
  ASSERT_GT(lead.totalXp, xp);
  const auto earned = lead.totalXp;
  b.player.currentHp = lead.hp = 1;
  b.opponent.moves = {};
  b.opponent.moves[0] = {98, 1};
  ASSERT_EQ(session.useMove(0, low).phase, BattlePhase::Lost);
  EXPECT_EQ(s.gauntletRound, 0);
  EXPECT_EQ(s.battleProgress, 10);
  EXPECT_EQ(lead.hp, recordMaxHp(lead));
  EXPECT_EQ(lead.moves[0].currentPp, moveData(94)->pp);
  EXPECT_EQ(lead.totalXp, earned);
  EXPECT_FALSE(session.startLeague(11));
  EXPECT_TRUE(session.startLeague(9));
}
TEST_F(PokemonBattleSessionTest, RoadBlackoutReturnsToLastTown) {
  s.map = {4, 4};
  lead.hp = 1;
  ASSERT_TRUE(wild());
  b.opponent.moves = {};
  b.opponent.moves[0] = {98, 1};
  EXPECT_EQ(session.useMove(0, low).phase, BattlePhase::Lost);
  EXPECT_EQ(s.map.area, 2);
  EXPECT_EQ(s.map.highestUnlockedArea, 4);
  EXPECT_EQ(lead.hp, recordMaxHp(lead));
}
TEST_F(PokemonBattleSessionTest, ResumeLastPpChargeAndFoeEffectsWithoutReroll) {
  lead.moves[0] = {19, 1};
  ASSERT_TRUE(wild(143, 70));
  harmless();
  b.opponent.defenseStage = 2;
  ASSERT_EQ(session.useMove(0, low).turn.player.event, BattleLogEvent::ChargingMove);
  ASSERT_TRUE(session.pause());
  EXPECT_FALSE(session.useMove(0, low).accepted);
  PokemonState restored = s;
  PokemonBattleSession next(restored);
  ASSERT_TRUE(next.resume());
  ASSERT_FALSE(next.resume());
  auto& saved = restored.savedBattle;
  EXPECT_TRUE(saved.player.invulnerable);
  EXPECT_EQ(saved.player.moves[0].currentPp, 0);
  EXPECT_EQ(saved.opponent.moves[0].currentPp, 39);
  EXPECT_EQ(saved.opponent.defenseStage, 2);
  EXPECT_EQ(saved.participants, 1);
  EXPECT_EQ(restored.wildCount, 0);
  auto step = next.useMove(3, low);
  ASSERT_TRUE(step.accepted);
  EXPECT_FALSE(saved.player.invulnerable);
  EXPECT_LT(saved.opponent.currentHp, saved.opponent.maxHp);
}
TEST_F(PokemonBattleSessionTest, ForcedSwitchSurvivesPauseAndDoesNotCostTurn) {
  s.party.members[1] = lead;
  s.party.count = 2;
  lead.hp = 1;
  ASSERT_TRUE(wild());
  b.opponent.moves = {};
  b.opponent.moves[0] = {98, 3};
  ASSERT_EQ(session.useMove(0, low).phase, BattlePhase::MustSwitch);
  ASSERT_TRUE(session.pause());
  ASSERT_TRUE(session.resume());
  EXPECT_FALSE(session.useMove(0, low).accepted);
  EXPECT_EQ(session.switchPokemon(1, low).phase, BattlePhase::AwaitingAction);
  EXPECT_EQ(b.opponent.moves[0].currentPp, 2);
}
TEST_F(PokemonBattleSessionTest, HealingMedicineAndInvalidUses) {
  createRecord(lead, 113, 80, low);
  ASSERT_TRUE(wild());
  harmless();
  EXPECT_FALSE(session.useItem(BagItem::Potion, 0, low).accepted);
  EXPECT_EQ(s.bag[BagItem::Potion], 2);
  for (auto item : {BagItem::Potion, BagItem::SuperPotion, BagItem::HyperPotion, BagItem::FullRestore}) {
    s.bag[item] = 1;
    b.player.currentHp = lead.hp = 1;
    b.player.status = lead.status = Ailment::Paralysis;
    ASSERT_TRUE(session.useItem(item, 0, low).accepted);
    EXPECT_EQ(s.bag[item], 0);
    EXPECT_EQ(lead.hp,
              item == BagItem::FullRestore ? recordMaxHp(lead) : 1 + itemData(static_cast<uint8_t>(item))->effectValue);
    EXPECT_EQ(lead.status, item == BagItem::FullRestore ? Ailment::None : Ailment::Paralysis);
    EXPECT_EQ(b.player.currentHp, lead.hp);
  }
  // Full Heal cures active status without altering HP.
  s.bag[BagItem::FullHeal] = 1;
  b.player.currentHp = lead.hp = 50;
  b.player.status = lead.status = Ailment::Burn;
  ASSERT_TRUE(session.useItem(BagItem::FullHeal, 0, low).accepted);
  EXPECT_EQ(lead.status, Ailment::None);
  EXPECT_EQ(b.player.status, Ailment::None);
  // Revive revives fainted bench member during battle.
  ASSERT_TRUE(createRecord(s.party.members[1], 4, 20, low));
  s.party.count = 2;
  s.party.members[1].hp = 0;
  s.party.members[1].status = Ailment::Poison;
  s.bag[BagItem::Revive] = 1;
  ASSERT_TRUE(session.useItem(BagItem::Revive, 1, low).accepted);
  EXPECT_EQ(s.party.members[1].hp, recordMaxHp(s.party.members[1]) / 2);
  EXPECT_EQ(s.party.members[1].status, Ailment::None);
  EXPECT_EQ(s.bag[BagItem::Revive], 0);
}
TEST_F(PokemonBattleSessionTest, InvalidChoiceStruggleAndEscape) {
  ASSERT_TRUE(wild(143, 70));
  harmless();
  EXPECT_FALSE(session.useMove(9, low).accepted);
  for (auto& m : b.player.moves) m.currentPp = 0;
  ASSERT_TRUE(session.useMove(0, low).turn.player.recoilApplied);
  EXPECT_EQ(session.run(low).phase, BattlePhase::Fled);
  EXPECT_FALSE(isSpeciesMarked(s.caught, 143));
}
TEST_F(PokemonBattleSessionTest, FailedCatchConsumesBallAndTurn) {
  ASSERT_TRUE(wild(150, 70));
  harmless();
  s.bag[BagItem::GreatBall] = 1;
  ASSERT_EQ(session.throwBall(BagItem::GreatBall, high).phase, BattlePhase::AwaitingAction);
  EXPECT_EQ(s.bag[BagItem::GreatBall], 0);
  EXPECT_EQ(b.opponent.moves[0].currentPp, 39);
  EXPECT_FALSE(isSpeciesMarked(s.caught, 150));
}

TEST_F(PokemonBattleSessionTest, CatchAfterTransformPreservesOriginalSpeciesAndSpentPp) {
  ASSERT_TRUE(wild(132, 30));
  EXPECT_FALSE(session.switchPokemon(1, low).accepted);
  lead.hp = b.player.currentHp = 1;
  ASSERT_TRUE(session.useItem(BagItem::Potion, 0, low).accepted);
  ASSERT_TRUE(b.opponent.transformed);
  ASSERT_TRUE(session.pause());
  ASSERT_TRUE(session.resume());
  ASSERT_EQ(session.throwBall(BagItem::PokeBall, low).phase, BattlePhase::Caught);
  const auto& ditto = s.party.members[1];
  EXPECT_EQ(ditto.speciesId, 132);
  EXPECT_EQ(ditto.moves[0].moveId, 144);
  EXPECT_EQ(ditto.moves[0].currentPp, moveData(144)->pp - 1);
}

TEST_F(PokemonBattleSessionTest, PausedLevelUpKeepsPpAndDoesNotHealAtTown) {
  createRecord(lead, 1, 6, low);
  lead.hp = 1;
  lead.moves[0].currentPp = 1;
  ASSERT_TRUE(wild());
  ASSERT_TRUE(session.pause());
  ASSERT_TRUE(applyCreditedMinutes(s, 90, low));
  ASSERT_TRUE(session.resume());
  EXPECT_EQ(b.player.level, lead.level);
  EXPECT_EQ(b.player.currentHp, lead.hp);
  EXPECT_LT(lead.hp, recordMaxHp(lead));
  EXPECT_EQ(b.player.moves[0].currentPp, 1);
  EXPECT_EQ(b.player.moves[2].moveId, 73);
}

TEST_F(PokemonBattleSessionTest, SimultaneousLastKnockoutKeepsXpAndRecovers) {
  lead.moves[0] = {153, 1};
  ASSERT_TRUE(wild());
  harmless();
  b.opponent.currentHp = 1;
  const auto xp = lead.totalXp;
  EXPECT_EQ(session.useMove(0, low).phase, BattlePhase::Lost);
  EXPECT_EQ(lead.hp, recordMaxHp(lead));
  EXPECT_EQ(lead.totalXp, xp + 34);
  EXPECT_TRUE(wild());
}

TEST_F(PokemonBattleSessionTest, TrainerBonusAppliesToGymEliteAndChampion) {
  for (const uint8_t gym : {1, 9, 13}) {
    s.map.area = s.map.highestUnlockedArea = gym == 1 ? 5 : 25;
    s.battleProgress = gym - 1;
    s.gauntletRound = gym <= 9 ? 0 : 4;
    const auto level = gymTeamLevel(gym, 0, s.battleProgress);
    createRecord(lead, 150, level, low);
    lead.moves[0] = {82, 10};
    const auto xp = lead.totalXp;
    ASSERT_TRUE(session.startLeague(gym));
    harmless();
    b.opponent.currentHp = 1;
    ASSERT_TRUE(session.useMove(0, low).accepted);
    EXPECT_EQ(lead.totalXp - xp, (level * 85 * 3 + 100) / 200);
    ASSERT_TRUE(session.pause());
    ASSERT_TRUE(forfeitSavedBattle(s));
    EXPECT_EQ(s.gauntletRound, 0);
  }
}

TEST_F(PokemonBattleSessionTest, OfficerJennySquirtleAndBadge6MasterBall) {
  // Officer Jenny gives Squirtle Lv15 after beating Lt. Surge (skipped if already owned).
  for (uint16_t starter : {25, 1, 4, 7}) {
    PokemonState fresh{};
    ASSERT_TRUE(startNewGame(fresh, starter, low));
    createRecord(fresh.party.members[0], 150, 70, low);
    fresh.party.members[0].moves[0] = {82, moveData(82)->pp};
    PokemonBattleSession local(fresh);

    auto winGym = [&](uint8_t gym, uint8_t townArea, uint16_t progressBefore) {
      fresh.map.area = fresh.map.highestUnlockedArea = townArea;
      fresh.battleProgress = progressBefore;
      fresh.party.members[0].moves[0].currentPp = moveData(82)->pp;
      EXPECT_TRUE(local.startLeague(gym));
      while (local.phase() != BattlePhase::Inactive) {
        fresh.savedBattle.opponent.currentHp = 1;
        fresh.savedBattle.opponent.moves = {{{150, 40}}};
        const auto step = local.useMove(0, low);
        ASSERT_TRUE(step.accepted);
        if (step.phase == BattlePhase::Won) break;
      }
    };

    // Route 24 boy gives Charmander Lv10 after Misty unless Charmander was the chosen starter.
    winGym(2, 8, 1);
    if (starter == 4) {
      EXPECT_EQ(local.lastGift().speciesId, 0);
    } else {
      EXPECT_EQ(local.lastGift().speciesId, 4);
      EXPECT_EQ(local.lastGift().level, 10);
      EXPECT_TRUE(local.lastGift().joinedParty);
      EXPECT_TRUE(isSpeciesMarked(fresh.caught, 4));
    }

    // Lt. Surge triggers Officer Jenny's Squirtle Lv10 unless Squirtle was the chosen starter.
    winGym(3, 10, 2);
    if (starter == 7) {
      EXPECT_EQ(local.lastGift().speciesId, 0);
    } else {
      EXPECT_EQ(local.lastGift().speciesId, 7);
      EXPECT_EQ(local.lastGift().level, 10);
      EXPECT_TRUE(local.lastGift().joinedParty);
      EXPECT_TRUE(isSpeciesMarked(fresh.caught, 7));
    }

    // Badge 6 (Sabrina) is gated behind Silph Co. Giovanni and does not give the Master Ball.
    EXPECT_EQ(fresh.bag[BagItem::MasterBall], 0);
    fresh.map.area = fresh.map.highestUnlockedArea = MAP_SAFFRON_CITY;
    fresh.battleProgress = 5;
    EXPECT_FALSE(local.startLeague(6));
    fresh.defeatedTrainers |= (uint64_t{1} << SILPH_CO_TRAINER_ID);
    winGym(6, MAP_SAFFRON_CITY, 5);
    EXPECT_EQ(fresh.bag[BagItem::MasterBall], 0);

    // Rematching Lt. Surge post-Champion never duplicates Squirtle.
    winGym(3, 10, CHAMPION_GYM_INDEX);
    EXPECT_EQ(local.lastGift().speciesId, 0);
  }

  // Silph Co. Giovanni in Saffron City (4-Pokemon team) awards the one-time Master Ball and supports pause/resume.
  {
    PokemonState fresh{};
    ASSERT_TRUE(startNewGame(fresh, 25, low));
    createRecord(fresh.party.members[0], 150, 70, low);
    fresh.party.members[0].moves[0] = {82, moveData(82)->pp};
    markSpecies(fresh.seen, 150);
    markSpecies(fresh.caught, 150);
    fresh.map.area = fresh.map.highestUnlockedArea = 19;  // Saffron City
    fresh.battleProgress = 5;
    EXPECT_TRUE(silphCoAvailable(fresh));
    PokemonBattleSession local(fresh);
    ASSERT_TRUE(local.startSilphCo());
    EXPECT_EQ(fresh.savedBattle.foeCount, 4);
    EXPECT_EQ(fresh.savedBattle.trainerId, SILPH_CO_TRAINER_ID);
    ASSERT_TRUE(local.pause());
    std::array<uint8_t, 16384> encoded{};
    const size_t n = encodeSave(fresh, 1, 1, encoded.data(), encoded.size());
    ASSERT_GT(n, 0U);
    PokemonState decoded{};
    uint32_t rngOut = 0;
    SaveHeader hdr{};
    ASSERT_TRUE(decodeSave(encoded.data(), n, decoded, rngOut, hdr));
    ASSERT_TRUE(local.resume());
    while (local.phase() != BattlePhase::Inactive) {
      fresh.savedBattle.opponent.currentHp = 1;
      fresh.savedBattle.opponent.moves = {{{150, 40}}};
      const auto step = local.useMove(0, low);
      ASSERT_TRUE(step.accepted);
      if (step.phase == BattlePhase::Won) break;
    }
    EXPECT_EQ(fresh.bag[BagItem::MasterBall], 1);
    EXPECT_EQ(local.lastRewards()[0].itemId, static_cast<uint8_t>(BagItem::MasterBall));
    EXPECT_EQ(local.lastRewards()[0].count, 1);
    EXPECT_FALSE(silphCoAvailable(fresh));
    EXPECT_FALSE(local.startSilphCo());
  }

  // Master Ball guarantees catching Mewtwo even on the worst RNG roll.
  ASSERT_TRUE(wild(150, 70));
  harmless();
  s.bag[BagItem::MasterBall] = 1;
  ASSERT_EQ(session.throwBall(BagItem::MasterBall, high).phase, BattlePhase::Caught);
  EXPECT_EQ(s.bag[BagItem::MasterBall], 0);
  EXPECT_TRUE(isSpeciesMarked(s.caught, 150));
}
}  // namespace
