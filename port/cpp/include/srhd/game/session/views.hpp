#pragma once

#include "srhd/game/session/ascii_keyboard.hpp"
#include "srhd/game/session/game_session.hpp"
#include "srhd/slice_contract.hpp"
#include "srhd/ui/overlay/overlay.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace srhd::game::session {

// The 960x544 BGRA frame the front-end draws into.  It is a plain CPU image:
// the views fill it, the binary uploads it through GxmRenderer.
constexpr int kFrameWidth = 960;
constexpr int kFrameHeight = 544;

slice::Image make_frame();

// The buttons of a view, in the order they are drawn.  The front-end maps the
// pad and the touch onto them; the tests drive them by name.
struct Button {
  std::string label;
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;
  bool enabled = true;

  bool contains(int px, int py) const noexcept {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

// What a view asks the front-end to do next.
enum class ViewAction : std::uint8_t {
  kNone = 0,
  kStartGame = 1,
  kBack = 2,
  kEnterStar = 3,
  kMove = 4,
  kJump = 5,
  kEndTurn = 6,
  kBattle = 7,
  kSave = 8,
  kLoad = 9,
};

// The New Game screen: the name field, the seed field and the keyboard.  The
// slice fixes every other parameter of the game.
class NewGameView {
 public:
  enum class Field : std::uint8_t { kName = 0, kSeed = 1 };

  NewGameView();

  void open();
  Field field() const noexcept { return field_; }
  void set_field(Field field);
  // Switches the field the keyboard types into; the seed field only takes
  // digits.
  void toggle_field();

  const std::string& name() const noexcept { return name_; }
  const std::string& seed_text() const noexcept { return seed_text_; }
  void set_name(std::string value);
  void set_seed_text(std::string value);

  // The options the session is started with: an empty name falls back to the
  // default, an empty seed to the fixed seed of the slice.
  NewGameOptions options() const;

  const std::vector<Button>& buttons() const noexcept { return buttons_; }
  // Handles a tap; returns the action the front-end should take.
  ViewAction tap(int x, int y);
  void draw(slice::Image& image) const;

  AsciiKeyboard& keyboard() noexcept { return keyboard_; }
  const AsciiKeyboard& keyboard() const noexcept { return keyboard_; }

 private:
  void rebuild_buttons();

  std::string name_;
  std::string seed_text_;
  Field field_ = Field::kName;
  std::vector<Button> buttons_;
  AsciiKeyboard keyboard_;
};

// The star map: the generated stars as points, the selection, the jump target
// and the buttons.
class StarMapView {
 public:
  explicit StarMapView(GameSession& session);

  const std::vector<Button>& buttons() const noexcept { return buttons_; }
  ViewAction tap(int x, int y);
  // The star under a screen point, -1 when the point is not on a star.
  int star_at(int x, int y) const;
  // The screen point of a star; false when the index is not a star.
  bool star_point(int index, int& x, int& y) const;
  void draw(slice::Image& image) const;

 private:
  void rebuild_buttons();
  // Maps a generated star to its screen point.
  void star_screen(int index, int& x, int& y) const;

  GameSession& session_;
  std::vector<Button> buttons_;
};

// The star scene: the star, the player ship, the point selection and the
// orders.
class StarSceneView {
 public:
  explicit StarSceneView(GameSession& session);

  const std::vector<Button>& buttons() const noexcept { return buttons_; }
  ViewAction tap(int x, int y);
  void draw(slice::Image& image) const;
  // The point the last tap selected in system coordinates.
  float selected_x() const noexcept { return selected_x_; }
  float selected_y() const noexcept { return selected_y_; }
  void select_point(float x, float y);
  const std::string& status() const noexcept { return status_; }
  void set_status(std::string status) { status_ = std::move(status); }

 private:
  void rebuild_buttons();
  void system_to_screen(float x, float y, int& screen_x, int& screen_y) const;
  void screen_to_system(int screen_x, int screen_y, float& x, float& y) const;

  GameSession& session_;
  std::vector<Button> buttons_;
  float selected_x_ = 0.0f;
  float selected_y_ = 0.0f;
  std::string status_;
};

// The battle view: the arena, the ships and the HUD.
class BattleView {
 public:
  explicit BattleView(GameSession& session);

  const std::vector<Button>& buttons() const noexcept { return buttons_; }
  ViewAction tap(int x, int y);
  // Draws the frame; the camera follows the ship the front-end flies.
  void draw(slice::Image& image) const;

 private:
  void rebuild_buttons();

  GameSession& session_;
  std::vector<Button> buttons_;
};

} // namespace srhd::game::session
