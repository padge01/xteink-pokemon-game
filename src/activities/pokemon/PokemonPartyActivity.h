#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include <PokemonTms.h>

#include "PokemonScreen.h"
namespace pokemon {
class PokemonPartyActivity final : public PokemonScreen {
  enum class View {
    List,
    Actions,
    Summary,
    Learn,
    PickStone,
    Evolved,
    RelearnList,
    RelearnReplace,
    TmList,
    TmReplace
  } view = View::List;
  enum class Action { Summary, Lead, Learn, Evolve, TeachTm, Relearn, Rename, Deposit };
  Action actions[8]{};
  EvolutionItem evoItems[6]{};
  uint8_t relearnIds[16]{};
  uint8_t tmIds[64]{};
  char evolvedOldName[40]{};
  char learnedNotice[48]{};
  uint8_t evoItemCount = 0;
  uint8_t relearnCount = 0;
  uint8_t tmCountCompat = 0;
  uint8_t chosenMoveId = 0;
  uint8_t chosenTmIdx = 0;
  int slot = 0, options = 0;
  int count() const override;
  int pageStep() const override;
  void back() override;
  void openActions();
  void details();
  void triggerEvolve(EvolutionItem item);
  static const char* label(Action action);
  void choose() override;
  void paint() override;

 public:
  PokemonPartyActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s)
      : PokemonScreen("PokemonParty", r, input, u, s) {}
};
}  // namespace pokemon
#endif
