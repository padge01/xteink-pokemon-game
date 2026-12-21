#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)
#include "PokemonTms.h"

#include "PokemonTms.generated.h"

namespace pokemon {

uint8_t tmCount() { return generated::TM_COUNT; }

const TmData* tmData(uint8_t index) { return index < generated::TM_COUNT ? &generated::TMS[index] : nullptr; }

bool isTmUnlocked(uint8_t tmIndex, uint8_t battleProgress) {
  const auto* tm = tmData(tmIndex);
  return tm && battleProgress >= tm->unlockBadge;
}

bool canSpeciesLearnTm(uint16_t speciesId, uint8_t tmIndex) {
  if (speciesId < 1 || speciesId > KANTO_SPECIES_COUNT || tmIndex >= generated::TM_COUNT) return false;
  return (generated::SPECIES_TM_MASKS[speciesId - 1] & (uint64_t{1} << tmIndex)) != 0;
}

uint8_t unlockedTmCount(uint8_t battleProgress) {
  uint8_t count = 0;
  for (uint8_t i = 0; i < generated::TM_COUNT; ++i) {
    if (battleProgress >= generated::TMS[i].unlockBadge) ++count;
  }
  return count;
}

bool teachTm(PokemonState& state, uint8_t partySlot, uint8_t tmIndex, uint8_t replaceSlot) {
  if (state.savedBattle.kind != BattleKind::None || partySlot >= state.party.count ||
      replaceSlot >= BATTLE_MOVE_SLOTS) {
    return false;
  }
  const auto* tm = tmData(tmIndex);
  if (!tm || !isTmUnlocked(tmIndex, state.battleProgress)) return false;
  auto& p = state.party.members[partySlot];
  if (!canSpeciesLearnTm(p.speciesId, tmIndex)) return false;
  for (const auto& m : p.moves) {
    if (m.moveId == tm->moveId) return false;
  }
  const auto* move = moveData(tm->moveId);
  if (!move) return false;
  auto clearPending = [&]() {
    if (!p.pendingMoves) return;
    const auto list = learnsetFor(p.speciesId);
    for (size_t i = 0; i < list.size() && i < 16; ++i) {
      if (list[i].moveId == tm->moveId) p.pendingMoves &= static_cast<uint16_t>(~(1U << i));
    }
  };
  // Prefer an empty move slot automatically if one exists.
  for (auto& m : p.moves) {
    if (!m.moveId) {
      m = {tm->moveId, move->pp};
      clearPending();
      return true;
    }
  }
  p.moves[replaceSlot] = {tm->moveId, move->pp};
  clearPending();
  return true;
}

}  // namespace pokemon
#endif
