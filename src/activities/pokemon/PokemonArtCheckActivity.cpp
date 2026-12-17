#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonArtCheckActivity.h"

#include <I18n.h>

#include <algorithm>

#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr int gap = 12;
}  // namespace

void PokemonArtCheckActivity::onEnter() {
  Activity::onEnter();
  // Each distinct path is opened once. Confirm can then redraw either view
  // without allocating new HAL file handles or buffering the images in RAM.
  hasPack = Storage.exists("/pokemon");
  if (hasPack) {
    for (size_t i = 0; i < std::size(heroes); ++i) {
      art.openSpecies(heroes[i], species[i], true);
    }
    art.openPokedex(card, 4, renderer.getScreenWidth() > renderer.getScreenHeight());
  }
  requestUpdate();
}

void PokemonArtCheckActivity::onExit() {
  card.close();
  for (auto& hero : heroes) hero.close();
  Activity::onExit();
}

void PokemonArtCheckActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
  } else if (hasPack && mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    RenderLock lock(*this);
    showCard = !showCard;
    requestUpdate();
  }
}

bool PokemonArtCheckActivity::drawGrid(Rect area) {
  const char* const names[] = {tr(STR_POKEMON_BULBASAUR), tr(STR_POKEMON_CHARMANDER), tr(STR_POKEMON_SQUIRTLE),
                               tr(STR_POKEMON_PIKACHU)};
  const int titleHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int labelHeight = renderer.getLineHeight(UI_10_FONT_ID);
  UITheme::drawCenteredText(renderer, area, UI_12_FONT_ID, area.y + gap, tr(STR_POKEMON), true, EpdFontFamily::BOLD);
  UITheme::drawCenteredText(renderer, area, UI_10_FONT_ID, area.y + gap + titleHeight,
                            tr(STR_POKEMON_ART_CHECK_SUBTITLE));
  const int header = titleHeight + labelHeight + 3 * gap;
  area.y += header;
  area.height -= header;
  const int w = (area.width - 3 * gap) / 2;
  const int h = (area.height - 2 * gap) / 2;
  static_assert(std::size(species) == std::size(names));
  for (int i = 0; i < static_cast<int>(std::size(heroes)); ++i) {
    const int x = area.x + gap + (i % 2) * (w + gap);
    const int y = area.y + (i / 2) * (h + gap);
    const int imageHeight = std::min(90, h - labelHeight - 2 * gap);
    const int top = y + (h - imageHeight - gap - labelHeight) / 2;
    if (!art.draw(renderer, heroes[i], Rect{x, top, w, imageHeight})) return false;
    renderer.drawRoundedRect(x, y, w, h, 1, gap, true);
    UITheme::drawCenteredText(renderer, Rect{x, y, w, h}, UI_10_FONT_ID, top + imageHeight + gap, names[i], true,
                              EpdFontFamily::BOLD);
  }
  return true;
}

void PokemonArtCheckActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true);
  const bool drawn = hasPack && (showCard ? art.draw(renderer, card, safe) : drawGrid(safe));
  if (!drawn) {
    // A partial or damaged pack must never leave half a grid on screen.
    renderer.clearScreen();
    const int y = safe.y + (safe.height - renderer.getLineHeight(UI_12_FONT_ID)) / 2;
    UITheme::drawCenteredText(renderer, safe, UI_12_FONT_ID, y, tr(STR_POKEMON_ART_MISSING));
  }
  const char* toggle = showCard ? tr(STR_GRID_VIEW) : tr(STR_POKEMON_POKEDEX);
  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), hasPack ? toggle : "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
#endif
