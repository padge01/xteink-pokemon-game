#pragma once

#include <array>
#include <cstdint>

#include "PokemonBattleTypes.h"

namespace pokemon {
constexpr uint8_t BATTLE_MOVE_SLOTS = 4;
static_assert(BATTLE_MOVE_SLOTS == GYM_MOVE_SLOTS, "GymTeamMember::moves must match BATTLE_MOVE_SLOTS");

constexpr uint8_t BADGE_BOOST_ATTACK = 1U << 0;
constexpr uint8_t BADGE_BOOST_DEFENSE = 1U << 1;
constexpr uint8_t BADGE_BOOST_SPEED = 1U << 2;
constexpr uint8_t BADGE_BOOST_SPECIAL = 1U << 3;

constexpr uint8_t STRUGGLE_MOVE_ID = 165;

constexpr uint8_t BIDE_MOVE_ID = 117;

constexpr uint8_t MIMIC_MOVE_ID = 102;

bool isPartialTrapMove(uint8_t moveId);

struct BattleMoveSlot {
  uint8_t moveId = 0;  // 0 = empty slot
  uint8_t currentPp = 0;
};

// Complete mutable state for one side, including multi-turn effects.
struct BattleCombatant {
  uint16_t speciesId = 0;
  uint8_t level = 1;
  uint16_t currentHp = 0;
  uint16_t maxHp = 0;
  Ailment status = Ailment::None;
  uint8_t statusTurns = 0;  // sleep/confusion countdown, engine-managed
  uint8_t toxicCounter = 0;
  std::array<BattleMoveSlot, BATTLE_MOVE_SLOTS> moves{};
  uint8_t aiSkill = 0;
  int8_t attackStage = 0;
  int8_t defenseStage = 0;
  int8_t specialStage = 0;
  int8_t speedStage = 0;
  int8_t accuracyStage = 0;
  int8_t evasionStage = 0;

  std::array<uint8_t, STAT_COUNT> iv{};
  std::array<uint8_t, STAT_COUNT> ev{};
  uint16_t lastPhysicalDamageTaken = 0;
  bool focusEnergy = false;
  bool mistActive = false;
  bool flinched = false;
  uint8_t forcedMoveId = 0;
  uint8_t forcedTurnsRemaining = 0;
  bool invulnerable = false;
  uint16_t bideDamageStored = 0;
  uint8_t bideTurnsRemaining = 0;
  bool seeded = false;
  bool reflectActive = false;
  bool lightScreenActive = false;
  uint8_t disabledMoveSlot = 0;
  uint8_t disableTurnsRemaining = 0;
  uint16_t substituteHp = 0;
  uint8_t lastMoveUsedAgainstMe = 0;
  bool mimicActive = false;
  uint8_t mimicSlot = 0;
  uint8_t mimicOriginalPp = 0;
  bool transformed = false;
  std::array<uint8_t, BATTLE_MOVE_SLOTS> originalPp{};
  uint16_t transformedFromSpeciesId = 0;
  uint8_t permanentPp(uint8_t slot) const {
    if (transformed) return originalPp[slot];
    return mimicActive && slot == mimicSlot ? mimicOriginalPp : moves[slot].currentPp;
  }
  uint16_t realSpeciesId() const {
    return transformed && transformedFromSpeciesId != 0 ? transformedFromSpeciesId : speciesId;
  }
  PokemonType conversionType1 = PokemonType::None;
  PokemonType conversionType2 = PokemonType::None;
  bool enraged = false;
  bool mustRecharge = false;
  uint8_t trappedTurnsRemaining = 0;
  uint8_t badgeBoostMask = 0;
};

enum class StatIndex : uint8_t {
  Hp = 0,
  Attack,
  Defense,
  Special,
  Speed,
};

enum class BattleOutcome : uint8_t {
  InProgress = 0,
  PlayerWon = 1,
  OpponentWon = 2,
};

enum class BattleLogEvent : uint8_t {
  None = 0,
  MoveMissed,
  MoveNoEffect,
  MoveHit,
  MoveSuperEffective,
  MoveNotVeryEffective,
  MoveHadNoPp,
  StatusPreventedMove,  // asleep, frozen, fully paralyzed
  ConfusionSelfHit,
  InflictedStatus,
  StatusCured,   // woke up / thawed / snapped out of confusion
  StatusDamage,  // poison/burn tick
  Fainted,
  StatRaised,        // a stat-changing move successfully raised a stage
  StatLowered,       // a stat-changing move successfully lowered a stage
  StatChangeFailed,  // the target stat was already at +6/-6 - no further change possible
  StatsReset,        // Haze - both sides' stat stages, non-volatile status

