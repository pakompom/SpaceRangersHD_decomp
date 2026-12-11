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

bool apply_ui_event(MenuState& state, const input::UiEvent& event, int row_count,
                    int screen_count) {
  if (event.type == input::UiEventType::kKeyDown) {
    return apply_menu_key(state, event.virtual_key, row_count, screen_count);
  }
  if (event.type == input::UiEventType::kWheel) {
    if (event.delta == 0) {
      return false;
    }
    state.selected =
        step_selection(state.selected, event.delta > 0 ? 1 : -1, row_count);
    return true;
  }
  return false;
}

} // namespace srhd::ui
