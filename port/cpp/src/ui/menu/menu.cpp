#include "srhd/ui/menu/menu.hpp"

#include "srhd/ui/screens/screens.hpp"

#include <algorithm>

namespace srhd::ui {

bool apply_menu_key(MenuState& state, input::VirtualKey key, int row_count,
                    int screen_count) {
  switch (key) {
    case input::VirtualKey::kUp:
      state.selected = step_selection(state.selected, -1, row_count);
      return true;
    case input::VirtualKey::kDown:
      state.selected = step_selection(state.selected, 1, row_count);
      return true;
    case input::VirtualKey::kLeft: {
      const int next = std::max(0, state.screen - 1);
      if (next == state.screen) {
        return false;
      }
      state.screen = next;
      state.selected = 0;
      return true;
    }
    case input::VirtualKey::kRight: {
      const int next = std::min(std::max(0, screen_count - 1), state.screen + 1);
      if (next == state.screen) {
        return false;
      }
      state.screen = next;
      state.selected = 0;
      return true;
    }
    default:
      return false;
  }
}

} // namespace srhd::ui
