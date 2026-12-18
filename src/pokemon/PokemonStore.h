#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include <PokemonLegacyImport.h>
#include <PokemonSaveCodec.h>

namespace pokemon {
// One writer per service. Load establishes the generation and inactive slot.
class PokemonStore {
 public:
  static bool sleepCardEnabled();
  static bool setSleepCardEnabled(bool enabled);
  bool load(PokemonState& state, uint32_t& rng);
  bool save(const PokemonState& state, uint32_t rng);
  LegacySaveStatus inspectLegacySave(LegacySavePreview& preview) const;
  bool peekLegacySave(LegacySavePreview& preview) const;
  bool importLegacySave(PokemonState& state, RandomSource& rng, uint32_t expectedSequence = 0) const;
  uint32_t generation() const { return slots_[active_].generation; }

 private:
  SaveHeader slots_[2]{};
  SaveHeader attempted_{};
  uint8_t active_ = 1;
  bool loaded_ = false;
};
}  // namespace pokemon
#endif
