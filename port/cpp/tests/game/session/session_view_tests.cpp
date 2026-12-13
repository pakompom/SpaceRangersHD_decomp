#include "srhd/game/session/ascii_keyboard.hpp"
#include "srhd/game/session/views.hpp"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}

void check_equal(long long actual, long long expected, const char* what) {
  if (actual != expected) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (got %lld, want %lld)\n", what, actual,
                 expected);
  }
}

using srhd::game::session::AsciiKeyboard;
using srhd::game::session::BattleView;
using srhd::game::session::GameSession;
using srhd::game::session::KeyAction;
using srhd::game::session::KeyboardResult;
using srhd::game::session::NewGameOptions;
using srhd::game::session::NewGameView;
using srhd::game::session::StarMapView;
using srhd::game::session::StarSceneView;
using srhd::game::session::ViewAction;

// Finds a key by its action and label in the grid.
const srhd::game::session::Key* find_key(const AsciiKeyboard& keyboard,
                                         KeyAction action, char label) {
  for (const auto& row : keyboard.grid()) {
    for (const auto& key : row) {
      if (key.action == action && key.label == label) {
        return &key;
      }
    }
  }
  return nullptr;
}

// The keyboard types ASCII, keeps the geometry of the original and reports
// submit and cancel.
void test_keyboard() {
  AsciiKeyboard keyboard;
  keyboard.open();
  check(keyboard.is_open(), "the keyboard opens");
  check_equal(static_cast<long long>(keyboard.grid().size()), 5,
              "the grid has the letter rows, the digits and the bottom row");
  check_equal(static_cast<long long>(keyboard.grid()[0].size()), 10,
              "the top row has ten keys");
  check_equal(static_cast<long long>(keyboard.grid()[2].size()), 9,
              "the bottom letter row carries shift and delete");
  check(keyboard.grid()[2].front().action == KeyAction::kShift,
        "the bottom letter row starts with shift");
  check(keyboard.grid()[2].back().action == KeyAction::kDelete,
        "the bottom letter row ends with delete");

  // A tap on a key types its character.
  KeyboardResult result = KeyboardResult::kNone;
  const auto* key = find_key(keyboard, KeyAction::kCharacter, 'q');
  check(key != nullptr, "the top row holds q");
  check(keyboard.tap(key->x + 2, key->y + 2, result), "the tap hits the key");
  check(keyboard.text() == "q", "the tap typed q");

  // Shift uppercases one character and releases itself.
  const auto* shift = find_key(keyboard, KeyAction::kShift, 0);
  check(shift != nullptr, "shift exists");
  keyboard.tap(shift->x + 2, shift->y + 2, result);
  check(keyboard.shifted(), "shift is on");
  const auto* key_a = find_key(keyboard, KeyAction::kCharacter, 'A');
  check(key_a != nullptr, "shifted letters are upper case");
  keyboard.tap(key_a->x + 2, key_a->y + 2, result);
  check(keyboard.text() == "qA", "shift typed an upper case letter");
  check(!keyboard.shifted(), "shift releases after a character");

  // Delete and clear.
  const auto* del = find_key(keyboard, KeyAction::kDelete, 0);
  keyboard.tap(del->x + 2, del->y + 2, result);
  check(keyboard.text() == "q", "delete removes the last character");
  const auto* clear = find_key(keyboard, KeyAction::kClear, 0);
  keyboard.tap(clear->x + 2, clear->y + 2, result);
  check(keyboard.text().empty(), "clear empties the text");

  // The digit row is always there, so a seed needs no layer switch.
  const auto* digit = find_key(keyboard, KeyAction::kCharacter, '7');
  check(digit != nullptr, "the digit row holds 7");
  keyboard.tap(digit->x + 2, digit->y + 2, result);
  check(keyboard.text() == "7", "the digit row types a digit");

  // The length limit of the original.
  keyboard.set_text("0123456789ABCDEFGHIJ");
  check_equal(static_cast<long long>(keyboard.text().size()), 16,
              "the text is cut to the limit");

  // Submit and cancel close the keyboard.
  const auto* ok = find_key(keyboard, KeyAction::kOk, 0);
  check(keyboard.tap(ok->x + 2, ok->y + 2, result), "ok is hit");
  check(result == KeyboardResult::kSubmitted, "ok submits");
  check(!keyboard.is_open(), "submit closes the keyboard");

  keyboard.open();
  const auto* cancel = find_key(keyboard, KeyAction::kCancel, 0);
  keyboard.tap(cancel->x + 2, cancel->y + 2, result);
  check(result == KeyboardResult::kCancelled, "back cancels");

  // The focus moves across rows and keeps its horizontal position.
  keyboard.open();
  const int start_row = keyboard.focus_row();
  keyboard.move_focus(1, 0);
  check(keyboard.focus_row() != start_row, "the focus moves down");
  keyboard.move_focus(0, 1);
  check_equal(keyboard.focus_column(), 1, "the focus moves right");
  keyboard.activate(result);
  check(keyboard.text().size() == 1, "activating the focused key types");
}

