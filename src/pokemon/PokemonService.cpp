#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonService.h"

#include <Logging.h>
#include <Memory.h>
#include <PokemonGame.h>

namespace pokemon {
RandomSource PokemonService::random() {
  // Full-period 32-bit LCG, including seed zero. Map the high product into [0, limit).
  return {&rngState_, [](void* context, uint32_t limit) -> uint32_t {
            auto& seed = *static_cast<uint32_t*>(context);
            seed = 1664525U * seed + 1013904223U;
            return (uint64_t(seed) * limit) >> 32;
          }};
}

bool PokemonService::ensureLoaded() {
  if (!state_) {
    // 9,820 bytes on C3. Allocate once, outside reader polling and page turns.
    auto candidate = makeUniqueNoThrow<PokemonState>();
    if (!candidate) {
      LOG_ERR("PKMN", "Cannot allocate %zu state bytes", sizeof(PokemonState));
      return false;
    }
    if (!store_.load(*candidate, rngState_)) return false;
    state_ = std::move(candidate);
    battle_.emplace(*state_);
  }
  if (unapplied_) credit(0);
  return !unapplied_;
}

void PokemonService::credit(uint8_t minutes) {
  if (minutes > UINT32_MAX - unapplied_) {
    LOG_ERR("PKMN", "Reading credit overflow");
    return;
  }
  unapplied_ += minutes;
  if (!unapplied_ || !state_) return;
  const bool active = state_->starterSpeciesId != 0;
  const uint32_t beforeReadingMinutes = state_->readingMinutes;
  if (!applyCreditedMinutes(*state_, unapplied_, random())) {
    LOG_ERR("PKMN", "Cannot apply reading credit");
    return;
  }
  if (active) {
    const uint32_t appliedMinutes = state_->readingMinutes - beforeReadingMinutes;
    const uint32_t gainedXp =
        (state_->readingMinutes / READING_MINUTES_PER_XP) - (beforeReadingMinutes / READING_MINUTES_PER_XP);
    recentMinutes_ = appliedMinutes > UINT32_MAX - recentMinutes_ ? UINT32_MAX : recentMinutes_ + appliedMinutes;
    recentXp_ = gainedXp > UINT32_MAX - recentXp_ ? UINT32_MAX : recentXp_ + gainedXp;
  }
  unapplied_ = 0;
  dirty_ = true;
}

void PokemonService::onReaderEnter(uint32_t now) {
  tracker_.beginSession(now);
  ensureLoaded();
}
void PokemonService::onReaderPageTurn(uint32_t now) { credit(tracker_.pageTurn(now)); }
void PokemonService::onReaderPoll(uint32_t now) { credit(tracker_.poll(now)); }
bool PokemonService::onReaderFlush(uint32_t now) {
  onReaderPoll(now);
  return flush();
}
bool PokemonService::onReaderExit(uint32_t now) {
  credit(tracker_.endSession(now));
  return flush();
}
bool PokemonService::onBeforeSleep(uint32_t now) { return onReaderExit(now); }

bool PokemonService::flush() {
  if (!dirty()) return true;
  if (!ensureLoaded() || !store_.save(*state_, rngState_)) return false;
  dirty_ = false;
  importing_ = false;
  return true;
}

bool PokemonService::switchSlot(uint8_t slot) {
  if (slot >= SAVE_SLOT_COUNT || battlePhase() != BattlePhase::Inactive) return false;
  if (dirty() && !flush()) return false;
  const uint8_t previous = PokemonStore::activeSlot();
  if (slot == previous && state_) return true;
  if (!PokemonStore::setActiveSlot(slot)) return false;
  auto candidate = makeUniqueNoThrow<PokemonState>();
  if (!candidate) {
    LOG_ERR("PKMN", "Cannot allocate %zu state bytes for slot switch", sizeof(PokemonState));
    PokemonStore::setActiveSlot(previous);
    return false;
  }
  uint32_t nextRng = rngState_;
  PokemonStore nextStore;
  if (!nextStore.load(*candidate, nextRng)) {
    PokemonStore::setActiveSlot(previous);
    return false;
  }
  store_ = nextStore;
  state_ = std::move(candidate);
  battle_.emplace(*state_);
  rngState_ = nextRng;
  unapplied_ = 0;
  recentMinutes_ = 0;
  recentXp_ = 0;
  dirty_ = false;
  importing_ = false;
  return true;
}

const PokemonState* PokemonService::state() { return ensureLoaded() ? state_.get() : nullptr; }
bool PokemonService::hasActiveSave() { return ensureLoaded() && state_->starterSpeciesId; }
bool PokemonService::hasLegacySave() {
  LegacySavePreview preview;
  return peekLegacySave(preview);
}
LegacySaveStatus PokemonService::inspectLegacySave(LegacySavePreview& preview) {
  if (!ensureLoaded()) return LegacySaveStatus::ReadError;
  if (state_->starterSpeciesId) return LegacySaveStatus::Absent;
  return store_.inspectLegacySave(preview);
}
bool PokemonService::peekLegacySave(LegacySavePreview& preview) {
  const auto status = inspectLegacySave(preview);
  return status == LegacySaveStatus::Ready || status == LegacySaveStatus::OlderSnapshotOnly;
}
bool PokemonService::importLegacySave(uint32_t expectedSequence) {
  if (importing_) return flush();
  if (!ensureLoaded() || state_->starterSpeciesId) return false;
  // Keep the live pre-starter bank intact if validation or conversion fails.
  auto rng = random();
  const auto bank = state_->bankedMinutes;
  if (!store_.importLegacySave(*state_, rng, expectedSequence)) return false;
  battle_.emplace(*state_);
  importing_ = dirty_ = true;
  unapplied_ = bank;
  return flush();
}
bool PokemonService::startNewGame(uint16_t starter, const char* nickname) {
  return ensureLoaded() && changed(pokemon::startNewGame(*state_, starter, random(), nickname)) && flush();
}

uint16_t PokemonService::pendingEventCount() {
  if (!hasActiveSave()) return 0;
  const auto& s = *state_;
  uint16_t count = s.wildCount + s.trainerCount;
  for (uint8_t i = 0; i < s.party.count; ++i) {
    const auto& p = s.party.members[i];
    for (auto bits = p.pendingMoves; bits; bits &= bits - 1) ++count;
    if (p.pendingMoves) continue;
    for (const auto& rule : evolutionsFor(p.speciesId)) {
      if (p.level >= rule.minimumLevel &&
          (rule.trigger == EvolutionTrigger::Level || s.bag.counts[static_cast<uint8_t>(rule.item)])) {
        ++count;
        break;
      }
    }
  }
  if (s.savedBattle.kind != BattleKind::None) return count ? count : 1;
  return count;
}
bool PokemonService::changed(bool accepted) {
  dirty_ |= accepted;
  return accepted;
}
BattleStep PokemonService::changed(BattleStep step) {
  changed(step.accepted);
  return step;
}
bool PokemonService::startWild(uint8_t slot) { return ensureLoaded() && changed(battle_->startWild(slot, random())); }
bool PokemonService::startRoadTrainer(uint8_t slot) {
  return ensureLoaded() && changed(battle_->startRoadTrainer(slot));
}
bool PokemonService::startLeague(uint8_t gym) { return ensureLoaded() && changed(battle_->startLeague(gym)); }
BattlePhase PokemonService::battlePhase() const { return battle_ ? battle_->phase() : BattlePhase::Inactive; }
const std::array<BattleReward, 3>& PokemonService::lastRewards() const {
  static constexpr std::array<BattleReward, 3> empty{};
  return battle_ ? battle_->lastRewards() : empty;
}
BattleStep PokemonService::useMove(uint8_t slot) {
  return battle_ ? changed(battle_->useMove(slot, random())) : BattleStep{};
}
BattleStep PokemonService::switchPokemon(uint8_t slot) {
  return battle_ ? changed(battle_->switchPokemon(slot, random())) : BattleStep{};
}
BattleStep PokemonService::useItem(BagItem item, uint8_t slot) {
  return battle_ ? changed(battle_->useItem(item, slot, random())) : BattleStep{};
}
BattleStep PokemonService::throwBall(BagItem ball) {
  return battle_ ? changed(battle_->throwBall(ball, random())) : BattleStep{};
}
BattleStep PokemonService::run() { return battle_ ? changed(battle_->run(random())) : BattleStep{}; }
bool PokemonService::pauseBattle() { return battle_ && battle_->pause() && flush(); }
bool PokemonService::resumeBattle() { return ensureLoaded() && battle_->resume(); }
bool PokemonService::forfeitBattle() {
  if (!ensureLoaded() || !changed(forfeitSavedBattle(*state_))) return false;
  battle_.emplace(*state_);
  return true;
}
bool PokemonService::restInTown() { return ensureLoaded() && changed(pokemon::restInTown(*state_)); }
bool PokemonService::flyToArea(uint8_t area) { return ensureLoaded() && changed(pokemon::flyToArea(*state_, area)); }
bool PokemonService::toggleCamp() { return ensureLoaded() && changed(pokemon::toggleCamp(*state_)); }
bool PokemonService::setLead(uint8_t slot) { return ensureLoaded() && changed(pokemon::setLead(*state_, slot)); }
bool PokemonService::deposit(uint8_t slot) { return ensureLoaded() && changed(pokemon::deposit(*state_, slot)); }
bool PokemonService::withdraw(uint8_t slot) { return ensureLoaded() && changed(pokemon::withdraw(*state_, slot)); }
bool PokemonService::heal(BagItem item, uint8_t slot) {
  return ensureLoaded() && changed(pokemon::heal(*state_, item, slot));
}
bool PokemonService::swapPartyWithBox(uint8_t slot, uint8_t box) {
  return ensureLoaded() && changed(pokemon::swapPartyWithBox(*state_, slot, box));
}
bool PokemonService::releaseFromBox(uint8_t slot) {
  return ensureLoaded() && changed(pokemon::releaseFromBox(*state_, slot));
}
bool PokemonService::evolvePokemon(uint8_t slot, EvolutionItem item) {
  return ensureLoaded() && changed(pokemon::evolvePokemon(*state_, slot, item));
}
bool PokemonService::resolveMove(uint8_t slot, uint8_t replace) {
  return ensureLoaded() && changed(pokemon::resolveMove(*state_, slot, replace));
}
bool PokemonService::dismissWildEncounter(uint8_t slot) {
  return ensureLoaded() && changed(pokemon::dismissWildEncounter(*state_, slot));
}
bool PokemonService::dismissRoadTrainer(uint8_t slot) {
  return ensureLoaded() && changed(pokemon::dismissRoadTrainer(*state_, slot));
}
}  // namespace pokemon
#endif
