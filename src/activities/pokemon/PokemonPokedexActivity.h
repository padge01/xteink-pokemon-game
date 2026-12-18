#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonScreen.h"
namespace pokemon {
class PokemonPokedexActivity final : public PokemonScreen {
  static constexpr int rows = 12;
  bool card = false;
  uint16_t species() const { return selected + 1; }
  int count() const override { return KANTO_SPECIES_COUNT; }
  int pageStep() const override { return card ? 1 : rows; }
  void move(int delta) override;
  void back() override;
  void choose() override;
  void caughtMark(int x, int y);
  void paint() override;

 public:
  PokemonPokedexActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s)
      : PokemonScreen("PokemonPokedex", r, input, u, s) {}
};
}  // namespace pokemon
#endif
