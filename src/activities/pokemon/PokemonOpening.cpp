#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonOpening.h"

#include <I18n.h>
#include <Memory.h>
#include <PokemonGame.h>

#include <cctype>

#include "activities/util/KeyboardEntryActivity.h"
#include "pokemon/PokemonService.h"

namespace pokemon {
using Button = MappedInputManager::Button;
int direction(const MappedInputManager& input) {
  if (input.wasReleased(Button::Left) || input.wasReleased(Button::Up)) return -1;
  if (input.wasReleased(Button::Right) || input.wasReleased(Button::Down)) return 1;
  return 0;
}
namespace {
constexpr uint16_t starters[] = {1, 4, 7, 25};
struct Starter {
  const char *name, *category, *type, *prompt;
};
Starter starter(int i) {
  switch (i) {
    case 0:
      return {tr(STR_POKEMON_BULBASAUR), tr(STR_POKEMON_SEED), tr(STR_POKEMON_GRASS), tr(STR_POKEMON_ASK_GRASS)};
    case 1:
      return {tr(STR_POKEMON_CHARMANDER), tr(STR_POKEMON_LIZARD), tr(STR_POKEMON_FIRE), tr(STR_POKEMON_ASK_FIRE)};
    case 2:
      return {tr(STR_POKEMON_SQUIRTLE), tr(STR_POKEMON_TURTLE), tr(STR_POKEMON_WATER), tr(STR_POKEMON_ASK_WATER)};
    default:
      return {tr(STR_POKEMON_PIKACHU), tr(STR_POKEMON_MOUSE), tr(STR_POKEMON_ELECTRIC), tr(STR_POKEMON_ASK_ELECTRIC)};
  }
}

// Only the Hub owns tiles and scanlines. Child activities borrow them until Back or a successful save.
class Opening : public Activity {
 protected:
  PokemonGbUi& ui;
  int selected = 0;
  const int choices;
  const char* error = nullptr;
  bool retry = false;
  virtual void paint() = 0;
  virtual void choose() = 0;
  void outOfMemory(size_t bytes) {
    LOG_ERR("PKMN", "Cannot allocate %zu bytes", bytes);
    error = tr(STR_POKEMON_MEMORY);
    requestUpdate();
  }
  template <class Child, typename... Args>
  void open(Args... args) {
    auto child = makeUniqueNoThrow<Child>(renderer, mappedInput, ui, args...);
    if (!child) return outOfMemory(sizeof(Child));
    startActivityForResult(std::move(child), [this](const ActivityResult&) {
      if (pokemonService().hasActiveSave()) finish();
    });
  }
  void saved(bool success) {
    if (success) {
      finish();
      return;
    }
    retry = pokemonService().hasActiveSave();
    error = tr(STR_POKEMON_SAVE_ERROR);
    requestUpdate();
  }

 public:
  Opening(const char* name, GfxRenderer& r, MappedInputManager& input, PokemonGbUi& ui, int choices)
      : Activity(name, r, input), ui(ui), choices(choices) {}
  void onEnter() override {
    Activity::onEnter();
    requestUpdate();
  }
  void loop() override {
    if (mappedInput.wasReleased(Button::Back)) {
      finish();
      return;
    }
    const int delta = direction(mappedInput);
    const bool confirm = mappedInput.wasReleased(Button::Confirm);
    if (!confirm && !delta) return;
    RenderLock lock(*this);
    if (error) {
      if (confirm) {
        if (retry)
          saved(pokemonService().flush());
        else {
          error = nullptr;
          requestUpdate();
        }
      }
    } else if (confirm)
      choose();
    else if (choices > 1) {
      selected = (selected + delta + choices) % choices;
      requestUpdate();
    }
  }
  void render(RenderLock&&) override {
    renderer.clearScreen();
    if (error) {
      ui.center(ui.h / 2, error);
      ui.footer(tr(STR_POKEMON_RETRY));
    } else
      paint();
    renderer.displayBuffer();
  }
};

class PokemonNicknameActivity final : public Opening {
  const int index;

