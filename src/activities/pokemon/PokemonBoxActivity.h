#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonScreen.h"
namespace pokemon {
class PokemonBoxActivity final : public PokemonScreen {
  static constexpr int pageSize = 8;
  enum class View { List, Actions, Release, Swap } view = View::List;
  int box = 0;
  bool room() const { return state.party.count < PARTY_SIZE; }
  int count() const override;
  int pageStep() const override { return view == View::List ? pageSize : 1; }
  void move(int delta) override;
  void list();
  void show(View next) {
    view = next;
    selected = 0;
  }
  void back() override;
  void choose() override;
  void paint() override;

 public:
  PokemonBoxActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s)
      : PokemonScreen("PokemonBox", r, input, u, s) {}
};
}  // namespace pokemon
#endif
