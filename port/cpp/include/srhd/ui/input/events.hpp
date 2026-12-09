#pragma once

#include "srhd/ui/input/control.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace srhd::ui::input {

enum class VirtualKey : std::uint32_t {
  kNone = 0,
  kReturn = 0x0D,
  kShift = 0x10,
  kControl = 0x11,
  kMenu = 0x12,
  kEscape = 0x1B,
  kSpace = 0x20,
  kPrior = 0x21,
  kNext = 0x22,
  kLeft = 0x25,
  kUp = 0x26,
  kRight = 0x27,
  kDown = 0x28,
  kTab = 0x09,
  kA = 0x41,
  kM = 0x4D,
  kN = 0x4E,
  kY = 0x59,
  kF2 = 0x71,
  kF3 = 0x72,
  kF5 = 0x74,
  kF9 = 0x78,
};

enum class VitaButton : std::uint8_t {
  kDPadUp,
  kDPadDown,
  kDPadLeft,
  kDPadRight,
  kCross,
  kCircle,
  kTriangle,
  kSquare,
  kL,
  kR,
  kStart,
  kSelect,
};

VirtualKey TranslateVitaButton(VitaButton button) noexcept;

enum class UiEventType : std::uint8_t {
  kMove,
  kLeftDown,
  kLeftUp,
  kRightDown,
  kRightUp,
  kWheel,
  kChar,
  kKeyDown,
  kKeyUp,
};

struct UiEvent {
  UiEventType type = UiEventType::kMove;
  Point point{};
  std::uint32_t key_state = 0;
  std::int32_t delta = 0;
  VirtualKey virtual_key = VirtualKey::kNone;
  char32_t character = U'\0';
};

enum class UiActionKind : std::uint8_t {
  kMouseMove,
  kMouseEnter,
  kMouseLeave,
  kLeftDown,
  kLeftUp,
  kRightDown,
  kRightUp,
  kWheel,
  kCharacter,
  kKeyDown,
  kKeyUp,
  kFollowModeChanged,
  kExecuteDeferredCode,
  kReplayMouseMove,
};

struct UiAction {
  UiActionKind kind = UiActionKind::kMouseMove;
  ControlTree::Id control = ControlTree::kNoControl;
  Point point{};
  std::uint32_t key_state = 0;
  std::int32_t value = 0;
};

class DeferredCodeQueue {
 public:
  using Code = std::uint32_t;

  void push(Code code, bool refresh_mouse = false);
  std::size_t size() const noexcept;
  std::vector<Code> drain(bool& refresh_mouse);

 private:
  std::vector<Code> blocks_;
  bool refresh_mouse_ = false;
};

struct UiInputState {
  ControlTree::Id root = ControlTree::kNoControl;
  ControlTree::Id focused = ControlTree::kNoControl;
  ControlTree::Id hovered = ControlTree::kNoControl;
  Point last_mouse_position{};
  bool ignore_warp_mouse_move = false;
  bool root_mouse_inside = false;
  bool follow_mode_active = false;
  bool follow_target_selectable = true;
  int follow_mode = 1;
  DeferredCodeQueue deferred_codes;
};

std::vector<UiAction> dispatch_window_message(ControlTree& tree,
                                              UiInputState& state,
                                              const UiEvent& event);

int next_follow_mode(int current, int delta) noexcept;

enum class MessageBoxOptions : std::uint8_t {
  kNone = 0,
  kOk = 1,
  kCancel = 2,
  kOkCancel = 3,
};

enum class MessageBoxResult : std::uint8_t {
  kNone,
  kAccept,
  kCancel,
};

MessageBoxResult message_box_key(VirtualKey key,
                                 MessageBoxOptions options) noexcept;

} // namespace srhd::ui::input
