#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "activities/Activity.h"
#include "components/pokemon/PokemonGbUi.h"
#include "pokemon/PokemonService.h"

class PokemonHubActivity final : public Activity {
  enum class RowKind : uint8_t {
    Resume,
    Gym,
    Center,
    PcBox,
    Wild,
    Trainer,
    ToggleWalk,
    Divider,
    Map,
    Party,
    Pokedex,
    Bag,
    TrainerCard,
    Options,
  };

  pokemon::PokemonGbUi ui;
  const pokemon::PokemonState* state = nullptr;
  const char* message = nullptr;
  bool retrySave = false;
  bool confirmGym = false;
  int gymChoice = 0;
  int confirmGymIndex = 0;
  GfxRenderer::Orientation previous = GfxRenderer::Portrait;
  int selection = 0;

  int availableGymIndex() const;
  int buildRows(RowKind (&out)[12]) const;
  void openSelection();
  void startGymBattle(int gymIndex);
  void launchOpening();
  void saveError();
  void journey();
  void menu();
  void renderGymConfirm();

 public:
  PokemonHubActivity(GfxRenderer& r, MappedInputManager& input) : Activity("PokemonHub", r, input), ui(r, &input) {}
  void onEnter() override;
  void onExit() override;
  void render(RenderLock&&) override;
  void loop() override;
};
#endif