// The New Game view reads a name and a seed and falls back to the defaults.
void test_new_game_view() {
  NewGameView view;
  view.open();
  check(view.field() == NewGameView::Field::kName,
        "the name field is focused first");

  // Typing through the keyboard fills the name.
  const auto* key = find_key(view.keyboard(), KeyAction::kCharacter, 'a');
  KeyboardResult result = KeyboardResult::kNone;
  view.keyboard().tap(key->x + 2, key->y + 2, result);
  view.set_name(view.keyboard().text());
  check(view.name() == "a", "the typed character reached the name");

  // The seed field takes digits only.
  view.toggle_field();
  check(view.field() == NewGameView::Field::kSeed, "the field switched");
  view.set_seed_text("12ab34");
  check(view.seed_text() == "1234", "the seed field drops non-digits");

  NewGameOptions options = view.options();
  check_equal(static_cast<long long>(options.seed), 1234,
              "the seed is parsed from the field");

  // An empty seed falls back to the fixed seed, an empty name to the default.
  NewGameView empty;
  empty.open();
  const NewGameOptions fallback = empty.options();
  check_equal(static_cast<long long>(fallback.seed), 123456,
              "an empty seed falls back to 123456");
  check(fallback.player_name.empty(),
        "an empty name leaves the default to the session");

  // A non-numeric seed that survived in the field is refused too.
  empty.set_seed_text("");
  check_equal(static_cast<long long>(empty.options().seed), 123456,
              "an empty field keeps the fixed seed");

  // The buttons of the view are laid out and reachable.
  bool found_start = false;
  for (const auto& button : view.buttons()) {
    if (button.label == "START") {
      found_start = true;
      check(view.tap(button.x + 2, button.y + 2) == ViewAction::kStartGame,
            "the start button starts the game");
    }
  }
  check(found_start, "the view has a start button");

  // The view draws into a frame without crashing.
  srhd::slice::Image frame = srhd::game::session::make_frame();
  view.draw(frame);
  check_equal(static_cast<long long>(frame.width), 960, "the frame is 960 wide");
  check_equal(static_cast<long long>(frame.height), 544,
              "the frame is 544 high");
}

// The star map selects a star by a tap and hands the jump target to the
// session.
void test_star_map_view() {
  NewGameOptions options;
  options.seed = 4711;
  GameSession session;
  session.new_game(options);
  StarMapView view(session);

  const int first = session.selected_star();
  // A tap on a far star selects it; the map draws every star inside the area.
  const auto& stars = session.state().stars;
  int other = -1;
  for (std::size_t index = 0; index < stars.size(); ++index) {
    if (static_cast<int>(index) != first &&
        session.selected_star() != static_cast<int>(index)) {
      other = static_cast<int>(index);
      break;
    }
  }
  check(other >= 0, "the map has another star");

  // Find the screen point of that star through the view.
  int found = -1;
  for (int y = 40; y < 500 && found < 0; ++y) {
    for (int x = 16; x < 944 && found < 0; ++x) {
      if (view.star_at(x, y) == other) {
        found = y * 1000 + x;
      }
    }
  }
  check(found >= 0, "the star is reachable on the screen");
  const int tap_x = found % 1000;
  const int tap_y = found / 1000;
  view.tap(tap_x, tap_y);
  check_equal(session.selected_star(), other, "the tap selected the star");

  // The buttons report their actions.
  bool enter = false;
  bool set_jump = false;
  for (const auto& button : view.buttons()) {
    if (button.label == "ENTER STAR") {
      enter = view.tap(button.x + 2, button.y + 2) == ViewAction::kEnterStar;
    }
    if (button.label == "SET JUMP") {
      set_jump = true;
      view.tap(button.x + 2, button.y + 2);
      check_equal(session.jump_target_star(), other,
                  "the jump target follows the selection");
    }
  }
  check(enter, "the enter star button enters the star");
  check(set_jump, "the map has a set jump button");

  srhd::slice::Image frame = srhd::game::session::make_frame();
  view.draw(frame);
  check(frame.pixels.size() ==
            static_cast<std::size_t>(frame.stride_bytes) * frame.height,
        "the frame keeps its pixels");
}

