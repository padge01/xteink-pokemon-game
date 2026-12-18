#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonScreen.h"
namespace pokemon {
class PokemonBagActivity final : public PokemonScreen {
  Inventory items;
  int item = -1;
  int count() const override { return item < 0 ? items.size : state.party.count; }
  void back() override;
  void choose() override;
  void paint() override;

 public:
  PokemonBagActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s)
      : PokemonScreen("PokemonBag", r, input, u, s) {
    items.load(s.bag, true, false);
  }
};
}  // namespace pokemon
#endif
