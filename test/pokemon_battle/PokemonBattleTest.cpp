#include <gtest/gtest.h>

#include "PokemonBattle.h"
namespace {
using namespace pokemon;
uint32_t alwaysZero(void*, const uint32_t) { return 0; }
uint32_t alwaysMax(void*, const uint32_t upperExclusive) { return upperExclusive == 0 ? 0 : upperExclusive - 1U; }
uint32_t fixedRoll(void* context, const uint32_t upperExclusive) {
  const uint32_t value = *static_cast<const uint32_t*>(context);
  return upperExclusive == 0 ? 0 : std::min(value, upperExclusive - 1U);
}

const RandomSource ZERO_RANDOM{nullptr, alwaysZero};
const RandomSource MAX_RANDOM{nullptr, alwaysMax};

BattleCombatant makeCombatant(const uint16_t speciesId, const uint8_t level,
                              const std::initializer_list<uint8_t> moveIds) {
  BattleCombatant combatant{};
  combatant.speciesId = speciesId;
  combatant.level = level;
  const BaseStats* stats = baseStatsFor(speciesId);
  combatant.maxHp = stats == nullptr ? 1 : battleMaxHp(stats->hp, level);
  combatant.currentHp = combatant.maxHp;
  uint8_t slot = 0;
  for (const uint8_t moveId : moveIds) {
    if (slot >= BATTLE_MOVE_SLOTS) break;
    const MoveData* move = moveData(moveId);
    combatant.moves[slot] = BattleMoveSlot{moveId, move == nullptr ? static_cast<uint8_t>(0) : move->pp};
    ++slot;
  }
  return combatant;
}

TEST(PokemonBattle, StatFormulasScaleWithLevel) {
  EXPECT_TRUE(battleMaxHp(45, 5) > 10);  // at least the level/base floor terms
  EXPECT_TRUE(battleMaxHp(45, 50) > battleMaxHp(45, 5));
  EXPECT_TRUE(battleWorkingStat(49, 50) > battleWorkingStat(49, 5));
}

TEST(PokemonBattle, DamagingMoveReducesDefenderHpAndReportsSuperEffective) {
  BattleCombatant squirtle = makeCombatant(7, 30, {55});
  BattleCombatant charmander = makeCombatant(4, 5, {33});
  const uint16_t hpBefore = charmander.currentHp;

  const BattleTurnResult result = stepBattle(squirtle, charmander, 0, ZERO_RANDOM);
  EXPECT_TRUE(result.player.event == BattleLogEvent::MoveSuperEffective);
  EXPECT_TRUE(charmander.currentHp < hpBefore);
}

TEST(PokemonBattle, FireMoveIsNotVeryEffectiveAgainstWaterAndCanBurn) {
  BattleCombatant charmander = makeCombatant(4, 20, {52});
  BattleCombatant squirtle = makeCombatant(7, 5, {33});  // slower dummy target

  const BattleTurnResult result = stepBattle(charmander, squirtle, 0, MAX_RANDOM);
  EXPECT_TRUE(result.player.event == BattleLogEvent::MoveNotVeryEffective);
  EXPECT_TRUE(squirtle.status == Ailment::None);
}

TEST(PokemonBattle, StatusMoveWithZeroAilmentChanceAlwaysAppliesItsAilment) {
  BattleCombatant bulbasaur = makeCombatant(1, 30, {77});  // fast enough to act first
  BattleCombatant charmander = makeCombatant(4, 5, {33});
  const BattleTurnResult result = stepBattle(bulbasaur, charmander, 0, ZERO_RANDOM);
  EXPECT_TRUE(result.player.event == BattleLogEvent::InflictedStatus);
  EXPECT_TRUE(charmander.status == Ailment::Poison);
}

TEST(PokemonBattle, FaintingEndsTheBattleImmediatelyWithoutARetaliation) {
  BattleCombatant strong = makeCombatant(1, 100, {33});
  BattleCombatant weak = makeCombatant(4, 2, {33});
  weak.currentHp = 1;
  weak.maxHp = 1;
  const BattleTurnResult result = stepBattle(strong, weak, 0, ZERO_RANDOM);
  EXPECT_TRUE(weak.currentHp == 0);
  EXPECT_TRUE(result.outcome == BattleOutcome::PlayerWon);
  EXPECT_TRUE(result.opponent.event == BattleLogEvent::Fainted);
}

TEST(PokemonBattle, OpponentOnlyTurnCanFaintThePlayer) {
  BattleCombatant player = makeCombatant(1, 5, {33});
  BattleCombatant opponent = makeCombatant(4, 60, {52});  // Ember, way overleveled
  const BattleTurnResult result = stepOpponentOnlyTurn(player, opponent, ZERO_RANDOM);
  EXPECT_TRUE(result.outcome == BattleOutcome::OpponentWon);
  EXPECT_TRUE(result.player.event == BattleLogEvent::Fainted);
}

TEST(PokemonBattle, PokeBallCatchOddsScaleWithHpAndCaptureRate) {
  BattleCombatant fullHp = makeCombatant(1, 20, {});
  EXPECT_TRUE(attemptCatch(fullHp, BallKind::Poke, ZERO_RANDOM));
  EXPECT_TRUE(!attemptCatch(fullHp, BallKind::Poke, MAX_RANDOM));
  uint32_t roll = 50;
  const RandomSource midRandom{&roll, fixedRoll};
  EXPECT_TRUE(!attemptCatch(fullHp, BallKind::Poke, midRandom));

  BattleCombatant wounded = makeCombatant(1, 20, {});
  wounded.currentHp = wounded.maxHp / 10;
  wounded.status = Ailment::Paralysis;
  EXPECT_TRUE(attemptCatch(wounded, BallKind::Poke, midRandom));
}

TEST(PokemonBattle, ApplyStatStageMultiplierMatchesGen1Table) {
  EXPECT_TRUE(applyStatStage(100, 0) == 100);
  EXPECT_TRUE(applyStatStage(100, 1) == 150);
  EXPECT_TRUE(applyStatStage(100, 2) == 200);
  EXPECT_TRUE(applyStatStage(100, 6) == 400);
  EXPECT_TRUE(applyStatStage(100, -1) == 66);
  EXPECT_TRUE(applyStatStage(100, -6) == 25);

  EXPECT_TRUE(applyStatStage(100, 10) == applyStatStage(100, 6));
  EXPECT_TRUE(applyStatStage(100, -10) == applyStatStage(100, -6));
}

TEST(PokemonBattle, ApplyAccuracyEvasionStageMultiplierMatchesGen1Table) {
  EXPECT_TRUE(applyAccuracyEvasionStage(100, 0) == 100);
  EXPECT_TRUE(applyAccuracyEvasionStage(100, 1) == 133);
  EXPECT_TRUE(applyAccuracyEvasionStage(100, 6) == 300);
  EXPECT_TRUE(applyAccuracyEvasionStage(100, -1) == 75);
  EXPECT_TRUE(applyAccuracyEvasionStage(100, -6) == 33);
}

TEST(PokemonBattle, StatChangeAtCapReportsFailureInsteadOfExceedingBounds) {
  BattleCombatant attacker = makeCombatant(1, 20, {14});  // Swords Dance, +2 Attack
  attacker.attackStage = 6;                               // already at the cap
  BattleCombatant defender = makeCombatant(4, 20, {33});
  const BattleTurnResult result = stepBattle(attacker, defender, 0, ZERO_RANDOM);
  EXPECT_TRUE(result.player.event == BattleLogEvent::StatChangeFailed);
  EXPECT_TRUE(attacker.attackStage == 6);
}

TEST(PokemonBattle, HazeResetsBothSidesStatStages) {
  BattleCombatant attacker = makeCombatant(1, 20, {114});  // Haze
  attacker.attackStage = 2;
  BattleCombatant defender = makeCombatant(4, 20, {33});
  defender.defenseStage = -3;
  const BattleTurnResult result = stepBattle(attacker, defender, 0, ZERO_RANDOM);
  EXPECT_TRUE(result.player.event == BattleLogEvent::StatsReset);
  EXPECT_TRUE(attacker.attackStage == 0);
  EXPECT_TRUE(defender.defenseStage == 0);
}

TEST(PokemonBattle, SpeedStageCanFlipWhichSideActsFirst) {
  BattleCombatant bulbasaur = makeCombatant(1, 20, {33});
  bulbasaur.currentHp = 1;
  bulbasaur.maxHp = 1;
  BattleCombatant charmander = makeCombatant(4, 20, {52});
  const BattleTurnResult baseline = stepBattle(bulbasaur, charmander, 0, ZERO_RANDOM);
  EXPECT_TRUE(!baseline.player.acted);

  BattleCombatant fastBulbasaur = makeCombatant(1, 20, {33});
  fastBulbasaur.currentHp = 1;
  fastBulbasaur.maxHp = 1;
  fastBulbasaur.speedStage = 6;
  BattleCombatant slowCharmander = makeCombatant(4, 20, {52});
  const BattleTurnResult boosted = stepBattle(fastBulbasaur, slowCharmander, 0, ZERO_RANDOM);
  EXPECT_TRUE(boosted.player.acted);
}

TEST(PokemonBattle, AccuracyStageLoweringCanCauseAMissThatWouldOtherwiseHit) {
  uint32_t roll = 50;  // between the staged (33) and unstaged (100) accuracy thresholds
  const RandomSource midRandom{&roll, fixedRoll};

  BattleCombatant plainAttacker = makeCombatant(1, 20, {33});
  BattleCombatant plainDefender = makeCombatant(4, 20, {33});
  EXPECT_TRUE(stepBattle(plainAttacker, plainDefender, 0, midRandom).player.event != BattleLogEvent::MoveMissed);

  BattleCombatant debuffedAttacker = makeCombatant(1, 20, {33});
  debuffedAttacker.accuracyStage = -6;
  BattleCombatant defender = makeCombatant(4, 20, {33});
  EXPECT_TRUE(stepBattle(debuffedAttacker, defender, 0, midRandom).player.event == BattleLogEvent::MoveMissed);
}

TEST(PokemonBattle, CriticalHitIgnoresAttackersUnfavorableNegativeAttackStage) {
  uint32_t critRoll = 15;  // guarantees both max variance and a crit on Slash
  const RandomSource critRandom{&critRoll, fixedRoll};

  BattleCombatant debuffed = makeCombatant(1, 20, {163});  // Slash, high-crit move
  debuffed.attackStage = -1;
  BattleCombatant defenderA = makeCombatant(4, 20, {33});
  stepBattle(debuffed, defenderA, 0, critRandom);

  BattleCombatant normal = makeCombatant(1, 20, {163});
  BattleCombatant defenderB = makeCombatant(4, 20, {33});
  stepBattle(normal, defenderB, 0, critRandom);

  const uint16_t debuffedDamage = defenderA.maxHp - defenderA.currentHp;
  const uint16_t normalDamage = defenderB.maxHp - defenderB.currentHp;
  EXPECT_TRUE(debuffedDamage == normalDamage);
}

TEST(PokemonBattle, CriticalHitIgnoresDefendersUnfavorablePositiveDefenseStage) {
  uint32_t critRoll = 15;
  const RandomSource critRandom{&critRoll, fixedRoll};

  BattleCombatant attackerA = makeCombatant(1, 20, {163});
  BattleCombatant buffedDefender = makeCombatant(4, 20, {33});
  buffedDefender.defenseStage = 2;
  stepBattle(attackerA, buffedDefender, 0, critRandom);

  BattleCombatant attackerB = makeCombatant(1, 20, {163});
  BattleCombatant plainDefender = makeCombatant(4, 20, {33});
  stepBattle(attackerB, plainDefender, 0, critRandom);

  const uint16_t buffedDamage = buffedDefender.maxHp - buffedDefender.currentHp;
  const uint16_t plainDamage = plainDefender.maxHp - plainDefender.currentHp;
  EXPECT_TRUE(buffedDamage == plainDamage);
}

TEST(PokemonBattle, RecoilMoveDamagesTheAttackerAfterDealingDamage) {
  uint32_t context = 70;
  const RandomSource fixedRandom{&context, fixedRoll};
  BattleCombatant attacker = makeCombatant(4, 20, {36});  // Charmander, Take Down

  BattleCombatant defender = makeCombatant(1, 20, {33});
  defender.maxHp = 200;
  defender.currentHp = 200;

  defender.status = Ailment::Sleep;
  defender.statusTurns = 5;
  const uint16_t attackerHpBefore = attacker.currentHp;
  const uint16_t defenderHpBefore = defender.currentHp;
  const BattleTurnResult result = stepBattle(attacker, defender, 0, fixedRandom);
  EXPECT_TRUE(defender.currentHp < defenderHpBefore);
  EXPECT_TRUE(result.player.recoilApplied);
  EXPECT_TRUE(attacker.currentHp < attackerHpBefore);
  const uint16_t damageDealt = defenderHpBefore - defender.currentHp;
  const uint16_t recoilTaken = attackerHpBefore - attacker.currentHp;
  EXPECT_TRUE(recoilTaken == std::max<uint16_t>(1, static_cast<uint16_t>(damageDealt / 4U)));
}

TEST(PokemonBattle, MultiHitMoveConnectsMultipleTimesAndReportsHitCount) {
  uint32_t context = 7;
  const RandomSource fixedRandom{&context, fixedRoll};
  BattleCombatant attacker = makeCombatant(4, 30, {4});  // Charmander, Comet Punch

  BattleCombatant defender = makeCombatant(1, 30, {33});  // Bulbasaur
  defender.maxHp = 300;
  defender.currentHp = 300;
  const BattleTurnResult result = stepBattle(attacker, defender, 0, fixedRandom);
  EXPECT_TRUE(result.player.hitCount == 5);
}

TEST(PokemonBattle, ForcedStruggleSentinelDealsDamageAndRecoilsWithNoLearnedMove) {
  BattleCombatant attacker = makeCombatant(4, 30, {});  // Charmander, no moves at all

  BattleCombatant defender = makeCombatant(7, 20, {33});
  defender.maxHp = 200;
  defender.currentHp = 200;

  defender.status = Ailment::Sleep;
  defender.statusTurns = 5;
  const uint16_t attackerHpBefore = attacker.currentHp;
  const uint16_t defenderHpBefore = defender.currentHp;
  const BattleTurnResult result = stepBattle(attacker, defender, BATTLE_MOVE_SLOTS, MAX_RANDOM);
  EXPECT_TRUE(result.player.acted);
  EXPECT_TRUE(result.player.moveSlot == BATTLE_MOVE_SLOTS);
  EXPECT_TRUE(defender.currentHp < defenderHpBefore);
  EXPECT_TRUE(result.player.recoilApplied);
  EXPECT_TRUE(attacker.currentHp < attackerHpBefore);
  const uint16_t damageDealt = defenderHpBefore - defender.currentHp;
  const uint16_t recoilTaken = attackerHpBefore - attacker.currentHp;
  EXPECT_TRUE(recoilTaken == std::max<uint16_t>(1, static_cast<uint16_t>(damageDealt / 2U)));
}

TEST(PokemonBattle, OpponentStrugglesWhenAllOfItsLearnedMovesAreOutOfPp) {
  BattleCombatant player = makeCombatant(4, 20, {45});  // Growl: harmless filler, never KOs
  BattleCombatant opponent = makeCombatant(7, 20, {33, 55});
  opponent.moves[0].currentPp = 0;
  opponent.moves[1].currentPp = 0;
  const BattleTurnResult result = stepBattle(player, opponent, 0, MAX_RANDOM);
  EXPECT_TRUE(result.opponent.acted);
  EXPECT_TRUE(result.opponent.moveSlot == BATTLE_MOVE_SLOTS);
  EXPECT_TRUE(result.opponent.event != BattleLogEvent::MoveHadNoPp);
  EXPECT_TRUE(result.opponent.recoilApplied);
}

TEST(PokemonBattle, BattleVictoryXpScalesWithTheLevelGap) {
  EXPECT_TRUE(battleVictoryXp(5, 5) == 5);  // same level: the opponent's level
  EXPECT_TRUE(battleVictoryXp(65, 65) == 65);
  EXPECT_TRUE(battleVictoryXp(14, 24) == 8);   // 10 levels above: x0.56
  EXPECT_TRUE(battleVictoryXp(50, 40) == 63);  // 10 levels below: x1.27
  EXPECT_TRUE(battleVictoryXp(65, 95) == 40);
  EXPECT_TRUE(battleVictoryXp(2, 100) == 1);  // never 0 for a real win
  EXPECT_TRUE(battleVictoryXp(0, 50) == 0);
}

TEST(PokemonBattle, SeismicTossAndNightShadeDealDamageEqualToUsersLevel) {
  BattleCombatant charmander = makeCombatant(4, 20, {69});  // Seismic Toss
  BattleCombatant bulbasaur = makeCombatant(1, 20, {33});
  const uint16_t hpBefore = bulbasaur.currentHp;
  const BattleTurnResult result = stepBattle(charmander, bulbasaur, 0, ZERO_RANDOM);
  EXPECT_TRUE(hpBefore - bulbasaur.currentHp == 20);
  EXPECT_TRUE(result.player.event == BattleLogEvent::MoveHit);

  BattleCombatant charmander2 = makeCombatant(4, 20, {101});  // Night Shade
  BattleCombatant bulbasaur2 = makeCombatant(1, 20, {33});
  const uint16_t hpBefore2 = bulbasaur2.currentHp;
  stepBattle(charmander2, bulbasaur2, 0, ZERO_RANDOM);
  EXPECT_TRUE(hpBefore2 - bulbasaur2.currentHp == 20);
}

TEST(PokemonBattle, DragonRageAndSonicBoomDealFixedFlatDamage) {
  BattleCombatant charmander = makeCombatant(4, 30, {82});  // Dragon Rage
  BattleCombatant bulbasaur = makeCombatant(1, 30, {33});
  const uint16_t hpBefore = bulbasaur.currentHp;
  stepBattle(charmander, bulbasaur, 0, ZERO_RANDOM);
  EXPECT_TRUE(hpBefore - bulbasaur.currentHp == 40);

  BattleCombatant charmander2 = makeCombatant(4, 30, {49});  // Sonic Boom
  BattleCombatant bulbasaur2 = makeCombatant(1, 30, {33});
  const uint16_t hpBefore2 = bulbasaur2.currentHp;
  stepBattle(charmander2, bulbasaur2, 0, ZERO_RANDOM);
  EXPECT_TRUE(hpBefore2 - bulbasaur2.currentHp == 20);
}

TEST(PokemonBattle, CounterReflectsDoubleTheLastPhysicalDamageTakenThisTurn) {
  BattleCombatant charmander = makeCombatant(4, 6, {33});  // Tackle
  BattleCombatant squirtle = makeCombatant(7, 5, {68});    // Counter
  const uint16_t squirtleHpBefore = squirtle.currentHp;
  const uint16_t charmanderHpBefore = charmander.currentHp;

  const BattleTurnResult result = stepBattle(squirtle, charmander, 0, ZERO_RANDOM);

  const uint16_t tackleDamage = squirtleHpBefore - squirtle.currentHp;
  EXPECT_TRUE(tackleDamage > 0);
  const uint16_t counterDamage = charmanderHpBefore - charmander.currentHp;
  EXPECT_TRUE(counterDamage == tackleDamage * 2U);
  EXPECT_TRUE(result.player.event != BattleLogEvent::MoveFailed);
}

TEST(PokemonBattle, FlinchMoveCanPreventTheTargetsActionThisSameTurn) {
  BattleCombatant charmander = makeCombatant(4, 20, {23});  // Stomp
  BattleCombatant bulbasaur = makeCombatant(1, 20, {33});   // Tackle
  const uint16_t charmanderHpBefore = charmander.currentHp;

  const BattleTurnResult result = stepBattle(charmander, bulbasaur, 0, ZERO_RANDOM);

  EXPECT_TRUE(result.opponent.event == BattleLogEvent::Flinched);
  EXPECT_TRUE(charmander.currentHp == charmanderHpBefore);
}

TEST(PokemonBattle, DrainMoveHealsHalfTheDamageDealtAndCapsAtMaxHp) {
  BattleCombatant charmander = makeCombatant(4, 30, {71});  // Absorb
  BattleCombatant bulbasaur = makeCombatant(1, 5, {45});    // Growl
  charmander.currentHp = static_cast<uint16_t>(charmander.maxHp / 2U);
  const uint16_t hpBeforeHeal = charmander.currentHp;
  const uint16_t bulbasaurHpBefore = bulbasaur.currentHp;

  const BattleTurnResult result = stepBattle(charmander, bulbasaur, 0, ZERO_RANDOM);

  const uint16_t damageDealt = static_cast<uint16_t>(bulbasaurHpBefore - bulbasaur.currentHp);
  EXPECT_TRUE(damageDealt > 0);
  EXPECT_TRUE(result.player.drainApplied);
  const uint16_t healed = static_cast<uint16_t>(charmander.currentHp - hpBeforeHeal);
  EXPECT_TRUE(healed == std::max<uint16_t>(1, static_cast<uint16_t>(damageDealt / 2U)));

  BattleCombatant charmander2 = makeCombatant(4, 30, {71});
  BattleCombatant bulbasaur2 = makeCombatant(1, 5, {45});
  stepBattle(charmander2, bulbasaur2, 0, ZERO_RANDOM);
  EXPECT_TRUE(charmander2.currentHp == charmander2.maxHp);
}

TEST(PokemonBattle, StatusMoveWithAilmentRespectsTypeImmunity) {
  BattleCombatant charmander = makeCombatant(4, 30, {86});  // Thunder Wave
  BattleCombatant sandshrew = makeCombatant(27, 5, {45});   // Growl - harmless filler
  const BattleTurnResult result = stepBattle(charmander, sandshrew, 0, ZERO_RANDOM);
  EXPECT_TRUE(result.player.event == BattleLogEvent::MoveNoEffect);
  EXPECT_TRUE(sandshrew.status == Ailment::None);

  BattleCombatant charmanderVsBulbasaur = makeCombatant(4, 30, {86});
  BattleCombatant bulbasaur = makeCombatant(1, 5, {45});
  const BattleTurnResult resultVsBulbasaur = stepBattle(charmanderVsBulbasaur, bulbasaur, 0, ZERO_RANDOM);
  EXPECT_TRUE(resultVsBulbasaur.player.event == BattleLogEvent::InflictedStatus);
  EXPECT_TRUE(bulbasaur.status == Ailment::Paralysis);
}

TEST(PokemonBattle, TwoTurnMoveReleasesEvenWhenItsLastPpWasSpentOnTheChargeTurn) {
  BattleCombatant charmander = makeCombatant(4, 30, {19});  // Fly
  BattleCombatant bulbasaur = makeCombatant(1, 5, {33});    // Tackle
  charmander.moves[0].currentPp = 1;
  const uint16_t hpBeforeCharge = bulbasaur.currentHp;

  const BattleTurnResult chargeResult = stepBattle(charmander, bulbasaur, 0, ZERO_RANDOM);
  EXPECT_TRUE(chargeResult.player.event == BattleLogEvent::ChargingMove);
  EXPECT_TRUE(charmander.moves[0].currentPp == 0);
  EXPECT_TRUE(charmander.forcedMoveId == 19);
  EXPECT_TRUE(charmander.invulnerable);

  const BattleTurnResult releaseResult = stepBattle(charmander, bulbasaur, 0, ZERO_RANDOM);
  EXPECT_TRUE(releaseResult.player.event != BattleLogEvent::MoveHadNoPp);
  EXPECT_TRUE(releaseResult.player.event != BattleLogEvent::ChargingMove);
  EXPECT_TRUE(bulbasaur.currentHp < hpBeforeCharge);
  EXPECT_TRUE(charmander.forcedMoveId == 0);
  EXPECT_TRUE(!charmander.invulnerable);
  EXPECT_TRUE(charmander.moves[0].currentPp == 0);  // still no second PP charge on release
}

TEST(PokemonBattle, TrapMoveLocksTheAttackerIntoRepeatingItAndBypassesAccuracyOnFollowUpTurns) {
  BattleCombatant charmander = makeCombatant(4, 20, {35});  // Wrap
  BattleCombatant bulbasaur = makeCombatant(1, 20, {45});   // Growl - harmless filler
  stepBattle(charmander, bulbasaur, 0, ZERO_RANDOM);
  EXPECT_TRUE(charmander.forcedMoveId == 35);
  EXPECT_TRUE(charmander.forcedTurnsRemaining > 0);
  uint32_t highRollContext = 99;
  const RandomSource highRoll{&highRollContext, fixedRoll};
  const uint16_t hpBeforeContinuation = bulbasaur.currentHp;
  stepBattle(charmander, bulbasaur, 0, highRoll);
  EXPECT_TRUE(bulbasaur.currentHp < hpBeforeContinuation);
}

TEST(PokemonBattle, BideStoresDamageOverTwoTurnsThenReleasesDoubleItBack) {
  BattleCombatant bulbasaur = makeCombatant(1, 80, {117});  // Bide
  BattleCombatant charmander = makeCombatant(4, 50, {52});  // Ember
  const uint16_t charmanderHpBeforeRelease = charmander.currentHp;

  const BattleTurnResult turn1 = stepBattle(bulbasaur, charmander, 0, MAX_RANDOM);
  EXPECT_TRUE(turn1.player.event == BattleLogEvent::ChargingMove);
  EXPECT_TRUE(bulbasaur.bideTurnsRemaining == 1);
  const uint16_t storedAfterTurn1 = bulbasaur.bideDamageStored;
  EXPECT_TRUE(storedAfterTurn1 > 0);

  const BattleTurnResult turn2 = stepBattle(bulbasaur, charmander, 0, MAX_RANDOM);
  EXPECT_TRUE(turn2.player.event != BattleLogEvent::ChargingMove);
  EXPECT_TRUE(bulbasaur.bideTurnsRemaining == 0);

  const uint16_t chargedmanderDamageThisRelease =
      static_cast<uint16_t>(charmanderHpBeforeRelease - charmander.currentHp);
  EXPECT_TRUE(chargedmanderDamageThisRelease >= storedAfterTurn1 * 2U);
}

TEST(PokemonBattle, RecoverHealsHalfMaxHpAndFailsAtFullHealth) {
  BattleCombatant bulbasaur = makeCombatant(1, 30, {105});  // Recover
  bulbasaur.currentHp = static_cast<uint16_t>(bulbasaur.maxHp / 4U);
  const uint16_t hpBeforeHeal = bulbasaur.currentHp;
  BattleCombatant dummy = makeCombatant(4, 5, {45});
  const BattleTurnResult healResult = stepBattle(bulbasaur, dummy, 0, ZERO_RANDOM);
  EXPECT_TRUE(healResult.player.drainApplied);
  EXPECT_TRUE(bulbasaur.currentHp > hpBeforeHeal);

  BattleCombatant bulbasaurFull = makeCombatant(1, 30, {105});
  BattleCombatant dummy2 = makeCombatant(4, 5, {45});
  const BattleTurnResult fullResult = stepBattle(bulbasaurFull, dummy2, 0, ZERO_RANDOM);
  EXPECT_TRUE(fullResult.player.event == BattleLogEvent::MoveFailed);
  EXPECT_TRUE(bulbasaurFull.moves[0].currentPp == moveData(105)->pp - 1);  // the turn (and PP) is still spent
}

TEST(PokemonBattle, RestFullyHealsCuresStatusAndSleepsForAFixedTwoTurns) {
  BattleCombatant bulbasaur = makeCombatant(1, 30, {156});  // Rest
  bulbasaur.currentHp = 1;
  bulbasaur.status = Ailment::Poison;
  BattleCombatant dummy = makeCombatant(4, 5, {45});
  stepBattle(bulbasaur, dummy, 0, ZERO_RANDOM);
  EXPECT_TRUE(bulbasaur.currentHp == bulbasaur.maxHp);
  EXPECT_TRUE(bulbasaur.status == Ailment::Sleep);
  EXPECT_TRUE(bulbasaur.statusTurns == 2);
}

TEST(PokemonBattle, DisableLocksOutARandomMoveWithPpAndFailsIfNoneQualify) {
  BattleCombatant charmander = makeCombatant(4, 20, {50});     // Disable
  BattleCombatant bulbasaur = makeCombatant(1, 20, {33, 45});  // Tackle, Growl
  const BattleTurnResult result = stepBattle(charmander, bulbasaur, 0, ZERO_RANDOM);
  EXPECT_TRUE(result.player.event == BattleLogEvent::MoveDisabled);
  EXPECT_TRUE(bulbasaur.disableTurnsRemaining > 0);
  EXPECT_TRUE(bulbasaur.disabledMoveSlot < 2);

  BattleCombatant charmander2 = makeCombatant(4, 20, {50});
  BattleCombatant bulbasaurNoPp = makeCombatant(1, 20, {33});
  bulbasaurNoPp.moves[0].currentPp = 0;
  const BattleTurnResult failResult = stepBattle(charmander2, bulbasaurNoPp, 0, ZERO_RANDOM);
  EXPECT_TRUE(failResult.player.event == BattleLogEvent::MoveNoEffect);
}

TEST(PokemonBattle, SubstituteBlocksAnOpponentsStatLoweringMove) {
  BattleCombatant bulbasaur = makeCombatant(1, 30, {33});
  bulbasaur.substituteHp = 10;
  BattleCombatant charmander = makeCombatant(4, 5, {45});  // Growl - opponent-debuff
  stepOpponentOnlyTurn(bulbasaur, charmander, ZERO_RANDOM);
  EXPECT_TRUE(bulbasaur.attackStage == 0);
}

TEST(PokemonBattle, ConversionAppliesStabForTheNewTypeOnDamagingMoves) {
  BattleCombatant converted = makeCombatant(1, 20, {55});  // Water Gun
  converted.conversionType1 = PokemonType::Water;
  BattleCombatant unconverted = makeCombatant(1, 20, {55});
  BattleCombatant defenderForConverted = makeCombatant(4, 50, {33});
  BattleCombatant defenderForUnconverted = makeCombatant(4, 50, {33});
  stepOpponentOnlyTurn(defenderForConverted, converted, ZERO_RANDOM);
  stepOpponentOnlyTurn(defenderForUnconverted, unconverted, ZERO_RANDOM);
  const uint16_t convertedDamage = defenderForConverted.maxHp - defenderForConverted.currentHp;
  const uint16_t unconvertedDamage = defenderForUnconverted.maxHp - defenderForUnconverted.currentHp;
  EXPECT_TRUE(convertedDamage > unconvertedDamage);
}

TEST(PokemonBattle, MimicCopiesOneOfTheDefendersMovesWithFivePpIntoTheUsersSlot) {
  BattleCombatant mimicUser = makeCombatant(4, 30, {102});  // Mimic only
  BattleCombatant tackler = makeCombatant(7, 5, {33});      // Tackle only - deterministic pick
  const uint8_t mimicBasePp = moveData(102)->pp;
  const BattleTurnResult result = stepOpponentOnlyTurn(tackler, mimicUser, ZERO_RANDOM);
  EXPECT_TRUE(result.opponent.event == BattleLogEvent::MimicCopied);
  EXPECT_TRUE(result.opponent.redirectedMoveId == 33);
  EXPECT_TRUE(mimicUser.moves[0].moveId == 33);
  EXPECT_TRUE(mimicUser.moves[0].currentPp == 5);
  EXPECT_TRUE(mimicUser.mimicActive);
  EXPECT_TRUE(mimicUser.mimicSlot == 0);
  EXPECT_TRUE(mimicUser.mimicOriginalPp == mimicBasePp - 1U);
}

TEST(PokemonBattle, TransformCopiesSpeciesStatStagesAndMovesetButKeepsHpLevelAndStatus) {
  BattleCombatant charmander = makeCombatant(4, 20, {144});  // Transform
  BattleCombatant squirtle = makeCombatant(7, 20, {55});     // Water Gun
  squirtle.attackStage = 2;
  const uint16_t originalHp = charmander.currentHp;
  const uint8_t originalLevel = charmander.level;
  const BattleTurnResult result = stepOpponentOnlyTurn(squirtle, charmander, ZERO_RANDOM);
  EXPECT_TRUE(result.opponent.event == BattleLogEvent::Transformed);
  EXPECT_TRUE(charmander.speciesId == 7);
  EXPECT_TRUE(charmander.attackStage == 2);
  EXPECT_TRUE(charmander.moves[0].moveId == 55);
  EXPECT_TRUE(charmander.moves[0].currentPp == 5);
  EXPECT_TRUE(charmander.currentHp == originalHp);
  EXPECT_TRUE(charmander.level == originalLevel);
  EXPECT_TRUE(charmander.transformed);
}

TEST(PokemonBattle, EndOfTurnStatusTickDoesNotOverwriteTeleportOrForcedSwitch) {
  BattleCombatant teleporter = makeCombatant(4, 30, {100});  // Teleport
  teleporter.status = Ailment::Poison;
  BattleCombatant target = makeCombatant(7, 30, {45});
  const BattleTurnResult teleported = stepPlayerOnlyTurn(teleporter, target, 0, ZERO_RANDOM);
  EXPECT_TRUE(teleported.player.event == BattleLogEvent::Teleported);

  BattleCombatant roarer = makeCombatant(4, 30, {18});  // Whirlwind
  roarer.status = Ailment::Poison;
  BattleCombatant victim = makeCombatant(7, 30, {45});
  const BattleTurnResult forced = stepPlayerOnlyTurn(roarer, victim, 0, ZERO_RANDOM);
  EXPECT_TRUE(forced.player.event == BattleLogEvent::ForcedSwitch);

  BattleCombatant plain = makeCombatant(4, 30, {45});  // Growl
  plain.status = Ailment::Poison;
  BattleCombatant other = makeCombatant(7, 30, {45});
  EXPECT_TRUE(stepPlayerOnlyTurn(plain, other, 0, ZERO_RANDOM).player.event == BattleLogEvent::StatusDamage);
}

TEST(PokemonBattle, BurnHalvesAttackerAttackForPhysicalMoves) {
  BattleCombatant burned = makeCombatant(4, 20, {33});  // Tackle
  burned.status = Ailment::Burn;
  BattleCombatant healthy = makeCombatant(4, 20, {33});
  BattleCombatant defenderForBurned = makeCombatant(7, 50, {45});
  BattleCombatant defenderForHealthy = makeCombatant(7, 50, {45});
  stepOpponentOnlyTurn(defenderForBurned, burned, ZERO_RANDOM);
  stepOpponentOnlyTurn(defenderForHealthy, healthy, ZERO_RANDOM);
  const uint16_t burnedDamage = defenderForBurned.maxHp - defenderForBurned.currentHp;
  const uint16_t healthyDamage = defenderForHealthy.maxHp - defenderForHealthy.currentHp;
  EXPECT_TRUE(burnedDamage < healthyDamage);
}

TEST(PokemonBattle, DreamEaterFailsUnlessTargetIsAsleep) {
  BattleCombatant eater = makeCombatant(1, 30, {138});  // Dream Eater
  BattleCombatant awakeTarget = makeCombatant(4, 30, {45});
  const BattleTurnResult result = stepOpponentOnlyTurn(awakeTarget, eater, ZERO_RANDOM);
  EXPECT_TRUE(result.opponent.event == BattleLogEvent::MoveFailed);
  EXPECT_TRUE(awakeTarget.currentHp == awakeTarget.maxHp);
}

TEST(PokemonBattle, HyperBeamForcesARechargeTurnAfterHitting) {
  BattleCombatant hyperBeamer = makeCombatant(4, 30, {63});  // Hyper Beam
  BattleCombatant target = makeCombatant(7, 100, {45});      // durable enough to survive
  stepOpponentOnlyTurn(target, hyperBeamer, ZERO_RANDOM);
  EXPECT_TRUE(hyperBeamer.mustRecharge);
  const uint16_t targetHpAfterFirstHit = target.currentHp;
  const BattleTurnResult result = stepOpponentOnlyTurn(target, hyperBeamer, ZERO_RANDOM);
  EXPECT_TRUE(result.opponent.event == BattleLogEvent::MustRecharge);
  EXPECT_TRUE(target.currentHp == targetHpAfterFirstHit);
  EXPECT_TRUE(!hyperBeamer.mustRecharge);
}

TEST(PokemonBattle, WrapImmobilizesTheTargetWhileTrapped) {
  BattleCombatant wrapper = makeCombatant(4, 50, {35});  // Wrap
  BattleCombatant target = makeCombatant(7, 50, {45});   // Growl - would lower wrapper's Attack if it ran
  stepOpponentOnlyTurn(target, wrapper, ZERO_RANDOM);
  EXPECT_TRUE(target.trappedTurnsRemaining > 0);
  const BattleTurnResult result = stepBattle(target, wrapper, 0, ZERO_RANDOM);
  EXPECT_TRUE(result.player.event == BattleLogEvent::Trapped);
  EXPECT_TRUE(wrapper.attackStage == 0);
}

TEST(PokemonBattle, SplashReportsNothingHappenedInsteadOfMoveHit) {
  BattleCombatant splasher = makeCombatant(4, 30, {150});  // Splash
  BattleCombatant dummy = makeCombatant(7, 30, {45});
  const BattleTurnResult result = stepOpponentOnlyTurn(dummy, splasher, ZERO_RANDOM);
  EXPECT_TRUE(result.opponent.event == BattleLogEvent::NothingHappened);
}

TEST(PokemonBattle, SubstituteBlocksAilmentInflictionOnTheHitThatBreaksIt) {
  BattleCombatant attacker = makeCombatant(4, 50, {52});  // Charmander, Ember
  BattleCombatant defender = makeCombatant(7, 50, {45});  // Squirtle, Growl (unused)
  defender.substituteHp = 1;
  stepOpponentOnlyTurn(defender, attacker, ZERO_RANDOM);
  EXPECT_TRUE(defender.substituteHp == 0);        // the hit broke it
  EXPECT_TRUE(defender.status == Ailment::None);  // but the real Pokemon was never touched
}

TEST(PokemonBattle, SpeedBadgeBoostCanFlipWhichSideActsFirst) {
  BattleCombatant boostedSquirtle = makeCombatant(7, 50, {153});  // Explosion
  boostedSquirtle.badgeBoostMask = BADGE_BOOST_SPEED;
  BattleCombatant bulbasaurVsBoosted = makeCombatant(1, 50, {45});  // Growl
  const BattleTurnResult boostedResult = stepBattle(boostedSquirtle, bulbasaurVsBoosted, 0, ZERO_RANDOM);
  EXPECT_TRUE(!boostedResult.opponent.acted);

  BattleCombatant unboostedSquirtle = makeCombatant(7, 50, {153});
  BattleCombatant bulbasaurVsUnboosted = makeCombatant(1, 50, {45});
  const BattleTurnResult unboostedResult = stepBattle(unboostedSquirtle, bulbasaurVsUnboosted, 0, ZERO_RANDOM);
  EXPECT_TRUE(unboostedResult.opponent.acted);
}

TEST(PokemonBattle, WildOrTrainerOpponentsNeverGetABadgeBoost) {
  const BattleCombatant freshOpponent{};
  EXPECT_TRUE(freshOpponent.badgeBoostMask == 0);
}

TEST(PokemonBattle, StatusPreventsActionsWithoutSpendingPp) {
  for (const auto status : {Ailment::Sleep, Ailment::Freeze, Ailment::Paralysis}) {
    auto player = makeCombatant(7, 20, {55});
    auto foe = makeCombatant(4, 20, {52});
    player.status = status;
    player.statusTurns = 1;
    auto pp = player.moves[0].currentPp;
    auto turn = stepPlayerOnlyTurn(player, foe, 0, ZERO_RANDOM);
    EXPECT_EQ(turn.player.event, BattleLogEvent::StatusPreventedMove);
    EXPECT_EQ(player.moves[0].currentPp, pp);
    if (status == Ailment::Freeze) {
      stepOpponentOnlyTurn(player, foe, MAX_RANDOM);
      EXPECT_EQ(player.status, Ailment::None);
    }
  }
}

TEST(PokemonBattle, PoisonAndBurnCostOneSixteenthAtTurnEnd) {
  auto player = makeCombatant(7, 50, {150});
  auto foe = makeCombatant(4, 50, {150});
  player.status = Ailment::Poison;
  foe.status = Ailment::Burn;
  stepBattle(player, foe, 0, ZERO_RANDOM);
  EXPECT_EQ(player.currentHp, player.maxHp - player.maxHp / 16);
  EXPECT_EQ(foe.currentHp, foe.maxHp - foe.maxHp / 16);
}

TEST(PokemonBattle, BallSpecificRollsAndLowHpBonus) {
  struct Draws {
    uint32_t upper, second;
  };
  Draws draws{};
  RandomSource rng{&draws, [](void* context, uint32_t bound) -> uint32_t {
                     auto& d = *static_cast<Draws*>(context);
                     if (!d.upper) {
                       d.upper = bound;
                       return 1;
                     }
                     return d.second;
                   }};
  for (auto ball : {BallKind::Poke, BallKind::Great, BallKind::Ultra}) {
    auto wild = makeCombatant(1, 50, {33});
    draws = {0, 200};
    EXPECT_FALSE(attemptCatch(wild, ball, rng));
    EXPECT_EQ(draws.upper, ball == BallKind::Poke ? 256u : ball == BallKind::Great ? 201u : 151u);
    wild.currentHp = 1;
    draws.upper = 0;
    EXPECT_TRUE(attemptCatch(wild, ball, rng));
    wild.currentHp = wild.maxHp;
    wild.status = Ailment::Sleep;
    draws.upper = 0;
    EXPECT_TRUE(attemptCatch(wild, ball, rng));
  }
}

TEST(PokemonBattle, UnderleveledOhkoEstimatesZeroAndAiSkipsIt) {
  auto player = makeCombatant(9, 50, {55});    // Blastoise Lv 50
  auto foe = makeCombatant(51, 40, {90, 33});  // Dugtrio Lv 40 with Fissure (90) and Tackle (33)
  foe.aiSkill = 3;
  EXPECT_EQ(estimateMoveDamage(foe, player, 0), 0U);
  EXPECT_GT(estimateMoveDamage(foe, player, 1), 0U);
  // MAX_RANDOM avoids the 5% AI mistake roll so scoring is deterministic.
  const auto turn = stepOpponentOnlyTurn(player, foe, MAX_RANDOM);
  EXPECT_EQ(turn.opponent.moveSlot, 1U);

  // Equal level remains eligible (scaled by OHKO's 30% accuracy).
  foe.level = 50;
  EXPECT_EQ(estimateMoveDamage(foe, player, 0), player.currentHp * 30U / 100U);
  const auto eligibleTurn = stepOpponentOnlyTurn(player, foe, MAX_RANDOM);
  EXPECT_EQ(eligibleTurn.opponent.moveSlot, 0U);
}
}  // namespace
