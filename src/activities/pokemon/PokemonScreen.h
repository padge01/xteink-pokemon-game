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
  void recordStats(const PokemonRecord& p);
  void drawMoveReplace(const PokemonRecord& p, const MoveData* incoming, bool allowSkip);
  void itemRow(int y, int id, bool active);
  void caughtMark(int x, int y);
  static const char* status(Ailment value);
  static const char* condition(const PokemonRecord& p);
  bool paused() const { return state.savedBattle.kind != BattleKind::None; }

 public:
  static const char* typeName(PokemonType value);
  void onEnter() override;
  void loop() final;
  void render(RenderLock&&) final;
};
bool drawSleepCard(GfxRenderer& renderer, const PokemonState& state);
void drawGiftScreen(const GfxRenderer& renderer, PokemonGbUi& ui, uint16_t speciesId, uint8_t level, bool joinedParty);
void drawEvolvedScreen(const GfxRenderer& renderer, PokemonGbUi& ui, const char* oldName, uint16_t newSpeciesId,
                       uint8_t level);
void drawMoveInfo(PokemonGbUi& ui, int y, const MoveData& m);
void drawBagItemDescription(const GfxRenderer& renderer, PokemonGbUi& ui, int top, uint8_t itemId);
void upper(char* dest, size_t size, const char* name);
void shortPlaceName(char* dest, size_t size, const char* raw);
// The nickname as typed, or the species name in capitals.
void displayName(char* dest, size_t size, const PokemonRecord& p);
unsigned markedCount(const PokedexBits& bits);
bool ready(const PokemonRecord& p, EvolutionItem item = EvolutionItem::None);
bool readyAny(const PokemonState& state, uint8_t partySlot);
inline bool knowsMove(const PokemonRecord& p, uint8_t moveId) {
  for (const auto& m : p.moves) {
    if (m.moveId == moveId) return true;
  }
  return false;
}
inline bool hasEmptyMoveSlot(const PokemonRecord& p) {
  for (const auto& m : p.moves) {
    if (!m.moveId) return true;
  }
  return false;
}
struct Inventory {
  uint8_t ids[16]{};
  int size = 0;
  void load(const PokemonBag& bag, bool field, bool wild);
};
}  // namespace pokemon
#endif
