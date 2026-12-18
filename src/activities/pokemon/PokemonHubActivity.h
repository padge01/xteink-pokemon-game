#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "activities/Activity.h"
#include "components/pokemon/PokemonGbUi.h"
#include "pokemon/PokemonService.h"
class PokemonHubActivity final : public Activity {
  pokemon::PokemonGbUi ui;
  const pokemon::PokemonState* state = nullptr;
  const char* message = nullptr;
  static constexpr int menuRows = 7;
  bool sleepCard = false;
  bool retrySave = false;
  void openSelection();
  void saveError();
  GfxRenderer::Orientation previous = GfxRenderer::Portrait;
  int selection = 0;
  uint16_t card = 0;
  int specials() const;
  void nextCard(int step);
  void journey();
  void menu();

 public:
  PokemonHubActivity(GfxRenderer& r, MappedInputManager& input) : Activity("PokemonHub", r, input), ui(r, &input) {}
  void onEnter() override;
  void onExit() override;
  void render(RenderLock&&) override;
  void loop() override;
};
#endif
