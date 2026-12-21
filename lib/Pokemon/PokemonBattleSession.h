#pragma once
#include "PokemonState.h"

namespace pokemon {
enum class BattlePhase : uint8_t { Inactive, AwaitingAction, MustSwitch, Won, Lost, Caught, Fled };
struct BattleReward {
  uint8_t itemId = 0;
  uint8_t count = 0;
};
struct BattleGift {
  uint16_t speciesId = 0;
  uint8_t level = 0;
  bool joinedParty = false;
};
struct BattleStep {
  BattleTurnResult turn{};
  BattlePhase phase = BattlePhase::Inactive;
  bool accepted = false;
};

uint16_t victoryShare(uint8_t foeLevel, uint8_t fighterLevel, bool trainer, uint8_t participants);

// Borrow one validated state for this foreground session. The live battle IS the
// save snapshot. No second party, PC or RNG context is copied into the session.
class PokemonBattleSession {
 public:
  explicit PokemonBattleSession(PokemonState& state) : s(state), b(state.savedBattle) {}
  PokemonBattleSession(const PokemonBattleSession&) = delete;
  bool startWild(uint8_t queueSlot, const RandomSource& rng);
  bool startRoadTrainer(uint8_t queueSlot);
  bool startSilphCo();
  bool startLeague(uint8_t gymIndex);
  bool pause();
  bool resume();
  BattlePhase phase() const;
  const std::array<BattleReward, 3>& lastRewards() const { return lastRewards_; }
  BattleGift lastGift() const { return lastGift_; }
  BattleStep useMove(uint8_t slot, const RandomSource& rng);
  BattleStep switchPokemon(uint8_t partySlot, const RandomSource& rng);
  BattleStep useItem(BagItem item, uint8_t partySlot, const RandomSource& rng);
  BattleStep throwBall(BagItem ball, const RandomSource& rng);
  BattleStep run(const RandomSource& rng);

 private:
  PokemonState& s;
  SavedBattle& b;
  std::array<BattleReward, 3> lastRewards_{};
  BattleGift lastGift_{};
  bool active = false;
  bool available() const;
  uint8_t firstAble() const;
  void sendPlayer(uint8_t slot);
  void sendOpponent();
  void begin(BattleKind kind);
  void syncParty();
  void awardXp();
  BattleStep finish(BattlePhase result, const BattleTurnResult& turn = {}, const RandomSource* rng = nullptr);
  BattleStep afterTurn(const BattleTurnResult& turn, const RandomSource& rng);
};
}  // namespace pokemon
