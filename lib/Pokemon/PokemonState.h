#pragma once

#include <new>
#include <type_traits>

#include "PokemonBattle.h"
#include "PokemonKantoMap.h"

namespace pokemon {
constexpr uint8_t PARTY_SIZE = 6;
constexpr uint8_t BOX_SIZE = 240;
constexpr uint8_t WILD_CAPACITY = 4;
constexpr uint8_t TRAINER_CAPACITY = 2;

enum class Gender : uint8_t { Unknown, Male, Female, Genderless };
enum class BagItem : uint8_t {
  PokeBall = 7,
  GreatBall = 8,
  UltraBall = 9,
  MasterBall = 10,
  Potion = 11,
  SuperPotion = 12,
  HyperPotion = 13,
  Revive = 15,
  FullRestore = 17,
  FullHeal = 23
};

struct PokemonRecord {
  uint16_t speciesId = 0;
  uint16_t totalXp = 0;
  uint16_t hp = 0;
  uint8_t level = 0;
  Gender gender = Gender::Unknown;
  Ailment status = Ailment::None;
  uint8_t statusTurns = 0;
  std::array<uint8_t, STAT_COUNT> iv{};
  std::array<BattleMoveSlot, BATTLE_MOVE_SLOTS> moves{};
  // One bit per learnset entry. Resolve before evolving to another learnset.
  uint16_t pendingMoves = 0;
  char nickname[33]{};
};

struct PokemonParty {
  std::array<PokemonRecord, PARTY_SIZE> members{};
  uint8_t count = 0;
};
struct PokemonBox {
  std::array<PokemonRecord, BOX_SIZE> members{};
  uint8_t count = 0;
};
struct PokemonBag {
  // Direct CSV item IDs, including the EvolutionItem IDs.
  std::array<uint8_t, ITEM_COUNT + 1> counts{};
  uint8_t& operator[](BagItem item) { return counts[static_cast<uint8_t>(item)]; }
  const uint8_t& operator[](BagItem item) const { return counts[static_cast<uint8_t>(item)]; }
};
struct WildEncounter {
  uint16_t speciesId = 0;
  uint8_t level = 0;
  Gender gender = Gender::Unknown;
};
enum class TrainerClass : uint8_t {
  Youngster,
  BugCatcher,
  Hiker,
  Swimmer,
  Ace,
  Cooltrainer,
  Lass,
  RocketGrunt,
  SuperNerd,
  Pokemaniac,
  Channeler,
  Gambler,
  Beauty,
  Biker,
  Fisher,
  BirdKeeper,
  BlackBelt,
  Juggler
};
constexpr TrainerClass LAST_TRAINER_CLASS = TrainerClass::Juggler;
constexpr uint8_t SILPH_CO_TRAINER_ID = 63;
constexpr uint8_t REMATCH_TRAINER_ID = 0xFF;
struct RoadTrainer {
  uint32_t seed = 0;
  TrainerClass trainerClass = TrainerClass::Youngster;
  uint8_t level = 0;
  uint8_t trainerId = REMATCH_TRAINER_ID;
};
enum class BattleKind : uint8_t { None, Wild, Road, League };
struct SavedBattle {
  BattleCombatant player{}, opponent{};
  std::array<GymTeamMember, MAX_GYM_TEAM_SIZE> team{};
  BattleKind kind = BattleKind::None;
  Gender wildGender = Gender::Unknown;
  uint8_t gymIndex = 0;
  uint8_t playerSlot = 0, foeSlot = 0, foeCount = 0;
  uint8_t participants = 0;
  uint8_t runAttempts = 0;
  uint8_t trainerId = REMATCH_TRAINER_ID;
};

// Clear in place without materializing a ~220-byte SavedBattle temporary on the C3 stack.
inline void clearSavedBattle(SavedBattle& battle) { ::new (static_cast<void*>(&battle)) SavedBattle{}; }

// Caller-owned runtime model. Serialize fields explicitly, never dump struct padding.
struct PokemonState {
  PokemonParty party{};
  PokemonBox box{};
  PokemonBag bag{};
  PokedexBits seen{}, caught{};
  MapPosition map{};
  SavedBattle savedBattle{};
  std::array<WildEncounter, WILD_CAPACITY> wild{};
  std::array<RoadTrainer, TRAINER_CAPACITY> trainers{};
  uint64_t defeatedTrainers = 0;
  uint32_t bankedMinutes = 0;
  uint32_t readingMinutes = 0;
  uint16_t starterSpeciesId = 0;
  uint8_t battleProgress = 0, gauntletRound = 0;
  uint8_t wildCount = 0, trainerCount = 0;
  uint8_t wildMisses = 0, trainerMisses = 0, stoneMisses = 0;
};
static_assert(std::is_trivially_copyable_v<PokemonState> && std::is_aggregate_v<PokemonState>);
static_assert(sizeof(PokemonState) < 16384);
}  // namespace pokemon
