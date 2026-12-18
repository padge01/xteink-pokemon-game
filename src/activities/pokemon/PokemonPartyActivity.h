#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonScreen.h"
namespace pokemon {
class PokemonPartyActivity final : public PokemonScreen {
  enum class View { List, Actions, Summary, Learn } view = View::List;
  enum class Action { Summary, Lead, Learn, Evolve, Deposit };
  Action actions[4]{};
  int slot = 0, options = 0;
  int count() const override;
  void back() override;
  void details();
  void stats(const PokemonRecord& p);
  const char* label(Action action) const;
  void choose() override;
  void paint() override;

 public:
  PokemonPartyActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s)
      : PokemonScreen("PokemonParty", r, input, u, s) {}
};
}  // namespace pokemon
#endif
