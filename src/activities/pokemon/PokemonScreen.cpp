#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonScreen.h"

#include <I18n.h>
#include <Memory.h>

#include <algorithm>
#include <cctype>

namespace pokemon {
void upper(char* dest, size_t size, const char* name) {
  snprintf(dest, size, "%s", name);
  for (; *dest; ++dest) *dest = toupper(static_cast<unsigned char>(*dest));
}
bool drawSleepCard(GfxRenderer& renderer, const PokemonState& state) {
  // The Hub may already be gone. Keep the tile cache and scanlines off the sleep stack.
  auto ui = makeUniqueNoThrow<PokemonGbUi>(renderer);
  if (!ui) {
    LOG_ERR("PKMN", "Cannot allocate %zu sleep UI bytes", sizeof(PokemonGbUi));
    return false;
  }
  renderer.setOrientation(GfxRenderer::Portrait);
  ui->load();
  renderer.clearScreen();
  ui->header(tr(STR_POKEMON_SLEEP_TITLE));
  const auto& lead = state.party.members[0];
  const int mid = ui->h / 2;
  if (!ui->art.front(renderer, lead.speciesId, Rect{24, mid - 208, ui->w - 48, 288}, 5))
    ui->center(mid - 72, tr(STR_POKEMON_ART_MISSING));

  char line[64];
  upper(line, sizeof(line), speciesData(lead.speciesId)->name);
  ui->center(mid + 112, lead.nickname[0] ? lead.nickname : line, 4);
  snprintf(line, sizeof(line), tr(STR_POKEMON_LEVEL_FORMAT), lead.level);
  ui->center(mid + 166, line, 3);
  upper(line, sizeof(line), kantoArea(state.map.area)->name);
  ui->center(mid + 234, line);
  unsigned caught = 0;
  for (uint16_t id = 1; id <= KANTO_SPECIES_COUNT; ++id) caught += isSpeciesMarked(state.caught, id);
  snprintf(line, sizeof(line), tr(STR_POKEMON_SLEEP_STATS_FORMAT),
           std::min<unsigned>(state.battleProgress, GYM_TOWN_COUNT), caught);
  const int y = ui->h - 86;
  renderer.fillRect(24, y, ui->w - 48, 48);
  ui->text(ui->w / 2, y + 16, line, 2, Align::Center, ui->w - 64, false);
  return true;
}

bool ready(const PokemonRecord& p, EvolutionItem item) {
  if (p.pendingMoves) return false;
  for (const auto& rule : evolutionsFor(p.speciesId))
    if (rule.item == item && p.level >= rule.minimumLevel) return true;
  return false;
}
void Inventory::load(const PokemonBag& bag, bool field, bool wild) {
  size = 0;
  for (auto item : {BagItem::PokeBall, BagItem::GreatBall, BagItem::UltraBall, BagItem::Potion, BagItem::SuperPotion,
                    BagItem::HyperPotion, BagItem::FullRestore})
    if (bag[item] && (field || wild || item > BagItem::UltraBall)) ids[size++] = static_cast<uint8_t>(item);
  if (field)
    for (uint8_t id = 1; id <= static_cast<uint8_t>(EvolutionItem::LinkCable); ++id)
      if (bag.counts[id]) ids[size++] = id;
}
void PokemonScreen::onEnter() {
  Activity::onEnter();
  requestUpdate();
}
void PokemonScreen::move(int delta) {
  const int n = count();
  if (n) selected = (selected + n + delta) % n;
}
void PokemonScreen::loop() {
  using Button = MappedInputManager::Button;
  const bool cancel = mappedInput.wasReleased(Button::Back), ok = mappedInput.wasReleased(Button::Confirm);
  const int delta = direction(mappedInput);
  if (!cancel && !ok && !delta) return;
  RenderLock lock(*this);
  if (notice)
    notice = nullptr;
  else if (cancel)
    back();
  else if (ok)
    choose();
  else
    move(delta);
  requestUpdate();
}
void PokemonScreen::render(RenderLock&&) {
  renderer.clearScreen();
  if (notice) {
    ui.header(tr(STR_POKEMON_TITLE));
    ui.center(ui.dialogue(128, nullptr) + 56, notice);
    ui.footer(tr(STR_SELECT));
  } else
    paint();
  renderer.displayBuffer();
}
void PokemonScreen::row(int x, int y, const char* label, bool active, int width) {
  if (active) ui.cursor(x - 26, y);
  ui.text(x, y, label, 2, Align::Left, width);
}
void PokemonScreen::level(int x, int y, int lv) {
  char line[16];
  snprintf(line, sizeof(line), tr(STR_POKEMON_LEVEL_FORMAT), lv);
  ui.text(x, y, line, 2, Align::Right, 88);
}
const char* PokemonScreen::status(Ailment value) {
  switch (value) {
    case Ailment::Paralysis:
      return tr(STR_POKEMON_PAR);
    case Ailment::Sleep:
      return tr(STR_POKEMON_SLP);
    case Ailment::Freeze:
      return tr(STR_POKEMON_FRZ);
    case Ailment::Burn:
      return tr(STR_POKEMON_BRN);
    case Ailment::Poison:
      return tr(STR_POKEMON_PSN);
    case Ailment::Confusion:
      return tr(STR_POKEMON_CNF);
    default:
      return nullptr;
  }
}
const char* PokemonScreen::typeName(PokemonType value) {
  switch (value) {
    case PokemonType::Normal:
      return tr(STR_POKEMON_TYPE_NORMAL);
    case PokemonType::Fire:
      return tr(STR_POKEMON_TYPE_FIRE);
    case PokemonType::Water:
      return tr(STR_POKEMON_TYPE_WATER);
    case PokemonType::Electric:
      return tr(STR_POKEMON_TYPE_ELECTRIC);
    case PokemonType::Grass:
      return tr(STR_POKEMON_TYPE_GRASS);
    case PokemonType::Ice:
      return tr(STR_POKEMON_TYPE_ICE);
    case PokemonType::Fighting:
      return tr(STR_POKEMON_TYPE_FIGHTING);
    case PokemonType::Poison:
      return tr(STR_POKEMON_TYPE_POISON);
    case PokemonType::Ground:
      return tr(STR_POKEMON_TYPE_GROUND);
    case PokemonType::Flying:
      return tr(STR_POKEMON_TYPE_FLYING);
    case PokemonType::Psychic:
      return tr(STR_POKEMON_TYPE_PSYCHIC);
    case PokemonType::Bug:
      return tr(STR_POKEMON_TYPE_BUG);
    case PokemonType::Rock:
      return tr(STR_POKEMON_TYPE_ROCK);
    case PokemonType::Ghost:
      return tr(STR_POKEMON_TYPE_GHOST);
    case PokemonType::Dragon:
      return tr(STR_POKEMON_TYPE_DRAGON);
    default:
      return tr(STR_POKEMON_DASH);
  }
}
void PokemonScreen::partyList(int slot, bool prompts) {
  char line[40];
  for (int i = 0; i < state.party.count; ++i) {
    const auto& p = state.party.members[i];
    int y = 78 + i * 90;
    if (i == slot) ui.cursor(22, y + 16);
    ui.art.drawScaled(renderer, pokemonSpeciesArtPath(p.speciesId, false, line, sizeof(line)), Rect{44, y - 7, 80, 60},
                      2);
    upper(line, sizeof(line), speciesData(p.speciesId)->name);
    ui.text(136, y, p.nickname[0] ? p.nickname : line, 2, Align::Left, ui.w - 316);
    const char* tag = !p.hp ? tr(STR_POKEMON_FNT) : status(p.status);
    ui.text(ui.w - 122, y, tag, 2, Align::Right, 52);
    level(ui.w - 24, y, p.level);
    int hp = recordMaxHp(p);
    ui.hp(136, y + 32, ui.w - 154, p.hp, hp);
    snprintf(line, sizeof(line), tr(STR_POKEMON_HP_FORMAT), p.hp, hp);
    ui.text(ui.w - 24, y + 32, line, 2, Align::Right, 120);
    if (prompts && (p.pendingMoves || ready(p)))
      ui.text(136, y + 57, p.pendingMoves ? tr(STR_POKEMON_NEW_MOVE) : tr(STR_POKEMON_EVOLVE));
  }
}
void PokemonScreen::itemRow(int y, int id, bool active) {
  char line[32];
  upper(line, sizeof(line), itemData(id)->name);
  row(72, y, id == static_cast<int>(BagItem::PokeBall) ? tr(STR_POKEMON_BALL) : line, active, ui.w - 220);
  snprintf(line, sizeof(line), tr(STR_POKEMON_COUNT_FORMAT), state.bag.counts[id]);
  ui.text(ui.w - 52, y, line, 2, Align::Right, 88);
}
}  // namespace pokemon
#endif
