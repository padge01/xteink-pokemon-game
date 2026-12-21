#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonScreen.h"
namespace pokemon {
class PokemonBattleActivity final : public PokemonScreen {
  enum class View {
    Queue,
    Encounter,
    BoxFull,
    Resume,
    ConfirmForfeit,
    Menu,
    Moves,
    Items,
    Target,
    Switch,
    Result,
    Nickname,
    Gift
  } view = View::Queue;
  BattleKind kind;
  uint8_t gym;
  uint8_t wildSlot = 0;
  TrainerClass roadClass = TrainerClass::Youngster;
  bool hasRoadClass = false;
  bool caughtToParty = false;
  uint8_t caughtSlot = 0;
  const SavedBattle& battle;
  Inventory items;
  BattlePhase phase = BattlePhase::Inactive;
  bool active = false;
  int moveCount = 0;
  int item = 0;
  uint8_t slots[BATTLE_MOVE_SLOTS]{};
  uint8_t lastMove[PARTY_SIZE]{};
  uint16_t foe = 0;
  BattleGift gift{};
  char lines[5][40]{};
  int count() const override;
  int pageStep() const override;
  void back() override;
  const char* opponentTitle() const;
  void drawFoeBalls(int x, int y);
  void drawHallOfFame();
  bool boxFull() const { return state.party.count >= PARTY_SIZE && state.box.count >= BOX_SIZE; }
  void begin();
  void command();
  void act();
  void selectMoves();
  void arena(int top);
  void commands(int top);
  void picker();
  void result();
  void summary(int x, int top, int width);
  void describe(int line, const BattleActionResult& action, const std::array<BattleMoveSlot, BATTLE_MOVE_SLOTS>& moves,
                bool enemy);
  void show(View next) {
    view = next;
    selected = 0;
  }
  void choose() override;
  void paint() override;

 public:
  PokemonBattleActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s,
                        BattleKind source, uint8_t index = 0)
      : PokemonScreen("PokemonBattle", r, input, u, s), kind(source), gym(index), battle(s.savedBattle) {}
  void onEnter() override;
  void onExit() override;
};
}  // namespace pokemon
#endif
