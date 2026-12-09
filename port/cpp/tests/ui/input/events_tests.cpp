#include "srhd/ui/input/events.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace srhd::ui::input;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

Bounds box(std::int32_t left, std::int32_t top, std::int32_t right,
           std::int32_t bottom) {
  return Bounds{left, top, right, bottom};
}

std::size_t count(const std::vector<UiAction>& actions, UiActionKind kind) {
  std::size_t result = 0;
  for (const UiAction& action : actions) {
    if (action.kind == kind) {
      ++result;
    }
  }
  return result;
}

const UiAction* find(const std::vector<UiAction>& actions, UiActionKind kind) {
  for (const UiAction& action : actions) {
    if (action.kind == kind) {
      return &action;
    }
  }
  return nullptr;
}

} // namespace

int main() {
  check(TranslateVitaButton(VitaButton::kDPadUp) == VirtualKey::kUp,
        "D-pad up maps to up arrow");
  check(TranslateVitaButton(VitaButton::kDPadDown) == VirtualKey::kDown,
        "D-pad down maps to down arrow");
  check(TranslateVitaButton(VitaButton::kDPadLeft) == VirtualKey::kLeft,
        "D-pad left maps to left arrow");
  check(TranslateVitaButton(VitaButton::kDPadRight) == VirtualKey::kRight,
        "D-pad right maps to right arrow");
  check(TranslateVitaButton(VitaButton::kCross) == VirtualKey::kReturn,
        "Cross maps to Return");
  check(TranslateVitaButton(VitaButton::kCircle) == VirtualKey::kEscape,
        "Circle maps to Escape");
  check(TranslateVitaButton(VitaButton::kTriangle) == VirtualKey::kTab,
        "Triangle maps to Tab");
  check(TranslateVitaButton(VitaButton::kSquare) == VirtualKey::kSpace,
        "Square maps to Space");
  check(TranslateVitaButton(VitaButton::kL) == VirtualKey::kPrior,
        "L maps to Prior");
  check(TranslateVitaButton(VitaButton::kR) == VirtualKey::kNext,
        "R maps to Next");
  check(TranslateVitaButton(VitaButton::kStart) == VirtualKey::kF2,
        "Start maps to F2");
  check(TranslateVitaButton(VitaButton::kSelect) == VirtualKey::kF3,
        "Select maps to F3");

  UiInputState wheel_state;
  wheel_state.follow_mode_active = true;
  wheel_state.follow_mode = 1;
  const int expected_modes[] = {2, 3, 1, 3, 2, 1};
  const int deltas[] = {120, 120, 120, -120, -120, -120};

  ControlTree tree;
  const ControlTree::Id root = tree.add(Control{box(0, 0, 100, 100), true,
                                                false, false, false, false,
                                                "root", {}});
  const ControlTree::Id child = tree.add(Control{box(10, 10, 40, 40), true,
                                                 false, false, false, false,
                                                 "child", {}}, root);

  wheel_state.root = root;
  wheel_state.focused = child;
  for (std::size_t i = 0; i < 6; ++i) {
    UiEvent wheel;
    wheel.type = UiEventType::kWheel;
    wheel.delta = deltas[i];
    wheel.point = Point{20, 20};
    const auto actions = dispatch_window_message(tree, wheel_state, wheel);
    const UiAction* mode_action = find(actions, UiActionKind::kFollowModeChanged);
    check(mode_action != nullptr && mode_action->value == expected_modes[i],
          "wheel follow mode cycles 1 to 2 to 3 to 1 and back");
    check(wheel_state.follow_mode == expected_modes[i],
          "wheel follow mode state matches action");
  }
  check(next_follow_mode(1, 0) == 1, "zero wheel delta keeps follow mode");
  check(next_follow_mode(9, 120) == 1, "invalid follow mode normalizes");

  int focus_events = 0;
  tree.set_focused_control(ControlTree::kNoControl);
  tree.at(child).hooks.focus_gained = [&focus_events] { ++focus_events; };
  UiInputState key_state;
  key_state.root = root;
  key_state.focused = child;

  UiEvent tab;
  tab.type = UiEventType::kKeyDown;
  tab.virtual_key = VirtualKey::kTab;
  const auto tab_actions = dispatch_window_message(tree, key_state, tab);
  bool tab_on_focused = false;
  for (const UiAction& action : tab_actions) {
    tab_on_focused =
        tab_on_focused ||
        (action.kind == UiActionKind::kKeyDown && action.control == child &&
         action.value == static_cast<std::int32_t>(VirtualKey::kTab));
  }
  check(tab_on_focused, "Tab key down dispatches to focused control");
  check(focus_events == 1, "state-driven focus change fires hook once");

  UiEvent character;
  character.type = UiEventType::kChar;
  character.character = U'A';
  const auto char_actions = dispatch_window_message(tree, key_state, character);
  const UiAction* char_action = find(char_actions, UiActionKind::kCharacter);
  check(char_action != nullptr && char_action->control == child &&
            char_action->value == 0x41,
        "character dispatches to focused control");
  UiEvent space;
  space.type = UiEventType::kChar;
  space.character = U' ';
  check(find(dispatch_window_message(tree, key_state, space),
             UiActionKind::kCharacter) != nullptr,
        "space character is accepted");

  check(message_box_key(VirtualKey::kReturn, MessageBoxOptions::kOkCancel) ==
            MessageBoxResult::kAccept,
        "Return accepts OK/Cancel message box");
  check(message_box_key(VirtualKey::kEscape, MessageBoxOptions::kOkCancel) ==
            MessageBoxResult::kCancel,
        "Escape cancels OK/Cancel message box");
  check(message_box_key(VirtualKey::kN, MessageBoxOptions::kOkCancel) ==
            MessageBoxResult::kCancel,
        "N cancels OK/Cancel message box");
  check(message_box_key(VirtualKey::kY, MessageBoxOptions::kOkCancel) ==
            MessageBoxResult::kAccept,
        "Y accepts OK/Cancel message box");
  check(message_box_key(VirtualKey::kReturn, MessageBoxOptions::kCancel) ==
            MessageBoxResult::kCancel,
        "Return cancels cancel-only message box");

  UiInputState deferred_state;
  deferred_state.root = root;
  deferred_state.deferred_codes.push(7, true);
  deferred_state.deferred_codes.push(9, false);
  UiEvent move;
  move.type = UiEventType::kMove;
  move.point = Point{20, 20};
  const auto move_actions =
      dispatch_window_message(tree, deferred_state, move);
  check(count(move_actions, UiActionKind::kExecuteDeferredCode) == 2,
        "both deferred codes are emitted once per message");
  check(count(move_actions, UiActionKind::kReplayMouseMove) == 1,
        "refresh flag triggers exactly one mouse replay");
  check(deferred_state.deferred_codes.size() == 0, "deferred queue drained");
  const auto second_actions =
      dispatch_window_message(tree, deferred_state, move);
  check(count(second_actions, UiActionKind::kExecuteDeferredCode) == 0 &&
            count(second_actions, UiActionKind::kReplayMouseMove) == 0,
        "second message has no replay or deferred code");

  UiInputState warp_state;
  warp_state.root = root;
  warp_state.ignore_warp_mouse_move = true;
  warp_state.deferred_codes.push(3, false);
  const auto warp_actions = dispatch_window_message(tree, warp_state, move);
  check(warp_actions.empty() && !warp_state.ignore_warp_mouse_move &&
            warp_state.deferred_codes.size() == 1,
        "warp move is consumed without dispatching deferred code");

  return failures == 0 ? 0 : 1;
}