 public:
  PokemonNicknameActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& ui, int index)
      : Opening("PokemonNickname", r, input, ui, 2), index(index) {}
  void choose() override {
    if (!selected) return saved(pokemonService().startNewGame(starters[index], ""));
    auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_POKEMON_NICKNAME), "", 10);
    if (!keyboard) return outOfMemory(sizeof(KeyboardEntryActivity));
    startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
      if (result.isCancelled) return;
      const auto* entry = std::get_if<KeyboardResult>(&result.data);
      if (!entry) return;
      RenderLock lock(*this);
      saved(pokemonService().startNewGame(starters[index], entry->text.c_str()));
    });
  }
  void paint() override {
    const auto info = starter(index);
    ui.header(tr(STR_POKEMON_LAB));
    ui.center(70, info.name, 4);
    ui.center(119, info.type);
    ui.art.front(renderer, starters[index], Rect{0, 158, ui.w, 270}, 4);
    const int top = ui.dialogue(176, tr(STR_POKEMON_OAK), false);
    ui.text(48, top + 32, tr(STR_POKEMON_THIS));
    ui.text(48, top + 61, tr(STR_POKEMON_ENERGY));
    ui.text(48, top + 100, tr(STR_POKEMON_GIVE));
    char line[40];
    snprintf(line, sizeof(line), tr(STR_POKEMON_NAME_FORMAT), info.name);
    ui.text(48, top + 129, line);
    const int x = ui.w - 144, y = top - 110;
    ui.box(Rect{x, y, 128, 96});
    ui.cursor(x + 20, y + 23 + 34 * selected);
    ui.text(x + 52, y + 23, tr(STR_POKEMON_NO));
    ui.text(x + 52, y + 57, tr(STR_POKEMON_YES));
    ui.footer(tr(STR_SELECT), true);
  }
};

class PokemonStarterActivity final : public Opening {
 public:
  PokemonStarterActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& ui)
      : Opening("PokemonStarter", r, input, ui, 4) {}
  void choose() override { open<PokemonNicknameActivity>(selected); }
  void table() {
    const int slot = (ui.w - 48) / 4;
    const bool balls = Storage.exists(pokemonUiArtPath(UiArt::Ball)) &&
                       ui.art.drawScaled(renderer, pokemonUiArtPath(slot >= 120 ? UiArt::Table : UiArt::SmallTable),
                                         Rect{24, 86, 4 * slot, 66});
    for (int i = 0; i < 4; ++i) {
      const bool chosen = i == selected;
      const int x = 24 + slot * i + slot / 2, y = chosen ? 92 : 104;
      if (balls) renderer.fillRoundedRect(x - 30, y - 30, 60, 60, 28, Color::White);
      if (!balls || !ui.art.drawScaled(renderer, pokemonUiArtPath(UiArt::Ball), Rect{x - 27, y - 27, 54, 54})) {
        char path[48];
        renderer.fillRect(x - 41, y - 31, 82, 62, false);
        ui.art.drawScaled(renderer, pokemonSpeciesArtPath(starters[i], false, path, sizeof(path)),
                          Rect{x - 40, y - 30, 80, 60}, 2);
      }
      if (chosen) {
        ui.cursor(x - 8, 44, true);
        renderer.fillRect(x - 33, 160, 66, 26);
      }
      char id[8];
      snprintf(id, sizeof(id), tr(STR_POKEMON_ID_FORMAT), starters[i]);
      ui.text(x, 166, id, 2, Align::Center, 64, !chosen);
    }
  }
  void stats() {
    const auto& stats = *baseStatsFor(starters[selected]);
    const int values[] = {stats.hp, stats.attack, stats.defense, stats.speed};
    const char* labels[] = {tr(STR_POKEMON_HP), tr(STR_POKEMON_ATK), tr(STR_POKEMON_DEF), tr(STR_POKEMON_SPD)};
    const int width = (ui.w - 24) / 2;
    for (int i = 0; i < 4; ++i) {
      const int x = 24 + (i % 2) * width, y = ui.h - 281 + 36 * (i / 2);
      ui.text(x, y, labels[i]);
      char val[8];
      snprintf(val, sizeof(val), "%d", values[i]);
      ui.text(x + width - 24, y, val, 2, Align::Right, 40);
      const int step = (width - 124) / 10;
      for (int j = 0; j < 10; ++j) {
        const int left = x + 56 + step * j;
        if (j < (values[i] + 5) / 10)
          renderer.fillRect(left, y + 1, step - 2, 12);
        else
          renderer.drawRect(left, y + 1, step - 2, 12);
      }
    }
  }
  void paint() override {
    ui.header(tr(STR_POKEMON_LAB));
    table();
    const auto info = starter(selected);
    const int id = starters[selected], mid = ui.w / 2, offset = ui.h / 2 - 396;
    ui.art.front(renderer, id, Rect{mid - 120, 208 + offset, 240, 204}, ui.w >= 512 ? 5 : 4);
    char line[56];
    snprintf(line, sizeof(line), tr(STR_POKEMON_NUMBER_FORMAT), id);
    ui.text(28, 225 + offset, line);
    ui.text(ui.w - 28, 225 + offset, tr(STR_POKEMON_LEVEL_START), 2, Align::Right, 78);
    ui.center(427 + offset, info.name, 3);
    ui.center(465 + offset, info.category);
    stats();
    const int top = ui.dialogue(128, tr(STR_POKEMON_OAK));
    ui.text(48, top + 36, info.prompt);
    snprintf(line, sizeof(line), tr(STR_POKEMON_ASK_FORMAT), info.name);
    ui.text(48, top + 74, line);
    ui.footer(tr(STR_POKEMON_CHOOSE), true);
  }
};