  OneHitKo,      // Fissure/Horn Drill/Guillotine connected - instant faint
  MoveFailed,    // Counter with nothing to reflect this turn ("But it failed!")
  Flinched,      // hit by a flinch-inducing move last turn (Stomp, Bite, ...) - this turn's action is skipped
  ChargingMove,  // a two-turn move's charge turn (Fly, Dig, Solar Beam, ...) or Bide bracing - no effect yet
  Seeded,        // Leech Seed took hold
  BuffApplied,   // Reflect/Light Screen/Mist/Focus Energy went up
  ForcedSwitch,
  MoveDisabled,       // Disable took hold on one of the target's moves
  SubstituteUp,       // Substitute was created
  Transformed,        // Transform copied the opponent's form
  MimicCopied,        // Mimic copied one of the opponent's moves into a slot
  ConversionApplied,  // Conversion copied the opponent's type
  MustRecharge,       // Hyper Beam's recharge turn - no action taken
  Trapped,            // immobilized by an opponent's Wrap/Bind/Fire Spin/Clamp - no action taken
  NothingHappened,    // a pure-flavor status move with no ailment/effect (Splash, ...) - "But nothing happened!"
  Teleported,

};

enum class StatKind : uint8_t {
  Attack = 0,
  Defense,
  Special,
  Speed,
  Accuracy,
  Evasion,
};

struct StatChangeEffect {
  StatKind stat = StatKind::Attack;
  int8_t stages = 0;
  bool targetsSelf = true;
};

const StatChangeEffect* statChangeForMove(uint8_t moveId);

uint16_t estimateMoveDamage(const BattleCombatant& attacker, const BattleCombatant& defender, uint8_t moveSlot);

uint16_t bestExpectedDamage(const BattleCombatant& attacker, const BattleCombatant& defender);

uint16_t applyStatStage(uint16_t baseValue, int8_t stage);

uint32_t applyAccuracyEvasionStage(uint32_t baseValue, int8_t stage);

void resetBattleStages(BattleCombatant& combatant);

struct BattleActionResult {
  bool acted = false;  // false if this side had already fainted or was skipped (opponent already won, etc.)
  BattleLogEvent event = BattleLogEvent::None;
  uint8_t moveSlot = 0;
  bool critical = false;
  uint8_t hitCount = 0;
  bool recoilApplied = false;
  bool drainApplied = false;
  bool statDropApplied = false;
  StatKind statDropStat = StatKind::Attack;
  uint8_t redirectedMoveId = 0;
  uint16_t playerHpAfter = 0;
  uint16_t opponentHpAfter = 0;
};

struct BattleTurnResult {
  BattleActionResult player{};
  BattleActionResult opponent{};
  BattleOutcome outcome = BattleOutcome::InProgress;
  bool playerFirst = true;
};

uint16_t battleMaxHp(uint8_t baseHp, uint8_t level, uint8_t iv = 0, uint8_t ev = 0);
uint16_t battleWorkingStat(uint8_t baseStat, uint8_t level, uint8_t iv = 0, uint8_t ev = 0);

void rollIvSet(const RandomSource& random, std::array<uint8_t, STAT_COUNT>& output);

void defaultMovesetForLevel(uint16_t speciesId, uint8_t level, std::array<uint8_t, BATTLE_MOVE_SLOTS>& moveIds,
                            std::array<uint8_t, BATTLE_MOVE_SLOTS>& pp);

// Passing BATTLE_MOVE_SLOTS selects Struggle. The session validates ordinary choices.
BattleTurnResult stepBattle(BattleCombatant& player, BattleCombatant& opponent, uint8_t playerMoveSlot,
                            const RandomSource& random, bool wildEncounter = false);

BattleTurnResult stepOpponentOnlyTurn(BattleCombatant& player, BattleCombatant& opponent, const RandomSource& random);

BattleTurnResult stepPlayerOnlyTurn(BattleCombatant& player, BattleCombatant& opponent, uint8_t playerMoveSlot,
                                    const RandomSource& random);

enum class BallKind : uint8_t {
  Poke = 0,
  Great = 1,
  Ultra = 2,
  Master = 3,
};

bool attemptCatch(const BattleCombatant& wild, BallKind ball, const RandomSource& random);

bool attemptRun(const BattleCombatant& player, const BattleCombatant& opponent, uint8_t attemptCount,
                const RandomSource& random);

uint32_t battleVictoryXp(uint8_t opponentLevel, uint8_t playerLevel);

}  // namespace pokemon
