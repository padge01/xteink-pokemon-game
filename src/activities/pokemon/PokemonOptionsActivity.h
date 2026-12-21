#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonScreen.h"

namespace pokemon {
class PokemonOptionsActivity final : public PokemonScreen {
  bool sleepCard = false;
  bool onRoute = false;
  bool pickingSlot = false;
  uint8_t currentSlot = 0;
  SaveSlotSummary summaries[SAVE_SLOT_COUNT]{};
  void refreshSlots();
  int count() const override;
  void back() override;
  void choose() override;
  void paint() override;

 public:
  PokemonOptionsActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s)
      : PokemonScreen("PokemonOptions", r, input, u, s) {
    sleepCard = PokemonStore::sleepCardEnabled();
    onRoute = !kantoArea(s.map.area)->isTown;
    currentSlot = PokemonStore::activeSlot();
  }
};
}  // namespace pokemon
#endif
