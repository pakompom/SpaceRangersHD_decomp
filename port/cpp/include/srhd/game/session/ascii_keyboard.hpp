#pragma once

#include "srhd/slice_contract.hpp"
#include "srhd/ui/overlay/overlay.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// The on-screen keyboard model, geometry and key logic follow the custom
// keyboard of Vitagram (MIT, /home/ing156/projects/vitagram,
// src/custom_keyboard.* and src/keyboard_layout.*).  Only the model, the
// layout geometry and the key handling are carried over; the rendering is
// written here for the CPU BGRA frame and the 5x7 font of the port, and the
// emoji, i18n, split gestures, themes and the system IME of the original are
// not part of the slice.

namespace srhd::game::session {

// What a key does.  The slice keeps the ASCII letters, the digits, the space
// and the editing keys; everything else of the original is dropped.
enum class KeyAction : std::uint8_t {
  kCharacter = 0,
  kShift = 1,
  kSymbols = 2,
  kSpace = 3,
  kDelete = 4,
  kClear = 5,
  kOk = 6,
  kCancel = 7,
};

struct Key {
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;
  KeyAction action = KeyAction::kCharacter;
  char label = ' ';
  // The digit the key types while the symbol layer is on, 0 when it has none.
  char symbol = 0;

  bool contains(int px, int py) const noexcept {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

enum class KeyboardResult : std::uint8_t {
  kNone = 0,
  kSubmitted = 1,
  kCancelled = 2,
};

// The ASCII keyboard of the slice: three letter rows with shift and delete, a
// digit row and a bottom row with space, clear, cancel and ok.  The geometry
// follows the original: the keys are laid out from the top of the keyboard
// area, centred on the screen, with a fixed height and gap.
class AsciiKeyboard {
 public:
  // The keyboard occupies the lower part of the 960x544 screen.
  static constexpr int kScreenWidth = 960;
  static constexpr int kScreenHeight = 544;
  static constexpr int kKeysTop = 262;
  static constexpr int kKeyHeight = 64;
  static constexpr int kGap = 8;
  static constexpr int kSideKeyWidth = 82;
  static constexpr int kMaxKeyWidth = 88;
  static constexpr int kBottomMargin = 16;
  // The longest text the keyboard accepts, in characters.
  static constexpr std::size_t kMaxLength = 16;

  AsciiKeyboard();

  // Clears the text and the modifiers and rebuilds the geometry.
  void open(std::string initial = {}, std::size_t max_length = kMaxLength);
  bool is_open() const noexcept { return open_; }
  void close() noexcept { open_ = false; }

  const std::string& text() const noexcept { return text_; }
  void set_text(std::string value);
  std::size_t max_length() const noexcept { return max_length_; }
  bool shifted() const noexcept { return shifted_; }
  bool symbols() const noexcept { return symbols_; }

  // The grid of keys, one row per line; the geometry is rebuilt by open(),
  // press() and the focus moves, exactly as the original does.
  const std::vector<std::vector<Key>>& grid() const noexcept { return grid_; }
  int focus_row() const noexcept { return row_; }
  int focus_column() const noexcept { return column_; }

  // Presses the key under the pointer; returns true when the key was hit.
  bool tap(int x, int y, KeyboardResult& result);
  // Presses the focused key.
  void activate(KeyboardResult& result);
  // Moves the focus; the original keeps the horizontal position when it
  // changes rows.
  void move_focus(int delta_row, int delta_column);
  // Presses a character key directly, for the hardware buttons of the pad.
  void type(char character);

  // Renders the keyboard and its draft into a BGRA frame.
  void draw(slice::Image& image) const;

 private:
  void rebuild();
  Key make_key(int x, int y, int w, KeyAction action, char label,
               char symbol = 0) const;
  void press(const Key& key, KeyboardResult& result);

  std::vector<std::vector<Key>> grid_;
  std::string text_;
  std::size_t max_length_ = kMaxLength;
  bool open_ = false;
  bool shifted_ = false;
  bool symbols_ = false;
  int row_ = 0;
  int column_ = 0;
};

} // namespace srhd::game::session
