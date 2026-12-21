#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonScreen.h"

#include <I18n.h>
#include <Memory.h>

#include <algorithm>
#include <cctype>
#include <cstring>

namespace pokemon {
void upper(char* dest, size_t size, const char* name) {
  snprintf(dest, size, "%s", name);
  for (; *dest; ++dest) *dest = toupper(static_cast<unsigned char>(*dest));
}
void shortPlaceName(char* dest, size_t size, const char* raw) {
  upper(dest, size, raw);
  for (const char* suffix : {" CITY", " TOWN", " ISLANDS", " ISLAND", " GYM", " PLATEAU", " FOREST"}) {
    if (auto* cut = std::strstr(dest, suffix)) {
      *cut = '\0';
      break;
    }
  }
}
void displayName(char* dest, size_t size, const PokemonRecord& p) {
  if (p.nickname[0])
    snprintf(dest, size, "%s", p.nickname);
  else
    upper(dest, size, speciesData(p.speciesId)->name);
}
unsigned markedCount(const PokedexBits& bits) {
  unsigned total = 0;
  for (uint16_t id = 1; id <= KANTO_SPECIES_COUNT; ++id) total += isSpeciesMarked(bits, id);
  return total;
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
  displayName(line, sizeof(line), lead);
  ui->center(mid + 112, line, 4);
  snprintf(line, sizeof(line), tr(STR_POKEMON_LEVEL_FORMAT), lead.level);
  ui->center(mid + 166, line, 3);
  upper(line, sizeof(line), kantoArea(state.map.area)->name);
  ui->center(mid + 234, line);
  snprintf(line, sizeof(line), tr(STR_POKEMON_SLEEP_STATS_FORMAT),
           std::min<unsigned>(state.battleProgress, GYM_TOWN_COUNT), markedCount(state.caught));
  const int y = ui->h - 86;
  renderer.fillRect(24, y, ui->w - 48, 48);
  ui->text(ui->w / 2, y + 16, line, 2, Align::Center, ui->w - 64, false);
  return true;
}

void drawGiftScreen(const GfxRenderer& renderer, PokemonGbUi& ui, uint16_t speciesId, uint8_t level, bool joinedParty) {
  ui.header(tr(STR_POKEMON_TITLE));
  ui.center(86, tr(STR_POKEMON_GIFT), 3);
  ui.art.front(renderer, speciesId, Rect{ui.w / 2 - 120, 146, 240, 216}, 3);
  char name[32], line[40];
  upper(name, sizeof(name), speciesData(speciesId)->name);
  ui.center(382, name, 3);
  snprintf(line, sizeof(line), tr(STR_POKEMON_LEVEL_FORMAT), level);
  ui.center(424, line);
  const int top = ui.dialogue(184, nullptr, true);
  const char* donor = speciesId == 1   ? tr(STR_POKEMON_GIFT_CERULEAN)
                      : speciesId == 7 ? tr(STR_POKEMON_GIFT_JENNY)
                                       : tr(STR_POKEMON_GIFT_ROUTE24);
  ui.center(top + 28, donor);
  snprintf(line, sizeof(line), tr(STR_POKEMON_GIFT_GAVE_FORMAT), name);
  ui.center(top + 66, line);
  ui.center(top + 118, joinedParty ? tr(STR_POKEMON_JOINED) : tr(STR_POKEMON_SENT_PC));
}

void drawEvolvedScreen(const GfxRenderer& renderer, PokemonGbUi& ui, const char* oldName, uint16_t newSpeciesId,
                       uint8_t level) {
  ui.header(tr(STR_POKEMON_TITLE));
  ui.center(86, tr(STR_POKEMON_EVOLVED_TITLE), 3);
  ui.art.front(renderer, newSpeciesId, Rect{ui.w / 2 - 120, 146, 240, 216}, 3);
  char name[32], line[48];
  upper(name, sizeof(name), speciesData(newSpeciesId)->name);
  ui.center(382, name, 3);
  snprintf(line, sizeof(line), tr(STR_POKEMON_LEVEL_FORMAT), level);
  ui.center(424, line);
  const int top = ui.dialogue(168, nullptr, true);
  snprintf(line, sizeof(line), tr(STR_POKEMON_EVOLVED_INTO_FORMAT), oldName ? oldName : "");
  ui.center(top + 40, line);
  snprintf(line, sizeof(line), tr(STR_POKEMON_EVOLVED_NAME_FORMAT), name);
  ui.center(top + 90, line, 3);
}

void drawMoveInfo(PokemonGbUi& ui, int y, const MoveData& m) {
  char line[48], acc[8];
  if (m.accuracy)
    snprintf(acc, sizeof(acc), "%u", m.accuracy);
  else
    snprintf(acc, sizeof(acc), "%s", tr(STR_POKEMON_DOUBLE_DASH));
  if (m.power) {
    char pwr[8];
    snprintf(pwr, sizeof(pwr), "%u", m.power);
    snprintf(line, sizeof(line), tr(STR_POKEMON_MOVE_INFO_FORMAT), PokemonScreen::typeName(m.type), pwr, acc);
  } else {
    snprintf(line, sizeof(line), tr(STR_POKEMON_MOVE_STATUS_FORMAT), PokemonScreen::typeName(m.type), acc);
  }
  ui.center(y, line);
}

void drawBagItemDescription(const GfxRenderer& renderer, PokemonGbUi& ui, int top, uint8_t itemId) {
  const char *desc1 = nullptr, *desc2 = nullptr;
  switch (itemId) {
    case 6:
      desc1 = tr(STR_POKEMON_DESC_CABLE_1);
      desc2 = tr(STR_POKEMON_DESC_POKE_2);
      break;
    case 7:
      desc1 = tr(STR_POKEMON_DESC_POKE_1);
      desc2 = tr(STR_POKEMON_DESC_POKE_2);
      break;
    case 8:
      desc1 = tr(STR_POKEMON_DESC_GREAT_1);
      desc2 = tr(STR_POKEMON_DESC_WILD_2);
      break;
    case 9:
      desc1 = tr(STR_POKEMON_DESC_ULTRA_1);
      desc2 = tr(STR_POKEMON_DESC_WILD_2);
      break;
    case 10:
      desc1 = tr(STR_POKEMON_DESC_MASTER_1);
      desc2 = tr(STR_POKEMON_DESC_MASTER_2);
      break;
    case 11:
      desc1 = tr(STR_POKEMON_DESC_POTION_1);
      desc2 = tr(STR_POKEMON_DESC_ONE_2);
      break;
    case 12:
      desc1 = tr(STR_POKEMON_DESC_SUPER_1);
      desc2 = tr(STR_POKEMON_DESC_ONE_2);
      break;
    case 13:
      desc1 = tr(STR_POKEMON_DESC_HYPER_1);
      desc2 = tr(STR_POKEMON_DESC_ONE_2);
      break;
    case 15:
      desc1 = tr(STR_POKEMON_DESC_REVIVE_1);
      desc2 = tr(STR_POKEMON_DESC_REVIVE_2);
      break;
    case 17:
      desc1 = tr(STR_POKEMON_DESC_FULL_R_1);
      desc2 = tr(STR_POKEMON_DESC_FULL_R_2);
      break;
    case 23:
      desc1 = tr(STR_POKEMON_DESC_FULL_H_1);
      desc2 = tr(STR_POKEMON_DESC_FULL_H_2);
      break;
    default:
      desc1 = tr(STR_POKEMON_DESC_STONE_1);
      desc2 = tr(STR_POKEMON_DESC_POKE_2);
      break;
  }
  const auto category = itemData(itemId)->category;
  char path[48];
  const Rect iconBox{46, top + 32, 64, 64};
  if (!ui.art.drawScaled(renderer, pokemonBagItemArtPath(itemId, path, sizeof(path)), iconBox) &&
      category == ItemCategory::Ball) {
    ui.art.drawScaled(renderer, pokemonUiArtPath(UiArt::Ball), iconBox);
  }
  ui.text(126, top + 36, desc1, 2, Align::Left, ui.w - 166);
  if (desc2) ui.text(126, top + 68, desc2, 2, Align::Left, ui.w - 166);
}

bool ready(const PokemonRecord& p, EvolutionItem item) {
  if (p.pendingMoves) return false;
  for (const auto& rule : evolutionsFor(p.speciesId))
    if (rule.item == item && p.level >= rule.minimumLevel) return true;
  return false;
}

bool readyAny(const PokemonState& state, uint8_t partySlot) {
  if (partySlot >= state.party.count) return false;
  const auto& p = state.party.members[partySlot];
  return ready(p) || availableEvolutionItems(state, partySlot, nullptr, 0) > 0;
}
void Inventory::load(const PokemonBag& bag, bool field, bool wild) {
  size = 0;
  for (auto item :
       {BagItem::PokeBall, BagItem::GreatBall, BagItem::UltraBall, BagItem::MasterBall, BagItem::Potion,
        BagItem::SuperPotion, BagItem::HyperPotion, BagItem::Revive, BagItem::FullRestore, BagItem::FullHeal})
    if (bag[item] && (field || wild || item > BagItem::MasterBall)) ids[size++] = static_cast<uint8_t>(item);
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
  const bool page = mappedInput.wasReleased(Button::Up) || mappedInput.wasReleased(Button::Down);
  const int delta = direction(mappedInput) * (page ? pageStep() : 1);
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
const char* PokemonScreen::condition(const PokemonRecord& p) { return p.hp ? status(p.status) : tr(STR_POKEMON_FNT); }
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
    displayName(line, sizeof(line), p);
    ui.text(136, y, line, 2, Align::Left, ui.w - 316);
    ui.text(ui.w - 122, y, condition(p), 2, Align::Right, 52);
    level(ui.w - 24, y, p.level);
    int hp = recordMaxHp(p);
    ui.hp(136, y + 32, ui.w - 154, p.hp, hp);
    snprintf(line, sizeof(line), tr(STR_POKEMON_HP_FORMAT), p.hp, hp);
    ui.text(ui.w - 24, y + 32, line, 2, Align::Right, 120);
    if (prompts && (p.pendingMoves || readyAny(state, i)))
      ui.text(136, y + 57, p.pendingMoves ? tr(STR_POKEMON_NEW_MOVE) : tr(STR_POKEMON_EVOLVE));
  }
}
void PokemonScreen::profile(const PokemonRecord& p) {
  const auto& species = *speciesData(p.speciesId);
  const bool named = p.nickname[0];
  char line[40];
  ui.art.front(renderer, p.speciesId, Rect{20, 66, 180, 180}, 3);
  displayName(line, sizeof(line), p);
  ui.text(208, named ? 78 : 92, line, 2, Align::Left, ui.w - 232);
  if (named) {
    upper(line, sizeof(line), species.name);
    ui.text(208, 107, line, 2, Align::Left, ui.w - 232);
  }
  snprintf(line, sizeof(line), tr(STR_POKEMON_NUMBER_LEVEL_FORMAT), p.speciesId, p.level);
  ui.text(208, named ? 142 : 136, line);
  ui.text(208, 180, typeName(species.primaryType));
  if (species.secondaryType != PokemonType::None) ui.text(208, 210, typeName(species.secondaryType));
}
void PokemonScreen::recordStats(const PokemonRecord& p) {
  char line[24];
  const int maxHp = recordMaxHp(p);
  ui.hp(24, 260, ui.w - 216, p.hp, maxHp);
  ui.text(ui.w - 204, 260, condition(p), 2, Align::Left, 48);
  snprintf(line, sizeof(line), tr(STR_POKEMON_HP_FORMAT), p.hp, maxHp);
  ui.text(ui.w - 24, 260, line, 2, Align::Right, 120);

  const auto& base = *baseStatsFor(p.speciesId);
  const auto stat = [&](int column, int y, const char* label, uint8_t value, StatIndex index) {
    const int x = column ? ui.w / 2 + 24 : 24;
    ui.text(x, y, label);
    snprintf(line, sizeof(line), "%u", battleWorkingStat(value, p.level, p.iv[static_cast<uint8_t>(index)]));
    ui.text(x + ui.w / 2 - 48, y, line, 2, Align::Right, 64);
  };
  stat(0, 296, tr(STR_POKEMON_ATK), base.attack, StatIndex::Attack);
  stat(1, 296, tr(STR_POKEMON_DEF), base.defense, StatIndex::Defense);
  stat(0, 326, tr(STR_POKEMON_SPD), base.speed, StatIndex::Speed);
  stat(1, 326, tr(STR_POKEMON_SPC), base.special, StatIndex::Special);

  snprintf(line, sizeof(line), tr(STR_POKEMON_TOTAL_XP_FORMAT), p.totalXp);
  ui.text(24, 362, line);
  if (p.level < 100) snprintf(line, sizeof(line), tr(STR_POKEMON_NEXT_XP_FORMAT), xpRequired(p.level + 1) - p.totalXp);
  ui.text(ui.w - 24, 362, p.level < 100 ? line : tr(STR_POKEMON_MAX_LEVEL), 2, Align::Right, 240);
}
void PokemonScreen::drawMoveReplace(const PokemonRecord& p, const MoveData* incoming, bool allowSkip) {
  char line[48];
  ui.center(264, tr(STR_POKEMON_REPLACE));
  if (incoming) {
    upper(line, sizeof(line), incoming->name);
    ui.center(298, line, 3);
    drawMoveInfo(ui, 338, *incoming);
  }
  const int top = ui.dialogue(320, nullptr, false);
  for (int i = 0; i < BATTLE_MOVE_SLOTS; ++i) {
    const auto* m = moveData(p.moves[i].moveId);
    if (m) upper(line, sizeof(line), m->name);
    row(68, top + 36 + i * 50, m ? line : tr(STR_POKEMON_DASH), selected == i, ui.w - 268);
    if (m) {
      snprintf(line, sizeof(line), tr(STR_POKEMON_PP_FORMAT), p.moves[i].currentPp, m->pp);
      ui.text(ui.w - 44, top + 36 + i * 50, line, 2, Align::Right, 144);
    }
  }
  if (allowSkip) row(68, top + 236, tr(STR_POKEMON_SKIP), selected == 4);
  const auto* m = selected < 4 ? moveData(p.moves[selected].moveId) : nullptr;
  if (m) drawMoveInfo(ui, top + 278, *m);
}
void PokemonScreen::itemRow(int y, int id, bool active) {
  char line[32];
  upper(line, sizeof(line), itemData(id)->name);
  row(72, y, id == static_cast<int>(BagItem::PokeBall) ? tr(STR_POKEMON_BALL) : line, active, ui.w - 220);
  snprintf(line, sizeof(line), tr(STR_POKEMON_COUNT_FORMAT), state.bag.counts[id]);
  ui.text(ui.w - 52, y, line, 2, Align::Right, 88);
}
void PokemonScreen::caughtMark(int x, int y) {
  renderer.fillRoundedRect(x, y, 18, 18, 9, Color::Black);
  renderer.fillRoundedRect(x + 2, y + 2, 14, 14, 7, Color::White);
  renderer.fillRect(x + 2, y + 8, 14, 2);
  renderer.fillRect(x + 6, y + 6, 6, 6);
  renderer.fillRect(x + 8, y + 8, 2, 2, false);
}
}  // namespace pokemon
#endif
