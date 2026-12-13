#include "srhd/game/session/views.hpp"

#include "srhd/game/arcade/camera.hpp"
#include "srhd/ui/text/compose.hpp"
#include "srhd/ui/text/font.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace srhd::game::session {
namespace {

using ui::Color;

constexpr Color kBackground{8, 10, 16, 255};
constexpr Color kBarColor{20, 24, 30, 255};
constexpr Color kButtonColor{44, 52, 66, 255};
constexpr Color kButtonDisabled{28, 32, 40, 255};
constexpr Color kButtonInk{235, 238, 242, 255};
constexpr Color kDisabledInk{110, 116, 126, 255};
constexpr Color kStarColor{220, 220, 200, 255};
constexpr Color kSelectedColor{255, 210, 90, 255};
constexpr Color kTargetColor{110, 200, 255, 255};
constexpr Color kHomeColor{120, 230, 140, 255};
constexpr Color kShipColor{120, 220, 255, 255};
constexpr Color kEnemyColor{240, 110, 110, 255};
constexpr Color kFieldColor{18, 22, 30, 255};
constexpr Color kFieldFocus{40, 56, 80, 255};
constexpr Color kTextInk{230, 232, 236, 255};

constexpr int kTopBar = 40;
constexpr int kBottomBar = 44;
constexpr int kButtonHeight = 34;
constexpr int kButtonGap = 8;

// The map area of the star map and the star scene.
constexpr int kMapLeft = 16;
constexpr int kMapTop = kTopBar + 8;
constexpr int kMapWidth = 928;
constexpr int kMapHeight = kFrameHeight - kTopBar - kBottomBar - 16;

Button make_button(std::string label, int x, int y, int w, bool enabled = true) {
  Button button;
  button.label = std::move(label);
  button.x = x;
  button.y = y;
  button.w = w;
  button.h = kButtonHeight;
  button.enabled = enabled;
  return button;
}

// Lays a row of buttons out along the bottom bar.
void layout_row(std::vector<Button>& buttons, int y, int total_width) {
  int x = kMapLeft;
  const int count = static_cast<int>(buttons.size());
  if (count == 0) {
    return;
  }
  const int width = (total_width - (count - 1) * kButtonGap) / count;
  for (int index = 0; index < count; ++index) {
    buttons[static_cast<std::size_t>(index)].x = x;
    buttons[static_cast<std::size_t>(index)].y = y;
    buttons[static_cast<std::size_t>(index)].w = width;
    x += width + kButtonGap;
  }
}

void draw_button(slice::Image& image, const Button& button) {
  ui::fill_rect(image, button.x, button.y, button.w, button.h,
                button.enabled ? kButtonColor : kButtonDisabled);
  const int scale = 2;
  const int text_width = ui::text_width(button.label, scale);
  const int text_height = ui::text_height(scale);
  ui::draw_text(image, button.label, button.x + (button.w - text_width) / 2,
                button.y + (button.h - text_height) / 2, scale,
                button.enabled ? kButtonInk : kDisabledInk);
}

void draw_buttons(slice::Image& image, const std::vector<Button>& buttons) {
  for (const Button& button : buttons) {
    draw_button(image, button);
  }
}

void draw_top_bar(slice::Image& image, std::string_view title,
                  std::string_view right) {
  ui::fill_rect(image, 0, 0, kFrameWidth, kTopBar, kBarColor);
  ui::draw_text(image, title, 12, 12, 2, kTextInk);
  const int width = ui::text_width(right, 2);
  ui::draw_text(image, right, kFrameWidth - width - 12, 12, 2, kTextInk);
}

void draw_point(slice::Image& image, int x, int y, int size, const Color& color) {
  ui::fill_rect(image, x - size / 2, y - size / 2, size, size, color);
}

bool parse_seed(const std::string& text, std::uint32_t& out) {
  if (text.empty()) {
    return false;
  }
  std::uint32_t value = 0;
  for (const char character : text) {
    if (character < '0' || character > '9') {
      return false;
    }
    const std::uint32_t digit = static_cast<std::uint32_t>(character - '0');
    if (value > (0xFFFFFFFFu - digit) / 10u) {
      return false;
    }
    value = value * 10u + digit;
  }
  out = value;
  return true;
}

} // namespace

slice::Image make_frame() {
  slice::Image image;
  image.width = kFrameWidth;
  image.height = kFrameHeight;
  image.stride_bytes = kFrameWidth * 4;
  image.format = slice::PixelFormat::kBgra8888;
  image.pixels.assign(static_cast<std::size_t>(image.stride_bytes) * image.height,
                      0);
  return image;
}

