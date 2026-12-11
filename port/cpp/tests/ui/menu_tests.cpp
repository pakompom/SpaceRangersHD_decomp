#include "srhd/ui/menu/menu.hpp"
#include "srhd/ui/input/screens.hpp"

#include <cstdio>

namespace {

int failures = 0;

void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}

using srhd::ui::apply_menu_key;
using srhd::ui::input::VirtualKey;
using srhd::ui::MenuState;

void run() {
  MenuState state;
  check(apply_menu_key(state, VirtualKey::kDown, 3, 3), "down changes the menu");
  check(state.selected == 1, "down moves the selection");
  apply_menu_key(state, VirtualKey::kDown, 3, 3);
  apply_menu_key(state, VirtualKey::kDown, 3, 3);
  check(state.selected == 0, "the selection wraps");
  apply_menu_key(state, VirtualKey::kUp, 3, 3);
  check(state.selected == 2, "up wraps backward");

  apply_menu_key(state, VirtualKey::kRight, 3, 3);
  check(state.screen == 1 && state.selected == 0,
        "right changes screen and resets selection");
  apply_menu_key(state, VirtualKey::kLeft, 3, 3);
  check(state.screen == 0, "left returns to the first screen");
  check(!apply_menu_key(state, VirtualKey::kLeft, 3, 3),
        "left at the first screen does not change");
  check(!apply_menu_key(state, VirtualKey::kReturn, 3, 3),
        "return is not a navigation key");

  srhd::ui::input::UiEvent wheel;
  wheel.type = srhd::ui::input::UiEventType::kWheel;
  wheel.delta = 1;
  MenuState wheel_state;
  check(srhd::ui::apply_ui_event(wheel_state, wheel, 3, 3),
        "a wheel event changes the menu");
  check(wheel_state.selected == 1, "the wheel steps the selection");
  wheel.delta = -1;
  check(srhd::ui::apply_ui_event(wheel_state, wheel, 3, 3),
        "a negative wheel changes the menu");
  check(wheel_state.selected == 0, "the negative wheel steps back");

  srhd::ui::input::ScreenRegistry registry;
  using srhd::ui::input::GameScreenId;
  registry.register_screen(GameScreenId::kHangar);
  registry.register_screen(GameScreenId::kEquipmentShop);
  registry.register_screen(GameScreenId::kStarMap);
  srhd::ui::input::ScreenState screen_state;
  screen_state.requested = GameScreenId::kHangar;
  const auto visits = srhd::ui::input::run_main_screen_state_loop(
      registry, screen_state,
      [](srhd::ui::input::ScreenLoop& loop,
         srhd::ui::input::ScreenState& current) {
        switch (loop.id) {
          case GameScreenId::kHangar:
            current.requested = GameScreenId::kEquipmentShop;
            break;
          case GameScreenId::kEquipmentShop:
            current.requested = GameScreenId::kStarMap;
            break;
          default:
            current.exit_screen_loop = true;
            break;
        }
      });
  check(visits.size() == 3, "the screen loop visits three screens");
  if (visits.size() == 3) {
    check(visits[0].id == GameScreenId::kHangar &&
              visits[1].id == GameScreenId::kEquipmentShop &&
              visits[2].id == GameScreenId::kStarMap,
          "the screen loop follows the requested order");
  }
}

} // namespace

int main() {
  run();
  if (failures == 0) {
    std::printf("menu_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
