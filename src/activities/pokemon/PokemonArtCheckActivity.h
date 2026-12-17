#pragma once

#include <iterator>

#include "activities/Activity.h"
#include "components/pokemon/PokemonArt.h"

class PokemonArtCheckActivity final : public Activity {
 public:
  PokemonArtCheckActivity(GfxRenderer& renderer, MappedInputManager& input) : Activity("PokemonArt", renderer, input) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  bool drawGrid(Rect area);

  pokemon::PokemonArt art;
  static constexpr uint16_t species[] = {1, 4, 7, 25};
  FsFile heroes[std::size(species)];
  FsFile card;
  bool hasPack = false;
  bool showCard = false;
};