// --- NewGameView -----------------------------------------------------------

NewGameView::NewGameView() { rebuild_buttons(); }

void NewGameView::open() {
  name_.clear();
  seed_text_.clear();
  field_ = Field::kName;
  keyboard_.open({}, AsciiKeyboard::kMaxLength);
  rebuild_buttons();
}

void NewGameView::set_field(Field field) {
  field_ = field;
  rebuild_buttons();
}

void NewGameView::toggle_field() {
  set_field(field_ == Field::kName ? Field::kSeed : Field::kName);
}

void NewGameView::set_name(std::string value) { name_ = std::move(value); }

void NewGameView::set_seed_text(std::string value) {
  // The seed field takes digits only; anything else is dropped.
  std::string digits;
  for (const char character : value) {
    if (character >= '0' && character <= '9') {
      digits.push_back(character);
    }
  }
  seed_text_ = std::move(digits);
}

NewGameOptions NewGameView::options() const {
  NewGameOptions options;
  options.player_name.clear();
  for (const char character : name_) {
    options.player_name.push_back(static_cast<char16_t>(
        static_cast<unsigned char>(character)));
  }
  std::uint32_t seed = 0;
  options.seed = parse_seed(seed_text_, seed) ? seed : 123456;
  return options;
}

void NewGameView::rebuild_buttons() {
  buttons_.clear();
  buttons_.push_back(make_button("NAME", kMapLeft, 96, 200));
  buttons_.push_back(make_button("SEED", kMapLeft + 208, 96, 200));
  buttons_.push_back(make_button("START", kFrameWidth - 216, 96, 200));
  buttons_.push_back(make_button("BACK", kFrameWidth - 216, 140, 200));
}

ViewAction NewGameView::tap(int x, int y) {
  // The keyboard has the lower part of the screen; a tap there types.
  if (keyboard_.is_open() && y >= AsciiKeyboard::kKeysTop - 72) {
    KeyboardResult result = KeyboardResult::kNone;
    if (!keyboard_.tap(x, y, result)) {
      return ViewAction::kNone;
    }
    if (result == KeyboardResult::kSubmitted) {
      return ViewAction::kStartGame;
    }
    if (result == KeyboardResult::kCancelled) {
      return ViewAction::kBack;
    }
    // The typed text goes into the focused field; the seed takes digits only.
    const std::string typed = keyboard_.text();
    if (field_ == Field::kName) {
      set_name(typed);
    } else {
      set_seed_text(typed);
    }
    return ViewAction::kNone;
  }
  for (const Button& button : buttons_) {
    if (!button.contains(x, y)) {
      continue;
    }
    if (button.label == "NAME") {
      set_field(Field::kName);
      keyboard_.open(name_, AsciiKeyboard::kMaxLength);
    } else if (button.label == "SEED") {
      set_field(Field::kSeed);
      keyboard_.open(seed_text_, AsciiKeyboard::kMaxLength);
    } else if (button.label == "START") {
      return ViewAction::kStartGame;
    } else if (button.label == "BACK") {
      return ViewAction::kBack;
    }
    return ViewAction::kNone;
  }
  return ViewAction::kNone;
}

void NewGameView::draw(slice::Image& image) const {
  ui::fill_rect(image, 0, 0, kFrameWidth, kFrameHeight, kBackground);
  draw_top_bar(image, "NEW GAME", "73 STARS");
  ui::draw_text(image, "NAME", kMapLeft, 60, 2, kTextInk);
  ui::fill_rect(image, kMapLeft, 136, 400, 40,
                field_ == Field::kName ? kFieldFocus : kFieldColor);
  ui::draw_text(image, name_.empty() ? "_" : name_, kMapLeft + 8, 148, 2,
                kTextInk);
  ui::draw_text(image, "SEED", kMapLeft + 408, 60, 2, kTextInk);
  ui::fill_rect(image, kMapLeft + 408, 136, 300, 40,
                field_ == Field::kSeed ? kFieldFocus : kFieldColor);
  ui::draw_text(image, seed_text_.empty() ? "123456" : seed_text_,
                kMapLeft + 416, 148, 2,
                seed_text_.empty() ? kDisabledInk : kTextInk);
  ui::draw_text(image, "FIXED: 73 STARS, 20 SECTORS, HUMAN", kMapLeft, 190, 1,
                kDisabledInk);
  draw_buttons(image, buttons_);
  keyboard_.draw(image);
}

