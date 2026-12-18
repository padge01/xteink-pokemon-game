#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)

#include "PokemonBattle.h"

#include <algorithm>
#include <cmath>

#include "PokemonTypeChart.h"

namespace pokemon {
namespace {
constexpr uint8_t PARALYSIS_FAIL_CHANCE_PERCENT = 25;

constexpr uint8_t CONFUSION_SELF_HIT_CHANCE_PERCENT = 50;
constexpr uint8_t STATUS_DAMAGE_FRACTION = 16;
constexpr uint8_t DAMAGE_RANDOM_MIN_PERCENT = 85;
constexpr uint8_t STAB_BONUS_PERCENT = 150;

bool rollBelow(const RandomSource& random, const uint32_t upperExclusive, uint32_t& output) {
  if (random.below == nullptr || upperExclusive == 0) return false;
  const uint32_t candidate = random.below(random.context, upperExclusive);
  if (candidate >= upperExclusive) return false;
  output = candidate;
  return true;
}

bool rollPercentChance(const RandomSource& random, const uint8_t chancePercent) {
  if (chancePercent == 0) return false;
  if (chancePercent >= 100) return true;
  uint32_t roll = 0;
  if (!rollBelow(random, 100, roll)) return false;
  return roll < chancePercent;
}

uint16_t clampToUint16(const uint32_t value) { return static_cast<uint16_t>(std::min<uint32_t>(value, UINT16_MAX)); }

bool isHighCritRatioMove(const uint8_t moveId) { return moveId == 2 || moveId == 75 || moveId == 152 || moveId == 163; }

bool rollCriticalHit(const uint8_t baseSpeed, const bool highCritRatio, const RandomSource& random) {
  const uint32_t threshold = std::min<uint32_t>(static_cast<uint32_t>(baseSpeed) * (highCritRatio ? 8U : 1U), 511U);
  uint32_t roll = 0;
  if (!rollBelow(random, 512U, roll)) return false;
  return roll < threshold;
}

constexpr uint8_t HAZE_MOVE_ID = 114;

struct StatChangeTableEntry {
  uint8_t moveId;
  StatChangeEffect effect;
};
constexpr StatChangeTableEntry STAT_CHANGE_TABLE[] = {
    {14, {StatKind::Attack, 2, true}},       // Swords Dance
    {28, {StatKind::Accuracy, -1, false}},   // Sand Attack
    {39, {StatKind::Defense, -1, false}},    // Tail Whip
    {43, {StatKind::Defense, -1, false}},    // Leer
    {45, {StatKind::Attack, -1, false}},     // Growl
    {74, {StatKind::Special, 1, true}},      // Growth
    {81, {StatKind::Speed, -1, false}},      // String Shot
    {96, {StatKind::Attack, 1, true}},       // Meditate
    {97, {StatKind::Speed, 2, true}},        // Agility
    {103, {StatKind::Defense, -2, false}},   // Screech
    {104, {StatKind::Evasion, 1, true}},     // Double Team
    {106, {StatKind::Defense, 1, true}},     // Harden
    {107, {StatKind::Evasion, 1, true}},     // Minimize
    {108, {StatKind::Accuracy, -1, false}},  // Smokescreen
    {110, {StatKind::Defense, 1, true}},     // Withdraw
    {111, {StatKind::Defense, 1, true}},     // Defense Curl
    {112, {StatKind::Defense, 2, true}},     // Barrier
    {133, {StatKind::Special, 2, true}},     // Amnesia
    {134, {StatKind::Accuracy, -1, false}},  // Kinesis
    {148, {StatKind::Accuracy, -1, false}},  // Flash
    {151, {StatKind::Defense, 2, true}},     // Acid Armor
    {159, {StatKind::Attack, 1, true}},      // Sharpen
};

struct RecoilTableEntry {
  uint8_t moveId;
  uint8_t recoilNumerator;
  uint8_t recoilDenominator;
};
constexpr RecoilTableEntry RECOIL_TABLE[] = {
    {36, 1, 4},                // Take Down
    {38, 1, 4},                // Double-Edge
    {66, 1, 4},                // Submission
    {STRUGGLE_MOVE_ID, 1, 2},  // Struggle
};

const RecoilTableEntry* recoilEntryForMove(const uint8_t moveId) {
  for (const RecoilTableEntry& entry : RECOIL_TABLE) {
    if (entry.moveId == moveId) return &entry;
  }
  return nullptr;
}

struct MultiHitTableEntry {
  uint8_t moveId;
  uint8_t fixedHits;  // 0 = roll via rollMultiHitCount()
};
constexpr MultiHitTableEntry MULTI_HIT_TABLE[] = {
    {3, 0},    // Double Slap
    {4, 0},    // Comet Punch
    {24, 2},   // Double Kick - always exactly 2 hits
    {31, 0},   // Fury Attack
    {41, 2},   // Twineedle - always exactly 2 hits
    {42, 0},   // Pin Missile
    {131, 0},  // Spike Cannon
    {140, 0},  // Barrage
    {154, 0},  // Fury Swipes
    {155, 2},  // Bonemerang - always exactly 2 hits
};

const MultiHitTableEntry* multiHitEntryForMove(const uint8_t moveId) {
  for (const MultiHitTableEntry& entry : MULTI_HIT_TABLE) {
    if (entry.moveId == moveId) return &entry;
  }
  return nullptr;
}

uint8_t rollMultiHitCount(const RandomSource& random) {
  uint32_t roll = 0;
  if (!rollBelow(random, 8U, roll)) return 2;
  if (roll < 3U) return 2;
  if (roll < 6U) return 3;
  if (roll < 7U) return 4;
  return 5;
}

enum class FixedDamageKind : uint8_t {
  Ohko,             // Fissure/Horn Drill/Guillotine - always faints on a hit
  LevelDamage,      // Seismic Toss/Night Shade - damage equals the user's level
  FlatDamage,       // Dragon Rage/Sonic Boom - a fixed amount regardless of level or stats
  Psywave,          // random damage from 1 up to 1.5x the user's level
  HalveDefenderHp,  // Super Fang - halves the target's current HP
  Counter,          // reflects 2x the last physical damage this user took, this same turn
};
struct FixedDamageTableEntry {
  uint8_t moveId;
  FixedDamageKind kind;
  uint16_t flatAmount;  // only meaningful for FlatDamage
};
constexpr FixedDamageTableEntry FIXED_DAMAGE_TABLE[] = {
    {12, FixedDamageKind::Ohko, 0},              // Guillotine
    {32, FixedDamageKind::Ohko, 0},              // Horn Drill
    {90, FixedDamageKind::Ohko, 0},              // Fissure
    {69, FixedDamageKind::LevelDamage, 0},       // Seismic Toss
    {101, FixedDamageKind::LevelDamage, 0},      // Night Shade
    {82, FixedDamageKind::FlatDamage, 40},       // Dragon Rage
    {49, FixedDamageKind::FlatDamage, 20},       // Sonic Boom
    {149, FixedDamageKind::Psywave, 0},          // Psywave
    {162, FixedDamageKind::HalveDefenderHp, 0},  // Super Fang
    {68, FixedDamageKind::Counter, 0},           // Counter
};

const FixedDamageTableEntry* fixedDamageEntryForMove(const uint8_t moveId) {
  for (const FixedDamageTableEntry& entry : FIXED_DAMAGE_TABLE) {
    if (entry.moveId == moveId) return &entry;
  }
  return nullptr;
}

bool canHitOhko(const BattleCombatant& attacker, const BattleCombatant& defender) {
  return attacker.level >= defender.level;
}

struct FlinchTableEntry {
  uint8_t moveId;
  uint8_t chancePercent;
};
constexpr FlinchTableEntry FLINCH_TABLE[] = {
    {23, 30},   // Stomp
    {27, 30},   // Rolling Kick
    {29, 30},   // Headbutt
    {44, 10},   // Bite
    {125, 10},  // Bone Club
    {158, 10},  // Hyper Fang
};

const FlinchTableEntry* flinchEntryForMove(const uint8_t moveId) {
  for (const FlinchTableEntry& entry : FLINCH_TABLE) {
    if (entry.moveId == moveId) return &entry;
  }
  return nullptr;
}

struct SecondaryStatDropEntry {
  uint8_t moveId;
  StatKind stat;
  uint8_t chancePercent;
};
constexpr SecondaryStatDropEntry SECONDARY_STAT_DROP_TABLE[] = {
    {51, StatKind::Defense, 10},  // Acid
    {61, StatKind::Speed, 10},    // Bubble Beam
    {62, StatKind::Attack, 10},   // Aurora Beam
    {94, StatKind::Special, 33},  // Psychic - a real Gen 1 quirk gives this one ~33%, not 10% like the other 5
    {132, StatKind::Speed, 10},   // Constrict
    {145, StatKind::Speed, 10},   // Bubble
};

const SecondaryStatDropEntry* secondaryStatDropEntryForMove(const uint8_t moveId) {
  for (const SecondaryStatDropEntry& entry : SECONDARY_STAT_DROP_TABLE) {
    if (entry.moveId == moveId) return &entry;
  }
  return nullptr;
}

bool isDrainMove(const uint8_t moveId) {
  return moveId == 71 ||   // Absorb
         moveId == 72 ||   // Mega Drain
         moveId == 138 ||  // Dream Eater
         moveId == 141;    // Leech Life
}

constexpr uint8_t DREAM_EATER_MOVE_ID = 138;

constexpr uint8_t HYPER_BEAM_MOVE_ID = 63;

constexpr uint8_t JUMP_KICK_MOVE_ID = 26;
constexpr uint8_t HI_JUMP_KICK_MOVE_ID = 136;
bool isCrashDamageMove(const uint8_t moveId) { return moveId == JUMP_KICK_MOVE_ID || moveId == HI_JUMP_KICK_MOVE_ID; }

void applyCrashDamageIfMissed(BattleCombatant& attacker, const uint8_t moveId, BattleActionResult& result) {
  if (!isCrashDamageMove(moveId)) return;
  constexpr uint16_t CRASH_DAMAGE = 1;
  attacker.currentHp = attacker.currentHp > CRASH_DAMAGE ? static_cast<uint16_t>(attacker.currentHp - CRASH_DAMAGE) : 0;
  result.recoilApplied = true;
}

constexpr uint8_t TOXIC_MOVE_ID = 92;

constexpr uint8_t TELEPORT_MOVE_ID = 100;

int8_t movePriority(const uint8_t moveId) {
  if (moveId == 98) return 1;   // Quick Attack
  if (moveId == 68) return -1;  // Counter
  return 0;
}

int8_t movePriorityForSlot(const BattleCombatant& combatant, const uint8_t slot) {
  if (slot >= BATTLE_MOVE_SLOTS) return 0;
  return movePriority(combatant.moves[slot].moveId);
}

uint16_t effectiveSpeed(const BattleCombatant& combatant) {
  const BaseStats* stats = baseStatsFor(combatant.speciesId);
  if (stats == nullptr) return 0;
  constexpr size_t speedIndex = static_cast<size_t>(StatIndex::Speed);
  uint16_t speed = applyStatStage(
      battleWorkingStat(stats->speed, combatant.level, combatant.iv[speedIndex], combatant.ev[speedIndex]),
      combatant.speedStage);
  if ((combatant.badgeBoostMask & BADGE_BOOST_SPEED) != 0) {
    speed = static_cast<uint16_t>(speed + speed / 8U);
  }

  if (combatant.status == Ailment::Paralysis) speed /= 4U;
  return speed;
}

constexpr uint8_t RAGE_MOVE_ID = 99;

bool isThrashMove(const uint8_t moveId) {
  return moveId == 37 ||  // Thrash
         moveId == 80;    // Petal Dance
}

constexpr uint8_t SELF_DESTRUCT_MOVE_ID = 120;
constexpr uint8_t EXPLOSION_MOVE_ID = 153;
bool isSelfDestructMove(const uint8_t moveId) { return moveId == SELF_DESTRUCT_MOVE_ID || moveId == EXPLOSION_MOVE_ID; }

struct TwoTurnTableEntry {
  uint8_t moveId;
  bool grantsInvulnerability;
};
constexpr TwoTurnTableEntry TWO_TURN_TABLE[] = {
    {13, false},   // Razor Wind
    {19, true},    // Fly
    {91, true},    // Dig
    {76, false},   // Solar Beam
    {130, false},  // Skull Bash
    {143, false},  // Sky Attack
};
const TwoTurnTableEntry* twoTurnEntryForMove(const uint8_t moveId) {
  for (const TwoTurnTableEntry& entry : TWO_TURN_TABLE) {
    if (entry.moveId == moveId) return &entry;
  }
  return nullptr;
}

bool isTrapMove(const uint8_t moveId) {
  return moveId == 20 ||  // Bind
         moveId == 35 ||  // Wrap
         moveId == 83 ||  // Fire Spin
         moveId == 128;   // Clamp
}

constexpr uint8_t LEECH_SEED_MOVE_ID = 73;
constexpr uint8_t REFLECT_MOVE_ID = 115;
constexpr uint8_t LIGHT_SCREEN_MOVE_ID = 113;
constexpr uint8_t MIST_MOVE_ID = 54;
constexpr uint8_t FOCUS_ENERGY_MOVE_ID = 116;
constexpr uint8_t RECOVER_MOVE_ID = 105;
constexpr uint8_t SOFT_BOILED_MOVE_ID = 135;
constexpr uint8_t REST_MOVE_ID = 156;

constexpr uint8_t WHIRLWIND_MOVE_ID = 18;
constexpr uint8_t ROAR_MOVE_ID = 46;
constexpr uint8_t DISABLE_MOVE_ID = 50;
constexpr uint8_t SUBSTITUTE_MOVE_ID = 164;

constexpr uint8_t METRONOME_MOVE_ID = 118;
constexpr uint8_t MIRROR_MOVE_MOVE_ID = 119;
constexpr uint8_t TRANSFORM_MOVE_ID = 144;
constexpr uint8_t CONVERSION_MOVE_ID = 160;

bool isMoveCopyingOrSpecialMove(const uint8_t moveId) {
  return moveId == MIMIC_MOVE_ID || moveId == METRONOME_MOVE_ID || moveId == MIRROR_MOVE_MOVE_ID ||
         moveId == TRANSFORM_MOVE_ID || moveId == CONVERSION_MOVE_ID || moveId == BIDE_MOVE_ID;
}

uint8_t pickRandomMetronomeMove(const RandomSource& random) {
  for (uint8_t attempt = 0; attempt < 20U; ++attempt) {
    uint32_t roll = 0;
    if (!rollBelow(random, MOVE_COUNT, roll)) return 0;
    const uint8_t candidate = static_cast<uint8_t>(roll + 1U);
    if (candidate == STRUGGLE_MOVE_ID || isMoveCopyingOrSpecialMove(candidate)) continue;
    return candidate;
  }
  return 0;
}

struct EffectiveTypes {
  PokemonType primary;
  PokemonType secondary;
};
EffectiveTypes effectiveTypesFor(const BattleCombatant& combatant, const SpeciesData& species) {
  if (combatant.conversionType1 != PokemonType::None) {
    return {combatant.conversionType1, combatant.conversionType2};
  }
  return {species.primaryType, species.secondaryType};
}

bool typeIsImmuneToAilment(const EffectiveTypes& types, const Ailment ailment) {
  const auto has = [&](const PokemonType t) { return types.primary == t || types.secondary == t; };
  if (ailment == Ailment::Burn) return has(PokemonType::Fire);
  if (ailment == Ailment::Poison) return has(PokemonType::Poison);
  if (ailment == Ailment::Freeze) return has(PokemonType::Ice);
  return false;
}

uint16_t applyDamageRespectingSubstitute(BattleCombatant& defender, const uint16_t damage) {
  if (defender.substituteHp > 0) {
    const uint16_t dealt = std::min(damage, defender.substituteHp);
    defender.substituteHp = static_cast<uint16_t>(defender.substituteHp - dealt);
    return dealt;
  }
  const uint16_t dealt = std::min(damage, defender.currentHp);
  defender.currentHp = static_cast<uint16_t>(defender.currentHp - dealt);
  return dealt;
}

void raiseAttackIfEnraged(BattleCombatant& target, const uint16_t damage) {
  if (!target.enraged || damage == 0) return;
  target.attackStage = std::clamp<int8_t>(static_cast<int8_t>(target.attackStage + 1), -6, 6);
}

int8_t& statStageRef(BattleCombatant& combatant, const StatKind stat) {
  switch (stat) {
    case StatKind::Attack:
      return combatant.attackStage;
    case StatKind::Defense:
      return combatant.defenseStage;
    case StatKind::Special:
      return combatant.specialStage;
    case StatKind::Speed:
      return combatant.speedStage;
    case StatKind::Accuracy:
      return combatant.accuracyStage;
    case StatKind::Evasion:
      return combatant.evasionStage;
  }
  return combatant.attackStage;  // unreachable - silences a missing-return warning
}

uint8_t rollStatusDuration(const RandomSource& random, const uint8_t minTurns, const uint8_t maxTurns) {
  uint32_t roll = 0;
  if (!rollBelow(random, static_cast<uint32_t>(maxTurns - minTurns + 1U), roll)) return minTurns;
  return static_cast<uint8_t>(minTurns + roll);
}

constexpr uint8_t CONFUSION_SELF_HIT_POWER = 40;

uint16_t computeDamage(const BattleCombatant& attacker, const BattleCombatant& defender, const MoveData& move,
                       uint8_t moveId, const RandomSource& random, bool critical);

bool statusPreventsAction(BattleCombatant& combatant, const RandomSource& random, BattleLogEvent& event) {
  switch (combatant.status) {
    case Ailment::Sleep:
      if (combatant.statusTurns > 0) {
        --combatant.statusTurns;
        event = BattleLogEvent::StatusPreventedMove;
        return true;
      }
      combatant.status = Ailment::None;
      event = BattleLogEvent::StatusCured;
      return false;
    case Ailment::Freeze:
      event = BattleLogEvent::StatusPreventedMove;
      return true;
    case Ailment::Paralysis:
      if (rollPercentChance(random, PARALYSIS_FAIL_CHANCE_PERCENT)) {
        event = BattleLogEvent::StatusPreventedMove;
        return true;
      }
      return false;
    case Ailment::Confusion:
      if (combatant.statusTurns > 0) --combatant.statusTurns;
      if (combatant.statusTurns == 0) {
        combatant.status = Ailment::None;
        event = BattleLogEvent::StatusCured;
        return false;
      }
      if (rollPercentChance(random, CONFUSION_SELF_HIT_CHANCE_PERCENT)) {
        MoveData confusionHit{};
        confusionHit.type = PokemonType::None;
        confusionHit.power = CONFUSION_SELF_HIT_POWER;
        confusionHit.category = MoveCategory::Physical;
        const uint16_t selfDamage = computeDamage(combatant, combatant, confusionHit, 0, random, false);

        combatant.currentHp =
            combatant.currentHp > selfDamage ? static_cast<uint16_t>(combatant.currentHp - selfDamage) : 0;
        event = BattleLogEvent::ConfusionSelfHit;
        return true;
      }
      return false;
    case Ailment::None:
    case Ailment::Burn:
    case Ailment::Poison:
    case Ailment::All:
      return false;
  }
  return false;
}

void applyEndOfTurnStatusDamage(BattleCombatant& combatant, BattleLogEvent& event) {
  if (combatant.currentHp == 0) return;
  if (combatant.status != Ailment::Poison && combatant.status != Ailment::Burn) return;
  uint16_t damage;
  if (combatant.status == Ailment::Poison && combatant.toxicCounter > 0) {
    damage =
        clampToUint16(std::max<uint32_t>(1U, static_cast<uint32_t>(combatant.maxHp) * combatant.toxicCounter / 16U));
    if (combatant.toxicCounter < UINT8_MAX) ++combatant.toxicCounter;
  } else {
    damage = clampToUint16(std::max<uint32_t>(1U, combatant.maxHp / STATUS_DAMAGE_FRACTION));
  }
  combatant.currentHp = combatant.currentHp > damage ? static_cast<uint16_t>(combatant.currentHp - damage) : 0;
  event = BattleLogEvent::StatusDamage;
}

void applyLeechSeedDamage(BattleCombatant& seededSide, BattleCombatant& otherSide, BattleLogEvent& event) {
  if (!seededSide.seeded || seededSide.currentHp == 0) return;
  const uint16_t drained =
      std::min(seededSide.currentHp, clampToUint16(std::max<uint32_t>(1U, seededSide.maxHp / STATUS_DAMAGE_FRACTION)));
  seededSide.currentHp = static_cast<uint16_t>(seededSide.currentHp - drained);
  if (otherSide.currentHp > 0) {
    otherSide.currentHp =
        clampToUint16(std::min<uint32_t>(otherSide.maxHp, static_cast<uint32_t>(otherSide.currentHp) + drained));
  }
  event = BattleLogEvent::Seeded;
}

uint16_t applyBadgeBoost(const uint16_t value, const uint8_t badgeBoostMask, const uint8_t bit) {
  if ((badgeBoostMask & bit) == 0) return value;
  return clampToUint16(static_cast<uint32_t>(value) + value / 8U);
}

uint16_t computeDamage(const BattleCombatant& attacker, const BattleCombatant& defender, const MoveData& move,
                       const uint8_t moveId, const RandomSource& random, const bool critical) {
  const SpeciesData* attackerSpecies = speciesData(attacker.speciesId);
  const SpeciesData* defenderSpecies = speciesData(defender.speciesId);
  const BaseStats* attackerStats = baseStatsFor(attacker.speciesId);
  const BaseStats* defenderStats = baseStatsFor(defender.speciesId);
  if (attackerSpecies == nullptr || defenderSpecies == nullptr || attackerStats == nullptr ||
      defenderStats == nullptr) {
    return 0;
  }

  const bool physical = move.category == MoveCategory::Physical;
  const uint8_t attackBase = physical ? attackerStats->attack : attackerStats->special;
  const uint8_t defenseBase = physical ? defenderStats->defense : defenderStats->special;
  const size_t attackStatIndex =
      physical ? static_cast<size_t>(StatIndex::Attack) : static_cast<size_t>(StatIndex::Special);
  const size_t defenseStatIndex =
      physical ? static_cast<size_t>(StatIndex::Defense) : static_cast<size_t>(StatIndex::Special);
  uint16_t attackWorking =
      battleWorkingStat(attackBase, attacker.level, attacker.iv[attackStatIndex], attacker.ev[attackStatIndex]);

  attackWorking =
      applyBadgeBoost(attackWorking, attacker.badgeBoostMask, physical ? BADGE_BOOST_ATTACK : BADGE_BOOST_SPECIAL);

  if (physical && attacker.status == Ailment::Burn) attackWorking = std::max<uint16_t>(1, attackWorking / 2U);
  uint16_t defenseWorking =
      battleWorkingStat(defenseBase, defender.level, defender.iv[defenseStatIndex], defender.ev[defenseStatIndex]);
  defenseWorking =
      applyBadgeBoost(defenseWorking, defender.badgeBoostMask, physical ? BADGE_BOOST_DEFENSE : BADGE_BOOST_SPECIAL);

  if (isSelfDestructMove(moveId)) defenseWorking = std::max<uint16_t>(1, defenseWorking / 2U);
  const uint16_t attackStaged = applyStatStage(attackWorking, physical ? attacker.attackStage : attacker.specialStage);
  const uint16_t defenseStaged =
      applyStatStage(defenseWorking, physical ? defender.defenseStage : defender.specialStage);

  // Critical hits double the level term and bypass stages and screens.
  const uint16_t attackStat = critical ? attackWorking : attackStaged;
  const uint16_t defenseStat = std::max<uint16_t>(1, critical ? defenseWorking : defenseStaged);
  const uint32_t level = critical ? 2U * attacker.level : attacker.level;
  uint32_t damage = ((2U * level / 5U + 2U) * move.power * attackStat) / (50U * defenseStat) + 2U;
  const EffectiveTypes attackerTypes = effectiveTypesFor(attacker, *attackerSpecies);
  const bool stab =
      move.type != PokemonType::None && (move.type == attackerTypes.primary || move.type == attackerTypes.secondary);
  if (stab) damage = damage * STAB_BONUS_PERCENT / 100U;

  const EffectiveTypes defenderTypes = effectiveTypesFor(defender, *defenderSpecies);
  const uint16_t effectivenessPercent =
      typeEffectivenessPercent(move.type, defenderTypes.primary, defenderTypes.secondary);
  damage = damage * effectivenessPercent / 100U;
  if (effectivenessPercent == 0) return 0;

  if (!critical) {
    if (physical && defender.reflectActive) damage /= 2U;
    if (!physical && defender.lightScreenActive) damage /= 2U;
  }
  uint32_t randomPercent = 100U;
  uint32_t roll = 0;
  if (rollBelow(random, 100U - DAMAGE_RANDOM_MIN_PERCENT + 1U, roll)) randomPercent = DAMAGE_RANDOM_MIN_PERCENT + roll;
  damage = std::max<uint32_t>(1U, damage * randomPercent / 100U);
  return clampToUint16(damage);
}

BattleLogEvent effectivenessEvent(const uint16_t effectivenessPercent) {
  if (effectivenessPercent == 0) return BattleLogEvent::MoveNoEffect;
  if (effectivenessPercent > 100) return BattleLogEvent::MoveSuperEffective;
  if (effectivenessPercent < 100) return BattleLogEvent::MoveNotVeryEffective;
  return BattleLogEvent::MoveHit;
}

void resolveGenericMoveEffect(BattleCombatant& attacker, BattleCombatant& defender, uint8_t moveId,
                              const MoveData* move, const RandomSource& random, bool allowMultiTurnLock,
                              uint8_t moveSlotOfMimicUser, BattleActionResult& result);

BattleActionResult resolveAction(BattleCombatant& attacker, BattleCombatant& defender, const uint8_t moveSlot,
                                 const RandomSource& random) {
  BattleActionResult result{};
  result.acted = true;
  result.moveSlot = moveSlot;

  if (attacker.mustRecharge) {
    attacker.mustRecharge = false;
    result.event = BattleLogEvent::MustRecharge;
    return result;
  }

  if (attacker.trappedTurnsRemaining > 0) {
    result.event = BattleLogEvent::Trapped;
    return result;
  }

  const bool forcedStruggle = moveSlot >= BATTLE_MOVE_SLOTS;
  BattleMoveSlot* slot = nullptr;
  uint8_t moveId = STRUGGLE_MOVE_ID;
  const TwoTurnTableEntry* twoTurn = nullptr;
  bool isContinuingBide = false;
  bool isReleasingTwoTurn = false;
  bool isContinuingTrap = false;
  bool isContinuingThrash = false;
  if (!forcedStruggle) {
    slot = &attacker.moves[moveSlot];
    if (slot->moveId == 0) {
      result.event = BattleLogEvent::MoveHadNoPp;
      return result;
    }
    moveId = slot->moveId;

    isContinuingBide = moveId == BIDE_MOVE_ID && attacker.bideTurnsRemaining > 0;
    twoTurn = twoTurnEntryForMove(moveId);
    isReleasingTwoTurn = twoTurn != nullptr && attacker.forcedMoveId == moveId;
    isContinuingTrap = isTrapMove(moveId) && attacker.forcedMoveId == moveId;
    isContinuingThrash = isThrashMove(moveId) && attacker.forcedMoveId == moveId;
    const bool isContinuation = isContinuingBide || isReleasingTwoTurn || isContinuingTrap || isContinuingThrash;
    if (slot->currentPp == 0 && !isContinuation) {
      result.event = BattleLogEvent::MoveHadNoPp;
      return result;
    }
  }

  if (attacker.flinched) {
    attacker.flinched = false;
    result.event = BattleLogEvent::Flinched;
    return result;
  }

  if (statusPreventsAction(attacker, random, result.event)) return result;

  const MoveData* move = moveData(moveId);
  if (move == nullptr) {
    result.event = BattleLogEvent::MoveHadNoPp;
    return result;
  }

  if (!isContinuingBide && !isReleasingTwoTurn && !isContinuingTrap && !isContinuingThrash && slot != nullptr) {
    --slot->currentPp;
  }

  if (moveId == BIDE_MOVE_ID) {
    if (attacker.bideTurnsRemaining == 0) {
      attacker.bideDamageStored = 0;
      attacker.bideTurnsRemaining = 2;
    }

    --attacker.bideTurnsRemaining;
    if (attacker.bideTurnsRemaining > 0) {
      result.event = BattleLogEvent::ChargingMove;
      return result;
    }
    const uint16_t bideDamage = clampToUint16(static_cast<uint32_t>(attacker.bideDamageStored) * 2U);
    applyDamageRespectingSubstitute(defender, bideDamage);

    raiseAttackIfEnraged(defender, bideDamage);
    result.event = bideDamage > 0 ? BattleLogEvent::MoveHit : BattleLogEvent::MoveNoEffect;
    return result;
  }

  if (twoTurn != nullptr && attacker.forcedMoveId != moveId) {
    attacker.forcedMoveId = moveId;
    attacker.forcedTurnsRemaining = 1;
    attacker.invulnerable = twoTurn->grantsInvulnerability;
    result.event = BattleLogEvent::ChargingMove;
    return result;
  }
  if (isReleasingTwoTurn) {
    attacker.forcedMoveId = 0;
    attacker.forcedTurnsRemaining = 0;
    attacker.invulnerable = false;
  }

  if (isSelfDestructMove(moveId)) attacker.currentHp = 0;

  resolveGenericMoveEffect(attacker, defender, moveId, move, random, /*allowMultiTurnLock=*/true,
                           forcedStruggle ? BATTLE_MOVE_SLOTS : moveSlot, result);
  return result;
}

void resolveGenericMoveEffect(BattleCombatant& attacker, BattleCombatant& defender, const uint8_t moveId,
                              const MoveData* move, const RandomSource& random, const bool allowMultiTurnLock,
                              const uint8_t moveSlotOfMimicUser, BattleActionResult& result) {
  defender.lastMoveUsedAgainstMe = moveId;

  attacker.enraged = moveId == RAGE_MOVE_ID;

  const bool isContinuingTrap = isTrapMove(moveId) && attacker.forcedMoveId == moveId;
  const bool isContinuingThrash = isThrashMove(moveId) && attacker.forcedMoveId == moveId;
  const FixedDamageTableEntry* fixedDamage = fixedDamageEntryForMove(moveId);
  const bool isOhko = fixedDamage != nullptr && fixedDamage->kind == FixedDamageKind::Ohko;

  if (defender.invulnerable) {
    result.event = BattleLogEvent::MoveMissed;
    applyCrashDamageIfMissed(attacker, moveId, result);
    return;
  }

  if (moveId == DREAM_EATER_MOVE_ID && defender.status != Ailment::Sleep) {
    result.event = BattleLogEvent::MoveFailed;
    return;
  }

  if (isContinuingTrap) {
  } else if (isOhko) {
    if (!canHitOhko(attacker, defender)) {
      result.event = BattleLogEvent::MoveMissed;
      return;
    }
    const int32_t hitChance = std::clamp<int32_t>(
        static_cast<int32_t>(move->accuracy) + (static_cast<int32_t>(attacker.level) - defender.level), 0, 100);
    uint32_t accuracyRoll = 0;
    if (rollBelow(random, 100U, accuracyRoll) && accuracyRoll >= static_cast<uint32_t>(hitChance)) {
      result.event = BattleLogEvent::MoveMissed;
      return;
    }
  } else if (move->accuracy != 0) {
    const int8_t combinedStage = std::clamp<int8_t>(attacker.accuracyStage - defender.evasionStage, -6, 6);
    const uint32_t effectiveAccuracy = applyAccuracyEvasionStage(move->accuracy, combinedStage);
    uint32_t accuracyRoll = 0;
    if (rollBelow(random, 100U, accuracyRoll) && accuracyRoll >= effectiveAccuracy) {
      result.event = BattleLogEvent::MoveMissed;

      applyCrashDamageIfMissed(attacker, moveId, result);
      return;
    }
  }

  result.event = BattleLogEvent::MoveHit;

  const SpeciesData* defenderSpecies = speciesData(defender.speciesId);

  EffectiveTypes defenderTypes{PokemonType::None, PokemonType::None};
  uint16_t effectivenessPercent = 100;
  if (defenderSpecies != nullptr) {
    defenderTypes = effectiveTypesFor(defender, *defenderSpecies);
    effectivenessPercent = typeEffectivenessPercent(move->type, defenderTypes.primary, defenderTypes.secondary);
  }

  // A hit breaking a substitute still cannot apply secondary effects.
  const bool defenderHadSubstituteAtStart = defender.substituteHp > 0;

  if (move->category != MoveCategory::Status) {
    const BaseStats* attackerStats = baseStatsFor(attacker.speciesId);

    if (fixedDamage != nullptr) {
      bool noEffect = effectivenessPercent == 0;
      uint32_t damage = 0;
      if (!noEffect) {
        switch (fixedDamage->kind) {
          case FixedDamageKind::Ohko:
            damage = defender.currentHp;
            result.event = BattleLogEvent::OneHitKo;
            break;
          case FixedDamageKind::LevelDamage:
            damage = attacker.level;
            break;
          case FixedDamageKind::FlatDamage:
            damage = fixedDamage->flatAmount;
            break;
          case FixedDamageKind::Psywave: {
            const uint32_t upperExclusive = std::max<uint32_t>(1U, static_cast<uint32_t>(attacker.level) * 3U / 2U);
            uint32_t roll = 0;
            damage = (rollBelow(random, upperExclusive, roll) ? roll : 0) + 1U;
            break;
          }
          case FixedDamageKind::HalveDefenderHp:
            damage = std::max<uint32_t>(1U, defender.currentHp / 2U);
            break;
          case FixedDamageKind::Counter:
            if (attacker.lastPhysicalDamageTaken == 0) {
              noEffect = true;
              result.event = BattleLogEvent::MoveFailed;
            } else {
              damage = static_cast<uint32_t>(attacker.lastPhysicalDamageTaken) * 2U;
            }
            break;
        }
      }
      if (noEffect && result.event != BattleLogEvent::MoveFailed) result.event = BattleLogEvent::MoveNoEffect;
      const uint16_t dealtDamage = applyDamageRespectingSubstitute(defender, clampToUint16(damage));
      raiseAttackIfEnraged(defender, dealtDamage);
      if (move->category == MoveCategory::Physical && dealtDamage > 0) {
        defender.lastPhysicalDamageTaken = dealtDamage;
      }
    } else {
      const MultiHitTableEntry* multiHit = effectivenessPercent == 0 ? nullptr : multiHitEntryForMove(moveId);
      const uint8_t hitsToAttempt = multiHit == nullptr        ? 1
                                    : multiHit->fixedHits != 0 ? multiHit->fixedHits
                                                               : rollMultiHitCount(random);

      const bool defenderHadSubstitute = defenderHadSubstituteAtStart;
      bool anyCritical = false;
      uint8_t hitsLanded = 0;
      uint32_t totalDamage = 0;

      for (uint8_t hit = 0;
           hit < hitsToAttempt && defender.currentHp > 0 && !(defenderHadSubstitute && defender.substituteHp == 0);
           ++hit) {
        const bool critical =
            attackerStats != nullptr &&
            rollCriticalHit(attackerStats->speed, isHighCritRatioMove(moveId) || attacker.focusEnergy, random);
        const uint16_t rolledDamage = computeDamage(attacker, defender, *move, moveId, random, critical);
        const uint16_t damage = applyDamageRespectingSubstitute(defender, rolledDamage);
        raiseAttackIfEnraged(defender, damage);
        totalDamage += damage;

        if (defender.bideTurnsRemaining > 0) {
          defender.bideDamageStored = clampToUint16(static_cast<uint32_t>(defender.bideDamageStored) + damage);
        }
        if (critical) anyCritical = true;
        ++hitsLanded;
      }

      result.event = effectivenessEvent(effectivenessPercent);
      if (totalDamage == 0 && effectivenessPercent != 0) result.event = BattleLogEvent::MoveHit;

      result.critical = anyCritical && effectivenessPercent != 0;
      result.hitCount = multiHit != nullptr && effectivenessPercent != 0 ? hitsLanded : 0;
      if (move->category == MoveCategory::Physical && totalDamage > 0) {
        defender.lastPhysicalDamageTaken = clampToUint16(totalDamage);
      }

      if (const RecoilTableEntry* recoil = recoilEntryForMove(moveId); recoil != nullptr && totalDamage > 0) {
        const uint16_t recoilDamage =
            clampToUint16(std::max<uint32_t>(1U, totalDamage * recoil->recoilNumerator / recoil->recoilDenominator));
        attacker.currentHp =
            attacker.currentHp > recoilDamage ? static_cast<uint16_t>(attacker.currentHp - recoilDamage) : 0;
        result.recoilApplied = true;
      }

      if (isDrainMove(moveId) && totalDamage > 0) {
        const uint16_t healAmount = clampToUint16(std::max<uint32_t>(1U, totalDamage / 2U));
        attacker.currentHp =
            clampToUint16(std::min<uint32_t>(attacker.maxHp, static_cast<uint32_t>(attacker.currentHp) + healAmount));
        result.drainApplied = true;
      }

      if (const FlinchTableEntry* flinch = flinchEntryForMove(moveId);
          flinch != nullptr && effectivenessPercent != 0 && totalDamage > 0 && defender.currentHp > 0 &&
          !defenderHadSubstitute && rollPercentChance(random, flinch->chancePercent)) {
        defender.flinched = true;
      }

      if (const SecondaryStatDropEntry* statDrop = secondaryStatDropEntryForMove(moveId);
          statDrop != nullptr && effectivenessPercent != 0 && totalDamage > 0 && defender.currentHp > 0 &&
          !defenderHadSubstitute && !defender.mistActive && rollPercentChance(random, statDrop->chancePercent)) {
        int8_t& stage = statStageRef(defender, statDrop->stat);
        if (stage > -6) {
          --stage;
          result.statDropApplied = true;
          result.statDropStat = statDrop->stat;
        }
      }

      if (isTrapMove(moveId)) {
        if (allowMultiTurnLock && !isContinuingTrap && effectivenessPercent != 0 && totalDamage > 0 &&
            defender.currentHp > 0) {
          attacker.forcedMoveId = moveId;
          attacker.forcedTurnsRemaining = static_cast<uint8_t>(rollMultiHitCount(random) - 1U);

          if (!defenderHadSubstitute) {
            defender.trappedTurnsRemaining = static_cast<uint8_t>(attacker.forcedTurnsRemaining + 1U);
          }
        } else if (isContinuingTrap) {
          if (attacker.forcedTurnsRemaining > 0) --attacker.forcedTurnsRemaining;
          if (attacker.forcedTurnsRemaining == 0 || defender.currentHp == 0) attacker.forcedMoveId = 0;
        }
      }

      if (isThrashMove(moveId)) {
        if (allowMultiTurnLock && !isContinuingThrash) {
          attacker.forcedMoveId = moveId;
          attacker.forcedTurnsRemaining = rollStatusDuration(random, 1, 2);
        } else if (isContinuingThrash) {
          if (attacker.forcedTurnsRemaining > 0) --attacker.forcedTurnsRemaining;
          if (attacker.forcedTurnsRemaining == 0) {
            attacker.forcedMoveId = 0;
            if (attacker.status == Ailment::None) {
              attacker.status = Ailment::Confusion;
              attacker.statusTurns = rollStatusDuration(random, 2, 4);
            }
          }
        }
      }
    }
  }

  if (moveId == HYPER_BEAM_MOVE_ID && defender.currentHp > 0) attacker.mustRecharge = true;

  if (moveId == HAZE_MOVE_ID) {
    resetBattleStages(attacker);
    resetBattleStages(defender);

    const auto clearHazeState = [](BattleCombatant& combatant) {
      combatant.status = Ailment::None;
      combatant.statusTurns = 0;
      combatant.toxicCounter = 0;
      combatant.reflectActive = false;
      combatant.lightScreenActive = false;
      combatant.mistActive = false;
      combatant.focusEnergy = false;
    };
    clearHazeState(attacker);
    clearHazeState(defender);
    result.event = BattleLogEvent::StatsReset;
  } else if (moveId == TELEPORT_MOVE_ID) {
    result.event = BattleLogEvent::Teleported;
  } else if (const StatChangeEffect* statEffect = statChangeForMove(moveId); statEffect != nullptr) {
    BattleCombatant& target = statEffect->targetsSelf ? attacker : defender;

    if (!statEffect->targetsSelf && statEffect->stages < 0 && (target.mistActive || target.substituteHp > 0)) {
      result.event = BattleLogEvent::StatChangeFailed;
    } else {
      int8_t& stage = statStageRef(target, statEffect->stat);
      const int8_t before = stage;
      stage = std::clamp<int8_t>(static_cast<int8_t>(stage + statEffect->stages), -6, 6);
      result.event = stage == before          ? BattleLogEvent::StatChangeFailed
                     : statEffect->stages > 0 ? BattleLogEvent::StatRaised
                                              : BattleLogEvent::StatLowered;
    }
  } else if (moveId == REFLECT_MOVE_ID || moveId == LIGHT_SCREEN_MOVE_ID) {
    bool& active = moveId == REFLECT_MOVE_ID ? attacker.reflectActive : attacker.lightScreenActive;
    if (active) {
      result.event = BattleLogEvent::MoveNoEffect;
    } else {
      active = true;
      result.event = BattleLogEvent::BuffApplied;
    }
  } else if (moveId == MIST_MOVE_ID || moveId == FOCUS_ENERGY_MOVE_ID) {
    bool& active = moveId == MIST_MOVE_ID ? attacker.mistActive : attacker.focusEnergy;
    if (active) {
      result.event = BattleLogEvent::MoveNoEffect;
    } else {
      active = true;
      result.event = BattleLogEvent::BuffApplied;
    }
  } else if (moveId == RECOVER_MOVE_ID || moveId == SOFT_BOILED_MOVE_ID) {
    if (attacker.currentHp >= attacker.maxHp) {
      result.event = BattleLogEvent::MoveFailed;  // still spends the turn and the PP, like the real games
    } else {
      const uint16_t healAmount = clampToUint16(std::max<uint32_t>(1U, attacker.maxHp / 2U));
      attacker.currentHp =
          clampToUint16(std::min<uint32_t>(attacker.maxHp, static_cast<uint32_t>(attacker.currentHp) + healAmount));
      result.drainApplied = true;  // reuses the "It regained health!" clause
    }
  } else if (moveId == REST_MOVE_ID) {
    if (attacker.currentHp >= attacker.maxHp) {
      result.event = BattleLogEvent::MoveFailed;  // same as Recover: the turn and PP are spent, no sleep
    } else {
      attacker.currentHp = attacker.maxHp;
      attacker.status = Ailment::Sleep;
      attacker.toxicCounter = 0;

      attacker.statusTurns = 2;
      result.event = BattleLogEvent::InflictedStatus;
      result.drainApplied = true;
    }
  } else if (moveId == LEECH_SEED_MOVE_ID) {
    const SpeciesData* defenderSpecies = speciesData(defender.speciesId);
    bool isGrassType = false;
    if (defenderSpecies != nullptr) {
      const EffectiveTypes defenderTypes = effectiveTypesFor(defender, *defenderSpecies);
      isGrassType = defenderTypes.primary == PokemonType::Grass || defenderTypes.secondary == PokemonType::Grass;
    }
    if (isGrassType || defender.seeded || defender.substituteHp > 0) {
      result.event = BattleLogEvent::MoveNoEffect;
    } else {
      defender.seeded = true;
      result.event = BattleLogEvent::Seeded;
    }
  } else if (moveId == WHIRLWIND_MOVE_ID || moveId == ROAR_MOVE_ID) {
    result.event = BattleLogEvent::ForcedSwitch;
  } else if (moveId == DISABLE_MOVE_ID) {
    uint8_t candidates[BATTLE_MOVE_SLOTS];
    uint8_t candidateCount = 0;
    for (uint8_t index = 0; index < BATTLE_MOVE_SLOTS; ++index) {
      if (defender.moves[index].moveId == 0 || defender.moves[index].currentPp == 0) continue;
      if (defender.disableTurnsRemaining > 0 && defender.disabledMoveSlot == index) continue;
      candidates[candidateCount++] = index;
    }
    if (candidateCount == 0) {
      result.event = BattleLogEvent::MoveNoEffect;
    } else {
      uint32_t pick = 0;
      if (!rollBelow(random, candidateCount, pick)) pick = 0;
      defender.disabledMoveSlot = candidates[pick];

      defender.disableTurnsRemaining = static_cast<uint8_t>(rollStatusDuration(random, 1, 7) + 1U);
      result.event = BattleLogEvent::MoveDisabled;
    }
  } else if (moveId == SUBSTITUTE_MOVE_ID) {
    const uint16_t cost = std::max<uint16_t>(1, static_cast<uint16_t>(attacker.maxHp / 4U));
    if (attacker.substituteHp > 0 || attacker.currentHp <= cost) {
      result.event = BattleLogEvent::MoveNoEffect;
    } else {
      attacker.currentHp = static_cast<uint16_t>(attacker.currentHp - cost);
      attacker.substituteHp = cost;
      result.event = BattleLogEvent::SubstituteUp;
    }
  } else if (moveId == MIMIC_MOVE_ID) {
    std::array<uint8_t, BATTLE_MOVE_SLOTS> candidates{};
    uint8_t candidateCount = 0;
    for (uint8_t index = 0; index < BATTLE_MOVE_SLOTS; ++index) {
      if (defender.moves[index].moveId == 0 || defender.moves[index].moveId == MIMIC_MOVE_ID) continue;
      candidates[candidateCount++] = defender.moves[index].moveId;
    }
    if (candidateCount == 0 || moveSlotOfMimicUser == BATTLE_MOVE_SLOTS) {
      result.event = BattleLogEvent::MoveNoEffect;
    } else {
      uint32_t pick = 0;
      if (!rollBelow(random, candidateCount, pick)) pick = 0;
      const uint8_t copiedMoveId = candidates[pick];
      const MoveData* copiedMove = moveData(copiedMoveId);
      const uint8_t copiedPp = copiedMove == nullptr ? 0 : std::min<uint8_t>(copiedMove->pp, 5U);
      attacker.mimicOriginalPp = attacker.moves[moveSlotOfMimicUser].currentPp;
      attacker.moves[moveSlotOfMimicUser].moveId = copiedMoveId;
      attacker.moves[moveSlotOfMimicUser].currentPp = copiedPp;
      attacker.mimicActive = true;
      attacker.mimicSlot = moveSlotOfMimicUser;
      result.event = BattleLogEvent::MimicCopied;
      result.redirectedMoveId = copiedMoveId;
    }
  } else if (moveId == TRANSFORM_MOVE_ID) {
    const SpeciesData* defenderSpecies = speciesData(defender.speciesId);
    if (attacker.transformed || defenderSpecies == nullptr) {
      result.event = BattleLogEvent::MoveFailed;
    } else {
      attacker.transformedFromSpeciesId = attacker.speciesId;
      attacker.speciesId = defender.speciesId;
      attacker.attackStage = defender.attackStage;
      attacker.defenseStage = defender.defenseStage;
      attacker.specialStage = defender.specialStage;
      attacker.speedStage = defender.speedStage;
      attacker.accuracyStage = defender.accuracyStage;
      attacker.evasionStage = defender.evasionStage;
      for (uint8_t index = 0; index < BATTLE_MOVE_SLOTS; ++index) {
        attacker.originalPp[index] = attacker.permanentPp(index);
        attacker.moves[index].moveId = defender.moves[index].moveId;
        const MoveData* copiedMove = moveData(defender.moves[index].moveId);
        attacker.moves[index].currentPp = copiedMove == nullptr ? 0 : std::min<uint8_t>(copiedMove->pp, 5U);
      }
      attacker.mimicActive = false;
      attacker.transformed = true;
      result.event = BattleLogEvent::Transformed;
    }
  } else if (moveId == CONVERSION_MOVE_ID) {
    const SpeciesData* defenderSpecies = speciesData(defender.speciesId);
    if (defenderSpecies == nullptr) {
      result.event = BattleLogEvent::MoveNoEffect;
    } else {
      const EffectiveTypes defenderTypes = effectiveTypesFor(defender, *defenderSpecies);
      attacker.conversionType1 = defenderTypes.primary;
      attacker.conversionType2 = defenderTypes.secondary;
      result.event = BattleLogEvent::ConversionApplied;
    }
  } else if (moveId == METRONOME_MOVE_ID) {
    const uint8_t pickedMoveId = pickRandomMetronomeMove(random);
    const MoveData* pickedMove = pickedMoveId == 0 ? nullptr : moveData(pickedMoveId);
    if (pickedMove == nullptr) {
      result.event = BattleLogEvent::MoveNoEffect;
    } else {
      result.redirectedMoveId = pickedMoveId;

      if (isSelfDestructMove(pickedMoveId)) attacker.currentHp = 0;
      resolveGenericMoveEffect(attacker, defender, pickedMoveId, pickedMove, random,
                               /*allowMultiTurnLock=*/false, moveSlotOfMimicUser, result);
    }
  } else if (moveId == MIRROR_MOVE_MOVE_ID) {
    const uint8_t mirroredMoveId = attacker.lastMoveUsedAgainstMe;
    const MoveData* mirroredMove =
        mirroredMoveId == 0 || isMoveCopyingOrSpecialMove(mirroredMoveId) ? nullptr : moveData(mirroredMoveId);
    if (mirroredMove == nullptr) {
      result.event = BattleLogEvent::MoveFailed;
    } else {
      result.redirectedMoveId = mirroredMoveId;
      if (isSelfDestructMove(mirroredMoveId)) attacker.currentHp = 0;
      resolveGenericMoveEffect(attacker, defender, mirroredMoveId, mirroredMove, random,
                               /*allowMultiTurnLock=*/false, moveSlotOfMimicUser, result);
    }
  } else if (move->category == MoveCategory::Status && move->ailment == Ailment::None) {
    result.event = BattleLogEvent::NothingHappened;
  }

  if (defender.status == Ailment::Freeze && move->type == PokemonType::Fire && move->power &&
      !defenderHadSubstituteAtStart) {
    defender.status = Ailment::None;
    return;
  }
  const uint8_t effectiveAilmentChance =
      (move->category == MoveCategory::Status && move->ailmentChance == 0) ? 100 : move->ailmentChance;
  if (move->ailment != Ailment::None && effectivenessPercent == 0) {
    result.event = BattleLogEvent::MoveNoEffect;
  } else if (move->ailment != Ailment::None && typeIsImmuneToAilment(defenderTypes, move->ailment)) {
    if (move->category == MoveCategory::Status) result.event = BattleLogEvent::MoveNoEffect;
  } else if (defender.status == Ailment::None && defender.currentHp > 0 && !defenderHadSubstituteAtStart &&
             move->ailment != Ailment::None && rollPercentChance(random, effectiveAilmentChance)) {
    defender.status = move->ailment;

    defender.toxicCounter = (moveId == TOXIC_MOVE_ID && move->ailment == Ailment::Poison) ? 1 : 0;
    if (move->ailment == Ailment::Sleep) {
      defender.statusTurns = rollStatusDuration(random, 1, 7);
    } else if (move->ailment == Ailment::Confusion) {
      defender.statusTurns = rollStatusDuration(random, 2, 4);
    } else {
      defender.statusTurns = 0;
    }
    if (result.event == BattleLogEvent::MoveHit) result.event = BattleLogEvent::InflictedStatus;
  }
}

uint32_t midpointBelow(void*, const uint32_t upperExclusive) { return upperExclusive / 2U; }
constexpr RandomSource MIDPOINT_RANDOM{nullptr, midpointBelow};

bool slotUsable(const BattleCombatant& combatant, const uint8_t slot) {
  const BattleMoveSlot& move = combatant.moves[slot];
  if (move.moveId == 0 || move.currentPp == 0) return false;
  return !(combatant.disableTurnsRemaining > 0 && combatant.disabledMoveSlot == slot);
}

uint16_t percentOf(const uint16_t value, const uint32_t percent) {
  return clampToUint16(static_cast<uint32_t>(value) * percent / 100U);
}

int8_t statStageOf(const BattleCombatant& combatant, const StatKind stat) {
  switch (stat) {
    case StatKind::Attack:
      return combatant.attackStage;
    case StatKind::Defense:
      return combatant.defenseStage;
    case StatKind::Special:
      return combatant.specialStage;
    case StatKind::Speed:
      return combatant.speedStage;
    case StatKind::Accuracy:
      return combatant.accuracyStage;
    case StatKind::Evasion:
      return combatant.evasionStage;
  }
  return 0;
}

uint16_t statusMoveValue(const BattleCombatant& self, const BattleCombatant& target, const MoveData& move,
                         const uint8_t moveId) {
  const uint16_t targetMax = std::max<uint16_t>(1, target.maxHp);
  const uint16_t selfMax = std::max<uint16_t>(1, self.maxHp);
  const uint32_t selfHpPercent = static_cast<uint32_t>(self.currentHp) * 100U / selfMax;
  const uint32_t targetHpPercent = static_cast<uint32_t>(target.currentHp) * 100U / targetMax;
  const uint32_t accuracy = move.accuracy == 0 ? 100U : move.accuracy;

  switch (moveId) {
    case RECOVER_MOVE_ID:
    case SOFT_BOILED_MOVE_ID:
      return selfHpPercent <= 50U ? percentOf(static_cast<uint16_t>(selfMax - self.currentHp), 120U) : 0;
    case REST_MOVE_ID:
      return selfHpPercent <= 35U && self.status != Ailment::Sleep ? static_cast<uint16_t>(selfMax - self.currentHp)
                                                                   : 0;
    case HAZE_MOVE_ID: {
      int score = 0;
      for (const StatKind stat : {StatKind::Attack, StatKind::Defense, StatKind::Special, StatKind::Speed,
                                  StatKind::Accuracy, StatKind::Evasion}) {
        score += std::max<int>(0, statStageOf(target, stat));  // the player's boosts it removes
        score += std::max<int>(0, -statStageOf(self, stat));   // and our own drops
      }
      return percentOf(targetMax, static_cast<uint32_t>(score) * 10U);
    }
    case LEECH_SEED_MOVE_ID: {
      const SpeciesData* species = speciesData(target.speciesId);
      const bool grass = species != nullptr &&
                         (species->primaryType == PokemonType::Grass || species->secondaryType == PokemonType::Grass);
      return target.seeded || grass || target.substituteHp > 0 ? 0 : percentOf(targetMax, 25U * accuracy / 100U);
    }
    case REFLECT_MOVE_ID:
      return self.reflectActive ? 0 : percentOf(targetMax, 15U);
    case LIGHT_SCREEN_MOVE_ID:
      return self.lightScreenActive ? 0 : percentOf(targetMax, 15U);
    case SUBSTITUTE_MOVE_ID:
      return self.substituteHp > 0 || selfHpPercent <= 40U ? 0 : percentOf(targetMax, 15U);
    case MIST_MOVE_ID:
      return self.mistActive ? 0 : percentOf(targetMax, 5U);
    case FOCUS_ENERGY_MOVE_ID:
      return self.focusEnergy ? 0 : percentOf(targetMax, 5U);
    case WHIRLWIND_MOVE_ID:
    case ROAR_MOVE_ID:
    case TELEPORT_MOVE_ID:
      return 0;  // nothing to send away or escape from in a trainer battle
    default:
      break;
  }

  if (move.ailment != Ailment::None && move.ailment != Ailment::All) {
    if (target.status != Ailment::None || target.substituteHp > 0) return 0;
    const SpeciesData* species = speciesData(target.speciesId);
    if (species != nullptr) {
      const EffectiveTypes types = effectiveTypesFor(target, *species);
      if (typeIsImmuneToAilment(types, move.ailment) ||
          typeEffectivenessPercent(move.type, types.primary, types.secondary) == 0) {
        return 0;
      }
    }
    uint32_t weight = 30U;
    if (move.ailment == Ailment::Sleep) weight = 60U;
    if (move.ailment == Ailment::Paralysis) weight = 40U;
    if (move.ailment == Ailment::Poison) weight = moveId == TOXIC_MOVE_ID ? 45U : 30U;
    return percentOf(targetMax, weight * accuracy / 100U * std::max<uint32_t>(targetHpPercent, 20U) / 100U);
  }

  if (const StatChangeEffect* change = statChangeForMove(moveId)) {
    const int8_t stage = statStageOf(change->targetsSelf ? self : target, change->stat);
    const int8_t room = change->stages > 0 ? static_cast<int8_t>(6 - stage) : static_cast<int8_t>(6 + stage);
    if (room <= 0 || (!change->targetsSelf && target.mistActive)) return 0;
    const int8_t applied = change->stages > 0 ? stage : static_cast<int8_t>(-stage);
    uint32_t weight = applied >= 2 ? 4U : 12U;
    if (selfHpPercent <= 40U) weight /= 3U;
    return percentOf(targetMax, weight * accuracy / 100U);
  }

  return percentOf(targetMax, 5U);
}

uint8_t chooseTrainerMoveSlot(const BattleCombatant& player, const BattleCombatant& opponent,
                              const RandomSource& random) {
  std::array<uint8_t, BATTLE_MOVE_SLOTS> usable{};
  uint8_t usableCount = 0;
  for (uint8_t index = 0; index < BATTLE_MOVE_SLOTS; ++index) {
    if (slotUsable(opponent, index)) usable[usableCount++] = index;
  }
  if (usableCount == 0) return BATTLE_MOVE_SLOTS;

  const uint32_t mistakePercent = opponent.aiSkill >= 3 ? 5U : opponent.aiSkill == 2 ? 15U : 30U;
  uint32_t mistakeRoll = 0;
  if (rollBelow(random, 100U, mistakeRoll) && mistakeRoll < mistakePercent) {
    uint32_t pick = 0;
    if (!rollBelow(random, usableCount, pick) || pick >= usableCount) pick = 0;
    return usable[pick];
  }

  std::array<uint32_t, BATTLE_MOVE_SLOTS> scores{};
  uint32_t bestScore = 0;
  for (uint8_t i = 0; i < usableCount; ++i) {
    const uint8_t slot = usable[i];
    const MoveData* move = moveData(opponent.moves[slot].moveId);
    if (move == nullptr) continue;
    uint32_t score = 0;
    const uint16_t damage = estimateMoveDamage(opponent, player, slot);
    if (damage > 0) {
      score = damage;

      if (damage * 100U / std::max<uint32_t>(1U, move->accuracy == 0 ? 100U : move->accuracy) >= player.currentHp) {
        score = 100000U + (move->accuracy == 0 ? 100U : move->accuracy);
      }
    } else if (move->power == 0 && fixedDamageEntryForMove(move->moveId) == nullptr) {
      score = statusMoveValue(opponent, player, *move, move->moveId);
    }
    scores[i] = score;
    bestScore = std::max(bestScore, score);
  }

  std::array<uint8_t, BATTLE_MOVE_SLOTS> best{};
  uint8_t bestCount = 0;
  for (uint8_t i = 0; i < usableCount; ++i) {
    if (scores[i] == bestScore) best[bestCount++] = usable[i];
  }
  uint32_t pick = 0;
  if (bestCount > 1 && (!rollBelow(random, bestCount, pick) || pick >= bestCount)) pick = 0;
  return best[pick];
}

}  // namespace

uint16_t estimateMoveDamage(const BattleCombatant& attacker, const BattleCombatant& defender, const uint8_t moveSlot) {
  if (moveSlot >= BATTLE_MOVE_SLOTS || !slotUsable(attacker, moveSlot)) return 0;
  const uint8_t moveId = attacker.moves[moveSlot].moveId;
  const MoveData* move = moveData(moveId);
  if (move == nullptr) return 0;
  const SpeciesData* defenderSpecies = speciesData(defender.speciesId);
  if (defenderSpecies == nullptr) return 0;
  const EffectiveTypes defenderTypes = effectiveTypesFor(defender, *defenderSpecies);
  const uint16_t effectiveness = typeEffectivenessPercent(move->type, defenderTypes.primary, defenderTypes.secondary);
  const uint32_t accuracy = move->accuracy == 0 ? 100U : move->accuracy;
  uint32_t damage = 0;
  if (const FixedDamageTableEntry* fixed = fixedDamageEntryForMove(moveId)) {
    if (effectiveness == 0) return 0;
    switch (fixed->kind) {
      case FixedDamageKind::Ohko:
        if (!canHitOhko(attacker, defender)) return 0;
        damage = defender.currentHp;
        break;
      case FixedDamageKind::LevelDamage:
      case FixedDamageKind::Psywave:
        damage = attacker.level;
        break;
      case FixedDamageKind::FlatDamage:
        damage = fixed->flatAmount;
        break;
      case FixedDamageKind::HalveDefenderHp:
        damage = std::max<uint32_t>(1U, defender.currentHp / 2U);
        break;
      case FixedDamageKind::Counter:
        return 0;  // depends on what the other side does this turn
    }
  } else {
    if (move->power == 0 || move->category == MoveCategory::Status) return 0;
    if (moveId == DREAM_EATER_MOVE_ID && defender.status != Ailment::Sleep) return 0;

    if (isSelfDestructMove(moveId) && static_cast<uint32_t>(attacker.currentHp) * 4U > attacker.maxHp) return 0;
    damage = computeDamage(attacker, defender, *move, moveId, MIDPOINT_RANDOM, false);
    if (const MultiHitTableEntry* multiHit = multiHitEntryForMove(moveId)) {
      damage *= multiHit->fixedHits != 0 ? multiHit->fixedHits : 3U;
    }
    if (twoTurnEntryForMove(moveId) != nullptr) damage /= 2U;     // charges for a turn first
    if (moveId == HYPER_BEAM_MOVE_ID) damage = damage * 3U / 4U;  // then has to recharge
  }
  return clampToUint16(damage * accuracy / 100U);
}

uint16_t bestExpectedDamage(const BattleCombatant& attacker, const BattleCombatant& defender) {
  uint16_t best = 0;
  for (uint8_t slot = 0; slot < BATTLE_MOVE_SLOTS; ++slot) {
    best = std::max(best, estimateMoveDamage(attacker, defender, slot));
  }
  return best;
}

namespace {
uint8_t chooseOpponentMoveSlot(const BattleCombatant& player, const BattleCombatant& opponent,
                               const RandomSource& random) {
  if (opponent.bideTurnsRemaining > 0) {
    for (uint8_t index = 0; index < BATTLE_MOVE_SLOTS; ++index) {
      if (opponent.moves[index].moveId == BIDE_MOVE_ID) return index;
    }
  }
  if (opponent.forcedMoveId != 0) {
    for (uint8_t index = 0; index < BATTLE_MOVE_SLOTS; ++index) {
      if (opponent.moves[index].moveId == opponent.forcedMoveId) return index;
    }
  }

  if (opponent.aiSkill > 0) return chooseTrainerMoveSlot(player, opponent, random);

  const SpeciesData* playerSpecies = speciesData(player.speciesId);
  std::array<uint8_t, BATTLE_MOVE_SLOTS> usable{};
  uint8_t usableCount = 0;
  uint16_t bestEffectiveness = 0;
  for (uint8_t index = 0; index < BATTLE_MOVE_SLOTS; ++index) {
    const BattleMoveSlot& slot = opponent.moves[index];
    if (slot.moveId == 0 || slot.currentPp == 0) continue;
    if (opponent.disableTurnsRemaining > 0 && opponent.disabledMoveSlot == index) continue;
    usable[usableCount++] = index;
    const MoveData* move = moveData(slot.moveId);
    if (move == nullptr || playerSpecies == nullptr) continue;
    const uint16_t effectiveness =
        typeEffectivenessPercent(move->type, playerSpecies->primaryType, playerSpecies->secondaryType);
    if (effectiveness > bestEffectiveness) bestEffectiveness = effectiveness;
  }

  if (usableCount == 0) return BATTLE_MOVE_SLOTS;
  uint32_t wildcardRoll = 0;
  const bool considerAnyUsable = rollBelow(random, 4U, wildcardRoll) && wildcardRoll == 0;
  std::array<uint8_t, BATTLE_MOVE_SLOTS> candidates{};
  uint8_t candidateCount = 0;
  for (uint8_t i = 0; i < usableCount; ++i) {
    const uint8_t index = usable[i];
    if (considerAnyUsable) {
      candidates[candidateCount++] = index;
      continue;
    }
    const MoveData* move = moveData(opponent.moves[index].moveId);
    const uint16_t effectiveness =
        move == nullptr || playerSpecies == nullptr
            ? 0
            : typeEffectivenessPercent(move->type, playerSpecies->primaryType, playerSpecies->secondaryType);
    if (effectiveness == bestEffectiveness) candidates[candidateCount++] = index;
  }
  if (candidateCount == 0) return usable[0];
  uint32_t pick = 0;
  if (!rollBelow(random, candidateCount, pick) || pick >= candidateCount) pick = 0;
  return candidates[pick];
}

void faintCombatant(BattleCombatant& combatant, BattleCombatant& other, BattleLogEvent& event) {
  combatant.status = Ailment::None;
  combatant.statusTurns = 0;
  combatant.toxicCounter = 0;
  event = BattleLogEvent::Fainted;

  if (combatant.forcedMoveId != 0 && isTrapMove(combatant.forcedMoveId)) {
    other.trappedTurnsRemaining = 0;
  }

  if (other.forcedMoveId != 0 && isTrapMove(other.forcedMoveId)) {
    other.forcedMoveId = 0;
    other.forcedTurnsRemaining = 0;
  }
}

void finishTurn(BattleCombatant& player, BattleCombatant& opponent, BattleTurnResult& result) {
  if (player.disableTurnsRemaining > 0) --player.disableTurnsRemaining;
  if (opponent.disableTurnsRemaining > 0) --opponent.disableTurnsRemaining;
  if (player.trappedTurnsRemaining > 0) --player.trappedTurnsRemaining;
  if (opponent.trappedTurnsRemaining > 0) --opponent.trappedTurnsRemaining;

  BattleLogEvent playerDotEvent = BattleLogEvent::None;
  BattleLogEvent opponentDotEvent = BattleLogEvent::None;
  applyEndOfTurnStatusDamage(player, playerDotEvent);
  applyEndOfTurnStatusDamage(opponent, opponentDotEvent);
  applyLeechSeedDamage(player, opponent, playerDotEvent);
  applyLeechSeedDamage(opponent, player, opponentDotEvent);

  const auto isControlFlowEvent = [](const BattleLogEvent event) {
    return event == BattleLogEvent::Teleported || event == BattleLogEvent::ForcedSwitch;
  };
  if (playerDotEvent != BattleLogEvent::None && !isControlFlowEvent(result.player.event)) {
    result.player.event = playerDotEvent;
  }
  if (opponentDotEvent != BattleLogEvent::None && !isControlFlowEvent(result.opponent.event)) {
    result.opponent.event = opponentDotEvent;
  }

  if (player.currentHp == 0 && opponent.currentHp == 0) {
    faintCombatant(player, opponent, result.player.event);
    faintCombatant(opponent, player, result.opponent.event);
    result.outcome = BattleOutcome::OpponentWon;
  } else if (player.currentHp == 0) {
    faintCombatant(player, opponent, result.player.event);
    result.outcome = BattleOutcome::OpponentWon;
  } else if (opponent.currentHp == 0) {
    faintCombatant(opponent, player, result.opponent.event);
    result.outcome = BattleOutcome::PlayerWon;
  }
}

}  // namespace

uint16_t battleMaxHp(const uint8_t baseHp, const uint8_t level, const uint8_t iv, const uint8_t ev) {
  const uint32_t effectiveBase = static_cast<uint32_t>(baseHp) + std::min<uint32_t>(iv, 15U);
  const uint32_t evBonus = std::min<uint32_t>(ev, 255U) / 4U;
  return static_cast<uint16_t>((2U * effectiveBase + evBonus) * level / 100U + level + 10U);
}

uint16_t battleWorkingStat(const uint8_t baseStat, const uint8_t level, const uint8_t iv, const uint8_t ev) {
  const uint32_t effectiveBase = static_cast<uint32_t>(baseStat) + std::min<uint32_t>(iv, 15U);
  const uint32_t evBonus = std::min<uint32_t>(ev, 255U) / 4U;
  return static_cast<uint16_t>((2U * effectiveBase + evBonus) * level / 100U + 5U);
}

void rollIvSet(const RandomSource& random, std::array<uint8_t, STAT_COUNT>& output) {
  for (uint8_t& iv : output) {
    uint32_t roll = 0;
    iv = rollBelow(random, 16U, roll) ? static_cast<uint8_t>(roll) : 0;
  }
}

uint16_t applyStatStage(const uint16_t baseValue, int8_t stage) {
  stage = std::clamp<int8_t>(stage, -6, 6);
  const uint32_t value = stage >= 0 ? static_cast<uint32_t>(baseValue) * (2U + static_cast<uint32_t>(stage)) / 2U
                                    : static_cast<uint32_t>(baseValue) * 2U / (2U + static_cast<uint32_t>(-stage));
  return clampToUint16(value);
}

uint32_t applyAccuracyEvasionStage(const uint32_t baseValue, int8_t stage) {
  stage = std::clamp<int8_t>(stage, -6, 6);
  return stage >= 0 ? baseValue * (3U + static_cast<uint32_t>(stage)) / 3U
                    : baseValue * 3U / (3U + static_cast<uint32_t>(-stage));
}

const StatChangeEffect* statChangeForMove(const uint8_t moveId) {
  for (const StatChangeTableEntry& entry : STAT_CHANGE_TABLE) {
    if (entry.moveId == moveId) return &entry.effect;
  }
  return nullptr;
}

bool isPartialTrapMove(const uint8_t moveId) { return isTrapMove(moveId); }

void resetBattleStages(BattleCombatant& combatant) {
  combatant.attackStage = 0;
  combatant.defenseStage = 0;
  combatant.specialStage = 0;
  combatant.speedStage = 0;
  combatant.accuracyStage = 0;
  combatant.evasionStage = 0;
}

void defaultMovesetForLevel(const uint16_t speciesId, const uint8_t level,
                            std::array<uint8_t, BATTLE_MOVE_SLOTS>& moveIds,
                            std::array<uint8_t, BATTLE_MOVE_SLOTS>& pp) {
  moveIds.fill(0);
  pp.fill(0);
  const auto learnset = learnsetFor(speciesId);
  size_t filled = 0;
  for (size_t index = learnset.size(); index-- > 0 && filled < BATTLE_MOVE_SLOTS;) {
    if (learnset[index].level > level) continue;
    moveIds[filled] = learnset[index].moveId;
    const MoveData* move = moveData(learnset[index].moveId);
    pp[filled] = move == nullptr ? 0 : move->pp;
    ++filled;
  }
}

namespace {
void noteHpAfter(BattleActionResult& action, const BattleCombatant& player, const BattleCombatant& opponent) {
  action.playerHpAfter = player.currentHp;
  action.opponentHpAfter = opponent.currentHp;
}

}  // namespace

BattleTurnResult stepBattle(BattleCombatant& player, BattleCombatant& opponent, const uint8_t playerMoveSlot,
                            const RandomSource& random, const bool wildEncounter) {
  BattleTurnResult result{};
  if (player.currentHp == 0 || opponent.currentHp == 0) {
    result.outcome = player.currentHp == 0 ? BattleOutcome::OpponentWon : BattleOutcome::PlayerWon;
    return result;
  }

  const uint16_t playerSpeed = effectiveSpeed(player);
  const uint16_t opponentSpeed = effectiveSpeed(opponent);

  const uint8_t opponentMoveSlot = chooseOpponentMoveSlot(player, opponent, random);
  const int8_t playerPriority = movePriorityForSlot(player, playerMoveSlot);
  const int8_t opponentPriority = movePriorityForSlot(opponent, opponentMoveSlot);
  bool playerFirst;
  if (playerPriority != opponentPriority) {
    playerFirst = playerPriority > opponentPriority;
  } else if (playerSpeed != opponentSpeed) {
    playerFirst = playerSpeed > opponentSpeed;
  } else {
    uint32_t coin = 0;
    playerFirst = !rollBelow(random, 2U, coin) || coin == 0;
  }
  result.playerFirst = playerFirst;

  player.lastPhysicalDamageTaken = 0;
  opponent.lastPhysicalDamageTaken = 0;
  player.flinched = false;
  opponent.flinched = false;

  if (playerFirst) {
    result.player = resolveAction(player, opponent, playerMoveSlot, random);
    noteHpAfter(result.player, player, opponent);

    if (player.currentHp == 0 && opponent.currentHp == 0) {
      faintCombatant(player, opponent, result.player.event);
      faintCombatant(opponent, player, result.opponent.event);
      result.outcome = BattleOutcome::PlayerWon;
      return result;
    }
    if (opponent.currentHp == 0) {
      faintCombatant(opponent, player, result.opponent.event);
      result.outcome = BattleOutcome::PlayerWon;
      return result;
    }
    if (player.currentHp == 0) {
      faintCombatant(player, opponent, result.player.event);
      result.outcome = BattleOutcome::OpponentWon;
      return result;
    }
    if (wildEncounter &&
        (result.player.event == BattleLogEvent::Teleported || result.player.event == BattleLogEvent::ForcedSwitch)) {
      return result;
    }
    result.opponent = resolveAction(opponent, player, opponentMoveSlot, random);
    noteHpAfter(result.opponent, player, opponent);

    if (player.currentHp == 0 && opponent.currentHp == 0) {
      faintCombatant(player, opponent, result.player.event);
      faintCombatant(opponent, player, result.opponent.event);
      result.outcome = BattleOutcome::OpponentWon;
      return result;
    }
    if (player.currentHp == 0) {
      faintCombatant(player, opponent, result.player.event);
      result.outcome = BattleOutcome::OpponentWon;
      return result;
    }
  } else {
    result.opponent = resolveAction(opponent, player, opponentMoveSlot, random);
    noteHpAfter(result.opponent, player, opponent);
    if (player.currentHp == 0 && opponent.currentHp == 0) {
      faintCombatant(player, opponent, result.player.event);
      faintCombatant(opponent, player, result.opponent.event);
      result.outcome = BattleOutcome::OpponentWon;
      return result;
    }
    if (player.currentHp == 0) {
      faintCombatant(player, opponent, result.player.event);
      result.outcome = BattleOutcome::OpponentWon;
      return result;
    }
    if (opponent.currentHp == 0) {
      faintCombatant(opponent, player, result.opponent.event);
      result.outcome = BattleOutcome::PlayerWon;
      return result;
    }
    if (wildEncounter &&
        (result.opponent.event == BattleLogEvent::Teleported || result.opponent.event == BattleLogEvent::ForcedSwitch))
      return result;
    result.player = resolveAction(player, opponent, playerMoveSlot, random);
    noteHpAfter(result.player, player, opponent);

    if (opponent.currentHp == 0 && player.currentHp == 0) {
      faintCombatant(opponent, player, result.opponent.event);
      faintCombatant(player, opponent, result.player.event);
      result.outcome = BattleOutcome::PlayerWon;
      return result;
    }
    if (opponent.currentHp == 0) {
      faintCombatant(opponent, player, result.opponent.event);
      result.outcome = BattleOutcome::PlayerWon;
      return result;
    }
  }

  finishTurn(player, opponent, result);
  return result;
}

BattleTurnResult stepOpponentOnlyTurn(BattleCombatant& player, BattleCombatant& opponent, const RandomSource& random) {
  BattleTurnResult result{};
  if (player.currentHp == 0 || opponent.currentHp == 0) {
    result.outcome = player.currentHp == 0 ? BattleOutcome::OpponentWon : BattleOutcome::PlayerWon;
    return result;
  }

  player.lastPhysicalDamageTaken = 0;
  opponent.lastPhysicalDamageTaken = 0;
  player.flinched = false;
  opponent.flinched = false;

  result.opponent = resolveAction(opponent, player, chooseOpponentMoveSlot(player, opponent, random), random);
  noteHpAfter(result.opponent, player, opponent);
  result.playerFirst = false;
  if (player.currentHp == 0) {
    faintCombatant(player, opponent, result.player.event);

    if (opponent.currentHp == 0) faintCombatant(opponent, player, result.opponent.event);
    result.outcome = BattleOutcome::OpponentWon;
    return result;
  }

  finishTurn(player, opponent, result);
  return result;
}

BattleTurnResult stepPlayerOnlyTurn(BattleCombatant& player, BattleCombatant& opponent, const uint8_t playerMoveSlot,
                                    const RandomSource& random) {
  BattleTurnResult result{};
  if (player.currentHp == 0 || opponent.currentHp == 0) {
    result.outcome = player.currentHp == 0 ? BattleOutcome::OpponentWon : BattleOutcome::PlayerWon;
    return result;
  }

  player.lastPhysicalDamageTaken = 0;
  opponent.lastPhysicalDamageTaken = 0;
  player.flinched = false;
  opponent.flinched = false;

  result.player = resolveAction(player, opponent, playerMoveSlot, random);
  noteHpAfter(result.player, player, opponent);
  if (opponent.currentHp == 0) {
    faintCombatant(opponent, player, result.opponent.event);
    if (player.currentHp == 0) faintCombatant(player, opponent, result.player.event);
    result.outcome = BattleOutcome::PlayerWon;
    return result;
  }

  finishTurn(player, opponent, result);
  return result;
}

bool attemptCatch(const BattleCombatant& wild, const BallKind ball, const RandomSource& random) {
  if (ball == BallKind::Master) return true;
  if (wild.currentHp == 0 || wild.maxHp == 0) return false;

  const SpeciesData* species = speciesData(wild.realSpeciesId());
  if (species == nullptr) return false;

  // The first draw tests species capture rate and status, the second tests remaining HP.
  const uint32_t r1UpperExclusive = ball == BallKind::Great ? 201U : ball == BallKind::Ultra ? 151U : 256U;
  uint32_t r1 = 0;
  if (!rollBelow(random, r1UpperExclusive, r1)) return false;
  uint32_t statusBonus = 0;
  if (wild.status == Ailment::Sleep || wild.status == Ailment::Freeze) {
    statusBonus = 25U;
  } else if (wild.status == Ailment::Paralysis || wild.status == Ailment::Poison || wild.status == Ailment::Burn) {
    statusBonus = 12U;
  }
  if (r1 < statusBonus) return true;  // R* would be negative - an automatic catch
  const uint32_t rStar = r1 - statusBonus;

  if (static_cast<uint32_t>(species->captureRate) < rStar) return false;

  const uint32_t ballDivisor = ball == BallKind::Great ? 8U : 12U;
  const uint32_t hpQuarter = std::max<uint32_t>(1U, static_cast<uint32_t>(wild.currentHp) / 4U);
  const uint32_t hpFactor =
      std::min<uint32_t>(255U, (static_cast<uint32_t>(wild.maxHp) * 255U / ballDivisor) / hpQuarter);
  uint32_t r2 = 0;
  if (!rollBelow(random, 256U, r2)) return false;
  return r2 <= hpFactor;
}

bool attemptRun(const BattleCombatant& player, const BattleCombatant& opponent, const uint8_t attemptCount,
                const RandomSource& random) {
  const uint16_t playerSpeed = effectiveSpeed(player);
  const uint16_t opponentSpeed = effectiveSpeed(opponent);
  const uint32_t divisor = std::max<uint32_t>(1U, static_cast<uint32_t>(opponentSpeed) / 4U);
  const uint32_t f = (static_cast<uint32_t>(playerSpeed) * 32U) / divisor + static_cast<uint32_t>(attemptCount) * 30U;
  if (f > 255U) return true;
  uint32_t roll = 0;
  if (!rollBelow(random, 256U, roll)) return false;
  return roll < f;
}

uint32_t battleVictoryXp(const uint8_t opponentLevel, const uint8_t playerLevel) {
  if (opponentLevel == 0) return 0;

  // Level adjustment uses ((2 * foe + 10) / (foe + player + 10)) ^ 2.5.
  const float opponent = static_cast<float>(opponentLevel);
  const float ratio = (2.0F * opponent + 10.0F) / (opponent + static_cast<float>(playerLevel) + 10.0F);
  const float xp = opponent * ratio * ratio * std::sqrt(ratio);
  return std::max<uint32_t>(1U, static_cast<uint32_t>(xp + 0.5F));
}

}  // namespace pokemon

#endif
