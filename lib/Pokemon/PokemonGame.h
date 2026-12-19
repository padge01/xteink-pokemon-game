#pragma once
#include "PokemonState.h"

namespace pokemon {
constexpr uint8_t READING_MINUTES_PER_XP = 2;
constexpr uint8_t ENCOUNTER_CHECK_MINUTES = 10;
constexpr uint8_t TRAINER_CHECK_MINUTES = 30;
constexpr uint8_t SUPPLY_CHECK_MINUTES = 30;
constexpr uint8_t BAG_ITEM_LIMIT = 99;
constexpr uint32_t MAX_BANKED_MINUTES = 1000000U;
constexpr uint16_t xpRequired(uint8_t level) {
  const uint32_t n = level == 0 ? 0 : level - 1;
  return 10 * n + 3 * n * n / 4;
}
uint16_t recordMaxHp(const PokemonRecord& record);
void healParty(PokemonParty& party);
bool partyNeedsRest(const PokemonParty& party);
bool restInTown(PokemonState& state);
bool createRecord(PokemonRecord& record, uint16_t speciesId, uint8_t level, const RandomSource& random);
void grantXp(PokemonRecord& record, uint32_t xp);
void grantPartyXp(PokemonState& state, uint8_t slot, uint16_t xp);
uint8_t waitingMove(const PokemonRecord& record);
// Replace slot 0..3 or pass BATTLE_MOVE_SLOTS to skip.
bool resolveMove(PokemonState& state, uint8_t partySlot, uint8_t replaceSlot);
bool evolvePokemon(PokemonState& state, uint8_t partySlot, EvolutionItem item = EvolutionItem::None);
bool startNewGame(PokemonState& state, uint16_t starter, const RandomSource& random, const char* nickname = nullptr);
bool applyCreditedMinutes(PokemonState& state, uint32_t minutes, const RandomSource& random);
bool flyToArea(PokemonState& state, uint8_t area);
bool toggleCamp(PokemonState& state);
bool setLead(PokemonState& state, uint8_t slot);
bool deposit(PokemonState& state, uint8_t slot);
bool withdraw(PokemonState& state, uint8_t boxSlot);
// Stop at BAG_ITEM_LIMIT. Larger counts from an imported save are kept.
void addToBag(PokemonBag& bag, uint8_t itemId, uint8_t amount = 1);
// Battle callers pass the active fighter to synchronize its temporary status.
bool applyMedicine(PokemonState& state, BagItem item, uint8_t slot, BattleCombatant* active);
bool heal(PokemonState& state, BagItem item, uint8_t slot);
bool swapPartyWithBox(PokemonState& state, uint8_t partySlot, uint8_t boxSlot);
// Permanent. The species stays marked as seen and caught.
bool releaseFromBox(PokemonState& state, uint8_t boxSlot);
bool dismissWildEncounter(PokemonState& state, uint8_t slot);
bool dismissRoadTrainer(PokemonState& state, uint8_t slot);
bool forfeitSavedBattle(PokemonState& state);
}  // namespace pokemon