// --- StarMapView -----------------------------------------------------------

StarMapView::StarMapView(GameSession& session) : session_(session) {
  rebuild_buttons();
}

void StarMapView::star_screen(int index, int& x, int& y) const {
  const auto& stars = session_.state().stars;
  if (index < 0 || static_cast<std::size_t>(index) >= stars.size()) {
    x = kMapLeft;
    y = kMapTop;
    return;
  }
  const script_fun::StarInfo& star =
      stars[static_cast<std::size_t>(index)];
  // The generated galaxy spans 145x100 units; the map area holds it.
  x = kMapLeft + 8 +
      static_cast<int>(static_cast<double>(star.x) / 145.0 * (kMapWidth - 16));
  y = kMapTop + 8 +
      static_cast<int>(static_cast<double>(star.y) / 100.0 * (kMapHeight - 16));
}

bool StarMapView::star_point(int index, int& x, int& y) const {
  const auto& stars = session_.state().stars;
  if (index < 0 || static_cast<std::size_t>(index) >= stars.size()) {
    return false;
  }
  star_screen(index, x, y);
  return true;
}

int StarMapView::star_at(int x, int y) const {
  const int count = static_cast<int>(session_.state().stars.size());
  int best = -1;
  int best_distance = 12 * 12;
  for (int index = 0; index < count; ++index) {
    int sx = 0;
    int sy = 0;
    star_screen(index, sx, sy);
    const int dx = sx - x;
    const int dy = sy - y;
    const int distance = dx * dx + dy * dy;
    if (distance <= best_distance) {
      best_distance = distance;
      best = index;
    }
  }
  return best;
}

void StarMapView::rebuild_buttons() {
  buttons_.clear();
  buttons_.push_back(make_button("ENTER STAR", 0, 0, 0));
  buttons_.push_back(make_button("SET JUMP", 0, 0, 0));
  buttons_.push_back(make_button("BACK", 0, 0, 0));
  layout_row(buttons_, kFrameHeight - kBottomBar + 5, kMapWidth);
}

ViewAction StarMapView::tap(int x, int y) {
  for (const Button& button : buttons_) {
    if (!button.contains(x, y)) {
      continue;
    }
    if (button.label == "ENTER STAR") {
      return ViewAction::kEnterStar;
    }
    if (button.label == "SET JUMP") {
      session_.set_jump_target_star(session_.selected_star());
      return ViewAction::kNone;
    }
    if (button.label == "BACK") {
      return ViewAction::kBack;
    }
  }
  const int star = star_at(x, y);
  if (star >= 0) {
    session_.select_star(star);
  }
  return ViewAction::kNone;
}

void StarMapView::draw(slice::Image& image) const {
  ui::fill_rect(image, 0, 0, kFrameWidth, kFrameHeight, kBackground);
  const std::string turn =
      "TURN " + std::to_string(session_.runtime().galaxy.current_turn);
  draw_top_bar(image, "STAR MAP", turn);

  const int count = static_cast<int>(session_.state().stars.size());
  const int home = session_.player_star_index();
  for (int index = 0; index < count; ++index) {
    int sx = 0;
    int sy = 0;
    star_screen(index, sx, sy);
    Color color = kStarColor;
    int size = 4;
    if (index == home) {
      color = kHomeColor;
      size = 8;
    }
    if (index == session_.jump_target_star()) {
      color = kTargetColor;
      size = 8;
    }
    if (index == session_.selected_star()) {
      color = kSelectedColor;
      size = 10;
    }
    draw_point(image, sx, sy, size, color);
  }

  // The HUD line: the selected star, the jump target and the ship.
  const auto& stars = session_.state().stars;
  std::string hud = "SELECTED ";
  if (session_.selected_star() >= 0 &&
      static_cast<std::size_t>(session_.selected_star()) < stars.size()) {
    hud += std::to_string(session_.selected_star());
  }
  hud += "  JUMP TARGET ";
  hud += session_.jump_target_star() >= 0
             ? std::to_string(session_.jump_target_star())
             : std::string("NONE");
  if (home >= 0) {
    hud += "  SHIP IN ";
    hud += std::to_string(home);
  }
  ui::draw_text(image, hud, kMapLeft, kFrameHeight - kBottomBar - 20, 1,
                kTextInk);
  draw_buttons(image, buttons_);
}

// --- StarSceneView ---------------------------------------------------------

StarSceneView::StarSceneView(GameSession& session) : session_(session) {
  rebuild_buttons();
}

