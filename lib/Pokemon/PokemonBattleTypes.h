#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "PokemonSpecies.h"

namespace pokemon {

constexpr uint8_t MOVE_COUNT = 165;
constexpr uint8_t ITEM_COUNT = 95;
constexpr uint8_t MAX_GYM_TEAM_SIZE = 6;
constexpr uint8_t GYM_MOVE_SLOTS = 4;

enum class MoveCategory : uint8_t {
  Physical = 0,
  Special = 1,
  Status = 2,
};

enum class Ailment : uint8_t {
  None = 0,
  Paralysis = 1,
  Sleep = 2,
  Freeze = 3,
  Burn = 4,
  Poison = 5,
  Confusion = 6,
  All = 7,  // Full Heal / Full Restore: cures whichever ailment is active
};

struct MoveData {
  uint8_t moveId;
  const char* name;
  PokemonType type;
  uint8_t power;
  uint8_t accuracy;
  uint8_t pp;
  MoveCategory category;
  Ailment ailment;
  uint8_t ailmentChance;
};

// One Special stat serves both offense and defense in Generation I.
constexpr std::size_t STAT_COUNT = 5;

struct BaseStats {
  uint8_t hp;
  uint8_t attack;
  uint8_t defense;
  uint8_t special;
  uint8_t speed;
  // Optional simplified EV yields, separate from the five base stats.
  uint8_t evHp;
  uint8_t evAttack;
  uint8_t evDefense;
  uint8_t evSpecial;
  uint8_t evSpeed;
};

struct LearnsetEntry {
  uint8_t level;
  uint8_t moveId;
};

struct MoveListRef {
  uint16_t offset;
  uint8_t count;
};

enum class ItemCategory : uint8_t {
  Stone = 0,  // ids 1-6, pinned to match EvolutionItem exactly
  Ball = 1,
  Medicine = 2,
  StatusCure = 3,
  Candy = 4,
  PPRestore = 5,
  Machine = 6,  // TM/HM
  PpUp = 7,
  BattleBoost = 8,
  Vitamin = 9,
};

struct ItemData {
  uint8_t itemId;
  const char* name;
  ItemCategory category;
  uint8_t effectValue;
  Ailment curesAilment;
  uint8_t teachesMoveId;  // Machine category only, else 0
  uint8_t dropWeight;
};

struct GymTeamMember {
  uint16_t speciesId;
  uint8_t level;
  // Explicit trainer moves, zero-padded.
  std::array<uint8_t, GYM_MOVE_SLOTS> moves{};
};

struct GymData {
  const char* leaderName;
  const char* badgeName;  // empty for Elite Four entries
  PokemonType specialty;
  uint8_t teamOffset;
  uint8_t teamCount;
};

const MoveData* moveData(uint8_t moveId);
const BaseStats* baseStatsFor(uint16_t speciesId);
TableView<LearnsetEntry> learnsetFor(uint16_t speciesId);
const ItemData* itemData(uint8_t itemId);
const GymData* gymData(uint8_t gymIndex);

enum class GymProgress : uint8_t {
  Locked,
  Available,
  Defeated,
};

GymProgress gymProgressFor(uint16_t battleProgress, uint8_t gymIndex);
TableView<GymTeamMember> gymTeamFor(uint8_t gymIndex);

// Team slots are zero-based. Invalid indices return zero. After Blue, all teams use rematch levels.
uint8_t gymTeamLevel(uint8_t gymIndex, uint8_t slot, uint16_t battleProgress);
// Apply gymTeamLevel after substituting Blue's last member according to the starter.
GymTeamMember championFinalSlotFor(uint16_t starterSpeciesId);

}  // namespace pokemon
