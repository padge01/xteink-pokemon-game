#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonScreen.h"
namespace pokemon {
class PokemonMapActivity final : public PokemonScreen {
  int count() const override { return kantoAreaCount(); }
  void move(int delta) override;
  void terrain();
  void choose() override;
  void paint() override;

 public:
  PokemonMapActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s)
      : PokemonScreen("PokemonMap", r, input, u, s) {
    selected = s.map.area;
  }
};
}  // namespace pokemon
#endif
