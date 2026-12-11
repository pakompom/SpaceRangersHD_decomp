#include "srhd/ui/menu/menu.hpp"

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
}

} // namespace

int main() {
  run();
  if (failures == 0) {
    std::printf("menu_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