class PokemonIntroActivity final : public Opening {
 public:
  PokemonIntroActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& ui)
      : Opening("PokemonIntro", r, input, ui, 1) {}
  void choose() override { open<PokemonStarterActivity>(); }
  void paint() override {
    ui.header(tr(STR_POKEMON_OAK_HEADER));
    ui.center(66, tr(STR_POKEMON_TITLE), 5);
    const int top = ui.dialogue(224, tr(STR_POKEMON_PROF));
    if (!ui.art.drawScaled(renderer, pokemonUiArtPath(UiArt::Oak), Rect{0, 118, ui.w, top - 118}))
      ui.art.front(renderer, 25, Rect{0, 118, ui.w, top - 118}, 3);
    ui.text(48, top + 29, tr(STR_POKEMON_HELLO), 3);
    ui.text(48, top + 65, tr(STR_POKEMON_WELCOME));
    ui.text(48, top + 91, tr(STR_POKEMON_WORLD));
    ui.text(48, top + 127, tr(STR_POKEMON_EXPLORE));
    ui.text(48, top + 153, tr(STR_POKEMON_BATTLE));
    ui.text(48, top + 179, tr(STR_POKEMON_CATCH));
    ui.footer(tr(STR_POKEMON_NEXT));
  }
};

class PokemonLegacyConfirmActivity final : public Opening {
  LegacySavePreview preview;

 public:
  PokemonLegacyConfirmActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& ui,
                               const LegacySavePreview& preview)
      : Opening("PokemonLegacyConfirm", r, input, ui, 2), preview(preview) {}
  void choose() override {
    if (selected)
      finish();
    else
      saved(pokemonService().importLegacySave(preview.sequence));
  }
  void paint() override {
    ui.header(tr(STR_POKEMON_LEGACY));
    ui.art.front(renderer, preview.leadSpeciesId, Rect{0, 108, ui.w, 224}, 4);
    ui.center(366, tr(STR_POKEMON_LEGACY_NOTE));
    ui.center(404, tr(STR_POKEMON_LEGACY_NOTE2));
    ui.center(442, tr(STR_POKEMON_LEGACY_NOTE3));
    const int y = ui.dialogue(160, nullptr, false);
    ui.cursor(48, y + 41 + 61 * selected);
    ui.text(80, y + 41, tr(STR_POKEMON_IMPORT));
    ui.text(80, y + 102, tr(STR_POKEMON_BACK));
    ui.footer(tr(STR_SELECT), true);
  }
};

class PokemonLegacyImportActivity final : public Opening {
  LegacySavePreview preview;
  LegacySaveStatus status;