void StarSceneView::system_to_screen(float x, float y, int& screen_x,
                                     int& screen_y) const {
  // The star sits in the middle of the map area; the system spans 2000 units.
  constexpr float kSystemHalf = 1000.0f;
  screen_x = kMapLeft + kMapWidth / 2 +
             static_cast<int>(x / kSystemHalf * (kMapWidth / 2 - 8));
  screen_y = kMapTop + kMapHeight / 2 +
             static_cast<int>(y / kSystemHalf * (kMapHeight / 2 - 8));
}

void StarSceneView::screen_to_system(int screen_x, int screen_y, float& x,
                                     float& y) const {
  constexpr float kSystemHalf = 1000.0f;
  x = static_cast<float>(screen_x - (kMapLeft + kMapWidth / 2)) /
      static_cast<float>(kMapWidth / 2 - 8) * kSystemHalf;
  y = static_cast<float>(screen_y - (kMapTop + kMapHeight / 2)) /
      static_cast<float>(kMapHeight / 2 - 8) * kSystemHalf;
}

void StarSceneView::select_point(float x, float y) {
  selected_x_ = x;
  selected_y_ = y;
}

void StarSceneView::rebuild_buttons() {
  buttons_.clear();
  buttons_.push_back(make_button("MOVE", 0, 0, 0));
  buttons_.push_back(make_button("JUMP", 0, 0, 0));
  buttons_.push_back(
      make_button("BATTLE", 0, 0, 0, session_.battle_available()));
  buttons_.push_back(make_button("END TURN", 0, 0, 0));
  buttons_.push_back(make_button("SAVE", 0, 0, 0, session_.can_save()));
  buttons_.push_back(make_button("LOAD", 0, 0, 0));
  buttons_.push_back(make_button("TO MAP", 0, 0, 0));
  layout_row(buttons_, kFrameHeight - kBottomBar + 5, kMapWidth);
}

ViewAction StarSceneView::tap(int x, int y) {
  rebuild_buttons();
  for (const Button& button : buttons_) {
    if (!button.contains(x, y)) {
      continue;
    }
    if (button.label == "MOVE") {
      return ViewAction::kMove;
    }
    if (button.label == "JUMP") {
      return ViewAction::kJump;
    }
    if (button.label == "BATTLE") {
      return button.enabled ? ViewAction::kBattle : ViewAction::kNone;
    }
    if (button.label == "END TURN") {
      return ViewAction::kEndTurn;
    }
    if (button.label == "SAVE") {
      return button.enabled ? ViewAction::kSave : ViewAction::kNone;
    }
    if (button.label == "LOAD") {
      return ViewAction::kLoad;
    }
    if (button.label == "TO MAP") {
      return ViewAction::kBack;
    }
  }
  // A tap in the map area selects the point the orders use.
  if (y >= kMapTop && y < kMapTop + kMapHeight) {
    float system_x = 0.0f;
    float system_y = 0.0f;
    screen_to_system(x, y, system_x, system_y);
    select_point(system_x, system_y);
  }
  return ViewAction::kNone;
}

void StarSceneView::draw(slice::Image& image) const {
  ui::fill_rect(image, 0, 0, kFrameWidth, kFrameHeight, kBackground);
  const std::string turn =
      "TURN " + std::to_string(session_.runtime().galaxy.current_turn);
  draw_top_bar(image, "STAR SCENE", turn);

  // The star in the middle and the player ship around it.
  int star_x = 0;
  int star_y = 0;
  system_to_screen(0.0f, 0.0f, star_x, star_y);
  ui::fill_rect(image, star_x - 12, star_y - 12, 24, 24, kSelectedColor);

  const script_fun::ShipInfo* ship = session_.player();
  if (ship != nullptr) {
    int ship_x = 0;
    int ship_y = 0;
    system_to_screen(static_cast<float>(ship->x), static_cast<float>(ship->y),
                     ship_x, ship_y);
    draw_point(image, ship_x, ship_y, 10, kShipColor);
    // The pending order: the destination of a move.
    if (ship->order == script_fun::k_order_move) {
      int target_x = 0;
      int target_y = 0;
      system_to_screen(ship->order_destination_x, ship->order_destination_y,
                       target_x, target_y);
      draw_point(image, target_x, target_y, 6, kTargetColor);
    }
  }
  // The point the next order uses.
  int point_x = 0;
  int point_y = 0;
  system_to_screen(selected_x_, selected_y_, point_x, point_y);
  draw_point(image, point_x, point_y, 6, kHomeColor);

  std::string hud = "SHIP ";
  if (ship != nullptr) {
    hud += std::to_string(ship->x) + "," + std::to_string(ship->y);
    hud += "  FUEL " + std::to_string(ship->fuel);
    hud += "  RANGE " + std::to_string(ship->jump_range);
    hud += "  MONEY " + std::to_string(ship->money);
    if (ship->in_hyperspace) {
      hud += "  HYPERSPACE " + std::to_string(session_.jump_days_remaining());
    }
  }
  ui::draw_text(image, hud, kMapLeft, kFrameHeight - kBottomBar - 34, 1,
                kTextInk);
  std::string jump = "JUMP TARGET ";
  jump += session_.jump_target_star() >= 0
              ? std::to_string(session_.jump_target_star())
              : std::string("NONE");
  jump += session_.player_star_day_prepared() ? "  DAY READY" : "  DAY PENDING";
  ui::draw_text(image, jump, kMapLeft, kFrameHeight - kBottomBar - 20, 1,
                kTextInk);
  if (!status_.empty()) {
    ui::draw_text(image, status_, kMapLeft, kMapTop, 1, kSelectedColor);
  }
  draw_buttons(image, buttons_);
}

