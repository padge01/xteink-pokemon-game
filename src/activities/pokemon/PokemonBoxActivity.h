#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonScreen.h"
namespace pokemon {
class PokemonBoxActivity final : public PokemonScreen {
  int box = -1;
  int count() const override { return box < 0 ? state.box.count : state.party.count; }
  void back() override;
  void choose() override;
  void paint() override;

 public:
  PokemonBoxActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s)
      : PokemonScreen("PokemonBox", r, input, u, s) {}
};
}  // namespace pokemon
#endif