 public:
  PokemonLegacyImportActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& ui,
                              const LegacySavePreview& preview, LegacySaveStatus status)
      : Opening("PokemonLegacy", r, input, ui, 2), preview(preview), status(status) {}
  void choose() override {
    if (selected)
      open<PokemonIntroActivity>();
    else
      open<PokemonLegacyConfirmActivity>(preview);
  }
  void paint() override {
    ui.header(tr(STR_POKEMON_LEGACY));
    char line[80];
    snprintf(line, sizeof(line), "%s", speciesData(preview.leadSpeciesId)->name);
    for (char* p = line; *p; ++p) *p = toupper(static_cast<unsigned char>(*p));
    ui.center(74, line, 4);
    snprintf(line, sizeof(line), tr(STR_POKEMON_NUMBER_LEVEL_FORMAT), preview.leadSpeciesId, preview.leadLevel);
    ui.center(124, line);
    ui.art.front(renderer, preview.leadSpeciesId, Rect{0, 171, ui.w, 270}, 5);
    const unsigned long minutes = preview.lifetimeMinutes;
    snprintf(line, sizeof(line), tr(STR_POKEMON_SAVE_INFO_FORMAT), preview.caughtCount, minutes / 60, minutes % 60);
    ui.center(464, line);
    const int y = ui.h - 292;
    ui.box(Rect{16, y, ui.w - 32, 160});
    ui.cursor(48, y + 41 + 61 * selected);
    ui.text(80, y + 41, tr(STR_POKEMON_CONTINUE));
    ui.text(80, y + 102, tr(STR_POKEMON_NEW));
    ui.text(ui.w / 2, y + 189,
            status == LegacySaveStatus::OlderSnapshotOnly ? tr(STR_POKEMON_LEGACY_OLDER) : tr(STR_POKEMON_SAFE), 2,
            Align::Center, ui.w - 32);
    ui.footer(tr(STR_SELECT), true);
  }
};

class PokemonLegacyNoticeActivity final : public Opening {
  LegacySaveStatus status;

 public:
  PokemonLegacyNoticeActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& ui, LegacySaveStatus status)
      : Opening("PokemonLegacyNotice", r, input, ui, 1), status(status) {}
  void choose() override {
    if (status == LegacySaveStatus::ReadError) {
      LegacySavePreview preview;
      const auto next = pokemonService().inspectLegacySave(preview);
      if (next == LegacySaveStatus::Ready || next == LegacySaveStatus::OlderSnapshotOnly) {
        open<PokemonLegacyImportActivity>(preview, next);
      } else if (next == LegacySaveStatus::Absent) {
        open<PokemonIntroActivity>();
      } else {
        status = next;
        requestUpdate();
      }
      return;
    }
    open<PokemonIntroActivity>();
  }
  void paint() override {
    ui.header(tr(STR_POKEMON_LEGACY));
    const int mid = ui.h / 2;
    const char* heading =
        status == LegacySaveStatus::ReadError ? tr(STR_POKEMON_LEGACY_ERROR) : tr(STR_POKEMON_LEGACY_INCOMPATIBLE);
    ui.text(ui.w / 2, mid - 24, heading, 2, Align::Center, ui.w - 32);
    ui.text(ui.w / 2, mid + 24, tr(STR_POKEMON_SAFE), 2, Align::Center, ui.w - 32);
    ui.footer(status == LegacySaveStatus::ReadError ? tr(STR_POKEMON_RETRY) : tr(STR_POKEMON_NEW), false);
  }
};
}  // namespace
std::unique_ptr<Activity> openingActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& ui) {
  LegacySavePreview preview;
  const auto status = pokemonService().inspectLegacySave(preview);
  if (status == LegacySaveStatus::Ready || status == LegacySaveStatus::OlderSnapshotOnly)
    return makeUniqueNoThrow<PokemonLegacyImportActivity>(r, input, ui, preview, status);
  if (status == LegacySaveStatus::Incompatible || status == LegacySaveStatus::ReadError)
    return makeUniqueNoThrow<PokemonLegacyNoticeActivity>(r, input, ui, status);
  return makeUniqueNoThrow<PokemonIntroActivity>(r, input, ui);
}
}  // namespace pokemon
#endif
