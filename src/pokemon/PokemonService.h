#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include <PokemonBattleSession.h>
#include <PokemonGame.h>
#include <PokemonTms.h>
#include <PokemonTracker.h>

#include <memory>
#include <optional>

#include "PokemonStore.h"

namespace pokemon {
class PokemonService {
 public:
  explicit PokemonService(uint32_t seed) : rngState_(seed) {}
  // All callers use the same wrapping millisecond clock.
  void onReaderEnter(uint32_t now);
  void onReaderPageTurn(uint32_t now);
  void onReaderPoll(uint32_t now);
  bool onReaderFlush(uint32_t now);
  bool onReaderExit(uint32_t now);
  bool onBeforeSleep(uint32_t now);

  const PokemonState* state();
  bool hasActiveSave();
  bool hasLegacySave();
  LegacySaveStatus inspectLegacySave(LegacySavePreview& preview);
  bool peekLegacySave(LegacySavePreview& preview);
  bool importLegacySave(uint32_t expectedSequence = 0);
  bool startNewGame(uint16_t starterSpeciesId, const char* nickname = nullptr);
  uint16_t pendingEventCount();
  uint32_t recentReadingMinutes() const { return recentMinutes_; }
  uint32_t recentReadingXp() const { return recentXp_; }
  void clearReadingRecap();
  bool dirty() const { return dirty_ || unapplied_; }
  bool flush();
  bool switchSlot(uint8_t slot);

  bool startWild(uint8_t slot);
  bool startRoadTrainer(uint8_t slot);
  bool startSilphCo();
  bool startLeague(uint8_t gym);
  BattlePhase battlePhase() const;
  const std::array<BattleReward, 3>& lastRewards() const;
  BattleGift lastGift() const;
  BattleStep useMove(uint8_t slot);
  BattleStep switchPokemon(uint8_t slot);
  BattleStep useItem(BagItem item, uint8_t slot);
  BattleStep throwBall(BagItem ball);
  BattleStep run();
  bool pauseBattle();
  bool resumeBattle();
  bool forfeitBattle();
  bool restInTown();
  GiftClaimResult claimTownGift();
  bool flyToArea(uint8_t area);
  bool toggleCamp();
  bool setLead(uint8_t slot);
  bool deposit(uint8_t slot);
  bool withdraw(uint8_t boxSlot);
  bool heal(BagItem item, uint8_t slot);
  bool swapPartyWithBox(uint8_t partySlot, uint8_t boxSlot);
  bool releaseFromBox(uint8_t boxSlot);
  bool evolvePokemon(uint8_t slot, EvolutionItem item = EvolutionItem::None);
  bool resolveMove(uint8_t slot, uint8_t replace);
  bool renamePokemon(uint8_t slot, const char* nickname);
  bool renameBoxPokemon(uint8_t boxSlot, const char* nickname);
  bool relearnMove(uint8_t slot, uint8_t moveId, uint8_t replaceSlot);
  bool teachTm(uint8_t slot, uint8_t tmIndex, uint8_t replaceSlot);
  bool dismissWildEncounter(uint8_t slot);
  bool dismissRoadTrainer(uint8_t slot);

 private:
  PokemonTracker tracker_;
  PokemonStore store_;
  std::unique_ptr<PokemonState> state_;
  std::optional<PokemonBattleSession> battle_;
  uint32_t rngState_;
  uint32_t unapplied_ = 0;
  uint32_t recentMinutes_ = 0;
  uint32_t recentXp_ = 0;
  uint32_t savedRecapMinutes_ = 0;
  bool dirty_ = false;
  bool importing_ = false;

  bool ensureLoaded();
  void credit(uint8_t minutes);
  RandomSource random();
  bool changed(bool accepted);
  BattleStep changed(const BattleStep& step);
};

PokemonService& pokemonService();
}  // namespace pokemon
#endif
