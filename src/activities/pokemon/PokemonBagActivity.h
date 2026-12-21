#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include <PokemonTms.h>

#include "PokemonScreen.h"
namespace pokemon {
class PokemonBagActivity final : public PokemonScreen {
  enum class View { Bag, UseTarget, Evolved, TmList, TmParty, TmReplace } view = View::Bag;
  Inventory items;
  uint8_t unlockedTms[64]{};
  uint8_t unlockedTmTotal = 0;
  int item = -1;
  uint8_t selectedTmIdx = 0;
  uint8_t targetPartySlot = 0;
  char evolvedOldName[40]{};
  char learnedNotice[48]{};
  bool hasTmCase() const { return unlockedTmTotal > 0; }
  void reloadBag();
  int count() const override;
  int pageStep() const override;
  void back() override;
  void choose() override;
  void paint() override;

 public:
  PokemonBagActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s)
      : PokemonScreen("PokemonBag", r, input, u, s) {
    reloadBag();
  }
};
}  // namespace pokemon
#endif
