#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)

#include "PokemonBattleTypes.h"
#include "PokemonLearnsets.generated.h"

namespace pokemon {

TableView<LearnsetEntry> learnsetFor(const uint16_t speciesId) {
  if (speciesId == 0 || speciesId > KANTO_SPECIES_COUNT) return {};
  const MoveListRef& ref = generated::SPECIES_LEARNSET[speciesId - 1U];
  return {generated::LEARN_ENTRIES + ref.offset, ref.count};
}

}  // namespace pokemon

#endif