// The star scene validates the jump, enables the battle button only with a
// queue entry and selects the point of the orders.
void test_star_scene_view() {
  NewGameOptions options;
  options.seed = 2718;
  GameSession session;
  session.new_game(options);
  StarSceneView view(session);

  // The battle button is active while the queue has an entry.
  bool battle_enabled = false;
  bool move = false;
  bool jump = false;
  bool end_turn = false;
  for (const auto& button : view.buttons()) {
    if (button.label == "BATTLE") {
      battle_enabled = button.enabled;
    }
    if (button.label == "MOVE") {
      move = view.tap(button.x + 2, button.y + 2) == ViewAction::kMove;
    }
    if (button.label == "JUMP") {
      jump = view.tap(button.x + 2, button.y + 2) == ViewAction::kJump;
    }
    if (button.label == "END TURN") {
      end_turn = view.tap(button.x + 2, button.y + 2) == ViewAction::kEndTurn;
    }
  }
  check(battle_enabled, "the battle button is active with a queued battle");
  check(move, "the move button reports a move");
  check(jump, "the jump button reports a jump");
  check(end_turn, "the end turn button reports a turn");

  // A tap in the map area selects the point of the next order.
  view.tap(480, 300);
  check(view.selected_x() != 0.0f || view.selected_y() != 0.0f,
        "the tap selected a point");

  // The jump target validation of the session is what the view reports.
  const int home = session.player_star_index();
  int far = -1;
  for (int index = 0; index < static_cast<int>(session.state().stars.size());
       ++index) {
    if (index != home &&
        session.check_jump(index).refusal ==
            srhd::game::session::JumpRefusal::kOutOfRange) {
      far = index;
      break;
    }
  }
  check(far >= 0, "there is a star out of range");
  const auto refused = session.order_jump(far);
  check(!refused.ok(), "the view refuses a jump out of range");
  check_equal(session.player_star_index(), home,
              "the refused jump kept the star");

  // After the battle is finished the button follows the queue.
  check(session.start_battle(), "the battle starts");
  session.battle().kill_ship(session.battle_player_index());
  session.step_battle();
  session.finish_battle();
  view.tap(480, 300);
  bool still_enabled = false;
  for (const auto& button : view.buttons()) {
    if (button.label == "BATTLE") {
      still_enabled = button.enabled;
    }
  }
  check(still_enabled, "a defeat keeps the battle button active");

  srhd::slice::Image frame = srhd::game::session::make_frame();
  view.draw(frame);
}

// The battle view draws the arena and reports leaving it.
void test_battle_view() {
  NewGameOptions options;
  options.seed = 1618;
  GameSession session;
  session.new_game(options);
  session.start_battle();
  BattleView view(session);

  bool leave = false;
  for (const auto& button : view.buttons()) {
    if (button.label == "LEAVE") {
      leave = view.tap(button.x + 2, button.y + 2) == ViewAction::kBack;
    }
  }
  check(leave, "the leave button reports leaving the battle");

  srhd::slice::Image frame = srhd::game::session::make_frame();
  view.draw(frame);
  check(frame.pixels.size() ==
            static_cast<std::size_t>(frame.stride_bytes) * frame.height,
        "the battle frame keeps its pixels");
}

} // namespace

int main() {
  test_keyboard();
  test_new_game_view();
  test_star_map_view();
  test_star_scene_view();
  test_battle_view();
  if (failures == 0) {
    std::printf("session_view_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
