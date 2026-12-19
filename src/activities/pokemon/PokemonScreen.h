#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include <PokemonGame.h>

#include "PokemonOpening.h"
#include "pokemon/PokemonService.h"

namespace pokemon {
// All child screens borrow the Hub's decoder and the service's live state.
class PokemonScreen : public Activity {
 protected:
  PokemonGbUi& ui;
  PokemonService& service = pokemonService();
  const PokemonState& state;
  int selected = 0;
  const char* notice = nullptr;
  PokemonScreen(const char* name, GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s)
      : Activity(name, r, input), ui(u), state(s) {}
  virtual void paint() = 0;
  virtual void choose() = 0;
  virtual int count() const = 0;
  virtual void back() { finish(); }
  virtual void move(int delta);
  // Rows skipped by the side buttons. The front buttons always step by one.
  virtual int pageStep() const { return 1; }
  void row(int x, int y, const char* label, bool active, int width = 0);
  void level(int x, int y, int lv);
  void partyList(int slot, bool prompts = false);
  void profile(const PokemonRecord& p);
  void itemRow(int y, int id, bool active);
  void caughtMark(int x, int y);
  static const char* status(Ailment value);
  static const char* condition(const PokemonRecord& p);
  static const char* typeName(PokemonType value);
  bool paused() const { return state.savedBattle.kind != BattleKind::None; }

 public:
  void onEnter() override;
  void loop() final;
  void render(RenderLock&&) final;
};
bool drawSleepCard(GfxRenderer& renderer, const PokemonState& state);
void upper(char* dest, size_t size, const char* name);
// The nickname as typed, or the species name in capitals.
void displayName(char* dest, size_t size, const PokemonRecord& p);
unsigned markedCount(const PokedexBits& bits);
bool ready(const PokemonRecord& p, EvolutionItem item = EvolutionItem::None);
struct Inventory {
  uint8_t ids[13]{};
  int size = 0;
  void load(const PokemonBag& bag, bool field, bool wild);
};
}  // namespace pokemon
#endif
