#pragma once

#include "srhd/ui/input/events.hpp"

namespace srhd::ui {

// Which screen is shown and which row is selected.
struct MenuState {
  int screen = 0;
  int selected = 0;
};

// Applies a translated virtual key to the menu.  Up/Down wrap the selection,
// Left/Right move between screens and reset the selection.  Returns true when
// the state changed.
bool apply_menu_key(MenuState& state, input::VirtualKey key, int row_count,
                    int screen_count);

// Applies a raw UiEvent: key-down navigates like apply_menu_key, a wheel delta
// steps the selection.  Returns true when the state changed.
bool apply_ui_event(MenuState& state, const input::UiEvent& event, int row_count,
                    int screen_count);

} // namespace srhd::ui
