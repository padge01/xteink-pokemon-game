#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include <PokemonLegacyImport.h>
#include <PokemonSaveCodec.h>

namespace pokemon {
constexpr uint8_t SAVE_SLOT_COUNT = 3;

struct SaveSlotSummary {
  bool occupied = false;
  uint16_t leadSpeciesId = 0;
  uint8_t leadLevel = 0;
  uint8_t badges = 0;
  uint16_t caught = 0;
  uint32_t readingMinutes = 0;
};

// One writer per service. Load establishes the generation and inactive slot.
class PokemonStore {
 public:
  static bool sleepCardEnabled();
  static bool setSleepCardEnabled(bool enabled);
  static uint8_t activeSlot();
  static bool setActiveSlot(uint8_t slot);
  static bool peekSlot(uint8_t slot, SaveSlotSummary& out);
  static void loadRecap(uint8_t slot, uint32_t& minutes, uint32_t& xp);
  static void saveRecap(uint8_t slot, uint32_t minutes, uint32_t xp);
  static void clearRecap();
  bool load(PokemonState& state, uint32_t& rng);
  bool save(const PokemonState& state, uint32_t rng);
  LegacySaveStatus inspectLegacySave(LegacySavePreview& preview) const;
  bool peekLegacySave(LegacySavePreview& preview) const;
  bool importLegacySave(PokemonState& state, RandomSource& rng, uint32_t expectedSequence = 0) const;
  uint32_t generation() const { return slots_[active_].generation; }
  uint8_t slotIndex() const { return slotIndex_; }

 private:
  SaveHeader slots_[2]{};
  SaveHeader attempted_{};
  uint8_t slotIndex_ = 0;
  uint8_t active_ = 1;
  bool loaded_ = false;
};
}  // namespace pokemon
#endif