// --- BattleView ------------------------------------------------------------

BattleView::BattleView(GameSession& session) : session_(session) {
  rebuild_buttons();
}

void BattleView::rebuild_buttons() {
  buttons_.clear();
  buttons_.push_back(make_button("LEAVE", kFrameWidth - 136, kTopBar + 8, 120));
}

ViewAction BattleView::tap(int x, int y) {
  for (const Button& button : buttons_) {
    if (button.contains(x, y)) {
      return ViewAction::kBack;
    }
  }
  return ViewAction::kNone;
}

void BattleView::draw(slice::Image& image) const {
  ui::fill_rect(image, 0, 0, kFrameWidth, kFrameHeight, kBackground);
  const std::string turn =
      "TURN " + std::to_string(session_.runtime().galaxy.current_turn);
  draw_top_bar(image, "BATTLE", turn);

  const arcade::World& world = session_.battle();
  // The camera looks at the sphere from the position of the ship the
  // front-end flies.
  arcade::ArcadeCamera camera;
  const int player_index = session_.battle_player_index();
  if (player_index >= 0 &&
      static_cast<std::size_t>(player_index) < world.ships().size()) {
    const arcade::Ship& player =
        world.ships()[static_cast<std::size_t>(player_index)];
    camera.longitude = player.state.longitude;
    camera.polar = player.state.polar;
  }
  for (const arcade::Ship& ship : world.ships()) {
    if (!ship.alive) {
      continue;
    }
    double screen_x = 0.0;
    double screen_y = 0.0;
    if (!arcade::project_point(camera, ship.state.longitude, ship.state.polar,
                               world.config().sphere_radius, screen_x,
                               screen_y)) {
      continue;
    }
    draw_point(image, static_cast<int>(screen_x), static_cast<int>(screen_y),
               ship.is_player ? 12 : 10,
               ship.team == 0 ? kShipColor : kEnemyColor);
  }
  for (const arcade::Projectile& projectile : world.projectiles()) {
    if (!projectile.active) {
      continue;
    }
    double screen_x = 0.0;
    double screen_y = 0.0;
    if (!arcade::project_point(camera, projectile.state.longitude,
                               projectile.state.polar,
                               world.config().sphere_radius, screen_x,
                               screen_y)) {
      continue;
    }
    draw_point(image, static_cast<int>(screen_x), static_cast<int>(screen_y), 4,
               kSelectedColor);
  }

  std::string hud = "HOSTILES " + std::to_string(world.hostiles_alive(0));
  if (session_.battle_used_demo_arena()) {
    hud += "  DEMO ARENA";
  } else {
    hud += "  MAP LOADED";
  }
  ui::draw_text(image, hud, kMapLeft, kFrameHeight - kBottomBar - 20, 1,
                kTextInk);
  const char* phase = "FIGHT";
  switch (world.phase()) {
  case arcade::ArcadePhase::kVictory:
    phase = "VICTORY";
    break;
  case arcade::ArcadePhase::kDefeat:
    phase = "DEFEAT";
    break;
  case arcade::ArcadePhase::kReachedExit:
    phase = "EXIT";
    break;
  case arcade::ArcadePhase::kBattle:
    break;
  }
  ui::draw_text(image, phase, kMapLeft, kMapTop, 2, kSelectedColor);
  draw_buttons(image, buttons_);
}

} // namespace srhd::game::session
