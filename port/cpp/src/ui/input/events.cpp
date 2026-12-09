#include "srhd/ui/input/events.hpp"

#include <utility>

namespace srhd::ui::input {

namespace {

constexpr std::int32_t kWheelDelta = 120;

void append_action(std::vector<UiAction>& actions, UiActionKind kind,
                   ControlTree::Id control, Point point,
                   std::uint32_t key_state, std::int32_t value = 0) {
  UiAction action;
  action.kind = kind;
  action.control = control;
  action.point = point;
  action.key_state = key_state;
  action.value = value;
  actions.push_back(action);
}

void collect_hit_controls(const ControlTree& tree, ControlTree::Id id,
                          Point point, std::vector<ControlTree::Id>& result) {
  if (!tree.contains_point(id, point)) {
    return;
  }
  result.push_back(id);
  for (std::size_t index = 0; index < tree.child_count(id); ++index) {
    collect_hit_controls(tree, tree.child_at(id, index), point, result);
  }
}

void collect_subtree(const ControlTree& tree, ControlTree::Id id,
                     std::vector<ControlTree::Id>& result) {
  if (!tree.valid(id)) {
    return;
  }
  result.push_back(id);
  for (std::size_t index = 0; index < tree.child_count(id); ++index) {
    collect_subtree(tree, tree.child_at(id, index), result);
  }
}

void process_move(ControlTree& tree, UiInputState& state, Point point,
                  std::uint32_t key_state, std::vector<UiAction>& actions) {
  std::vector<ControlTree::Id> controls;
  collect_subtree(tree, state.root, controls);

  for (ControlTree::Id id : controls) {
    Control& control = tree.at(id);
    if (control.mouse_inside &&
        (!control.active || !tree.contains_point(id, point))) {
      control.mouse_inside = false;
      append_action(actions, UiActionKind::kMouseLeave, id, point, key_state);
      if (tree.hovered_control() == id) {
        tree.set_hovered_control(ControlTree::kNoControl);
      }
    }
  }

  if (tree.valid(state.focused)) {
    append_action(actions, UiActionKind::kMouseMove, state.focused, point,
                  key_state);
  }

  for (ControlTree::Id id : controls) {
    if (!tree.contains_point(id, point)) {
      continue;
    }
    Control& control = tree.at(id);
    if (!control.mouse_inside) {
      control.mouse_inside = true;
      append_action(actions, UiActionKind::kMouseEnter, id, point, key_state);
    }
    append_action(actions, UiActionKind::kMouseMove, id, point, key_state);
  }

  state.root_mouse_inside = tree.contains_point(state.root, point);
  state.hovered = tree.hovered_control();
  if (state.root_mouse_inside) {
    const ControlTree::Id deepest =
        tree.find_deepest_child_at_point(state.root, point);
    tree.set_hovered_control(deepest);
  } else {
    tree.set_hovered_control(ControlTree::kNoControl);
  }
  state.hovered = tree.hovered_control();
}

void dispatch_mouse_button(ControlTree& tree, UiInputState& state,
                           const UiEvent& event, UiActionKind kind,
                           std::vector<UiAction>& actions, bool include_focused,
                           bool include_root) {
  if (include_focused && tree.valid(state.focused)) {
    append_action(actions, kind, state.focused, event.point, event.key_state,
                  static_cast<std::int32_t>(state.focused));
  }
  if (!include_root || !tree.contains_point(state.root, event.point)) {
    return;
  }
  std::vector<ControlTree::Id> hits;
  collect_hit_controls(tree, state.root, event.point, hits);
  for (ControlTree::Id id : hits) {
    append_action(actions, kind, id, event.point, event.key_state,
                  static_cast<std::int32_t>(id));
  }
}

void dispatch_key(const ControlTree& tree, UiInputState& state,
                  UiActionKind kind, const UiEvent& event,
                  std::vector<UiAction>& actions, bool include_focused) {
  std::vector<ControlTree::Id> controls;
  collect_subtree(tree, state.root, controls);
  for (ControlTree::Id id : controls) {
    append_action(actions, kind, id, event.point, event.key_state,
                  static_cast<std::int32_t>(event.virtual_key));
  }
  if (include_focused && tree.valid(state.focused)) {
    append_action(actions, kind, state.focused, event.point, event.key_state,
                  static_cast<std::int32_t>(event.virtual_key));
  }
}

} // namespace

VirtualKey TranslateVitaButton(VitaButton button) noexcept {
  switch (button) {
  case VitaButton::kDPadUp:
    return VirtualKey::kUp;
  case VitaButton::kDPadDown:
    return VirtualKey::kDown;
  case VitaButton::kDPadLeft:
    return VirtualKey::kLeft;
  case VitaButton::kDPadRight:
    return VirtualKey::kRight;
  case VitaButton::kCross:
    return VirtualKey::kReturn;
  case VitaButton::kCircle:
    return VirtualKey::kEscape;
  case VitaButton::kTriangle:
    return VirtualKey::kTab;
  case VitaButton::kSquare:
    return VirtualKey::kSpace;
  case VitaButton::kL:
    return VirtualKey::kPrior;
  case VitaButton::kR:
    return VirtualKey::kNext;
  case VitaButton::kStart:
    return VirtualKey::kF2;
  case VitaButton::kSelect:
    return VirtualKey::kF3;
  }
  return VirtualKey::kNone;
}

int next_follow_mode(int current, int delta) noexcept {
  if (current < 1 || current > 3) {
    return 1;
  }
  if (delta == kWheelDelta) {
    return current == 3 ? 1 : current + 1;
  }
  if (delta == -kWheelDelta) {
    return current == 1 ? 3 : current - 1;
  }
  return current;
}

MessageBoxResult message_box_key(VirtualKey key,
                                 MessageBoxOptions options) noexcept {
  const bool has_ok = (static_cast<std::uint8_t>(options) &
                       static_cast<std::uint8_t>(MessageBoxOptions::kOk)) != 0;
  const bool has_cancel =
      (static_cast<std::uint8_t>(options) &
       static_cast<std::uint8_t>(MessageBoxOptions::kCancel)) != 0;
  if (has_cancel &&
      (key == VirtualKey::kEscape || key == VirtualKey::kN ||
       (key == VirtualKey::kReturn && !has_ok))) {
    return MessageBoxResult::kCancel;
  }
  if (has_ok && (key == VirtualKey::kReturn || key == VirtualKey::kY)) {
    return MessageBoxResult::kAccept;
  }
  return MessageBoxResult::kNone;
}

void DeferredCodeQueue::push(Code code, bool refresh_mouse) {
  blocks_.push_back(code);
  refresh_mouse_ = refresh_mouse_ || refresh_mouse;
}

std::size_t DeferredCodeQueue::size() const noexcept {
  return blocks_.size();
}

std::vector<DeferredCodeQueue::Code> DeferredCodeQueue::drain(
    bool& refresh_mouse) {
  std::vector<Code> result;
  result.swap(blocks_);
  refresh_mouse = refresh_mouse_;
  refresh_mouse_ = false;
  return result;
}

std::vector<UiAction> dispatch_window_message(ControlTree& tree,
                                              UiInputState& state,
                                              const UiEvent& event) {
  std::vector<UiAction> actions;

  if (event.type == UiEventType::kMove) {
    state.last_mouse_position = event.point;
    if (state.ignore_warp_mouse_move) {
      state.ignore_warp_mouse_move = false;
      return actions;
    }
  }

  if (tree.focused_control() != state.focused) {
    tree.set_focused_control(state.focused);
  }
  if (tree.hovered_control() != state.hovered) {
    tree.set_hovered_control(state.hovered);
  }

  switch (event.type) {
  case UiEventType::kMove:
    process_move(tree, state, event.point, event.key_state, actions);
    break;
  case UiEventType::kLeftDown:
    dispatch_mouse_button(tree, state, event, UiActionKind::kLeftDown, actions,
                          false, true);
    break;
  case UiEventType::kLeftUp:
    dispatch_mouse_button(tree, state, event, UiActionKind::kLeftUp, actions,
                          true, true);
    break;
  case UiEventType::kRightDown:
    dispatch_mouse_button(tree, state, event, UiActionKind::kRightDown, actions,
                          false, true);
    break;
  case UiEventType::kRightUp:
    dispatch_mouse_button(tree, state, event, UiActionKind::kRightUp, actions,
                          false, true);
    break;
  case UiEventType::kWheel:
    append_action(actions, UiActionKind::kWheel, state.hovered, event.point,
                  event.key_state, event.delta);
    if (state.follow_mode_active) {
      int mode = next_follow_mode(state.follow_mode, event.delta);
      if (mode == 1 && !state.follow_target_selectable) {
        mode = 2;
      }
      state.follow_mode = mode;
      append_action(actions, UiActionKind::kFollowModeChanged,
                    state.focused, event.point, event.key_state, mode);
    }
    break;
  case UiEventType::kChar:
    if (static_cast<std::uint32_t>(event.character) >= 0x20 &&
        tree.valid(state.focused)) {
      append_action(actions, UiActionKind::kCharacter, state.focused,
                    event.point, event.key_state,
                    static_cast<std::int32_t>(event.character));
    }
    break;
  case UiEventType::kKeyDown:
    dispatch_key(tree, state, UiActionKind::kKeyDown, event, actions, true);
    break;
  case UiEventType::kKeyUp:
    dispatch_key(tree, state, UiActionKind::kKeyUp, event, actions, false);
    break;
  }

  state.focused = tree.focused_control();
  state.hovered = tree.hovered_control();

  bool refresh_mouse = false;
  const auto codes = state.deferred_codes.drain(refresh_mouse);
  for (DeferredCodeQueue::Code code : codes) {
    append_action(actions, UiActionKind::kExecuteDeferredCode,
                  ControlTree::kNoControl, event.point, event.key_state,
                  static_cast<std::int32_t>(code));
  }
  if (refresh_mouse) {
    append_action(actions, UiActionKind::kReplayMouseMove,
                  ControlTree::kNoControl, state.last_mouse_position, 0);
    process_move(tree, state, state.last_mouse_position, 0, actions);
    state.focused = tree.focused_control();
    state.hovered = tree.hovered_control();
  }

  return actions;
}

} // namespace srhd::ui::input
