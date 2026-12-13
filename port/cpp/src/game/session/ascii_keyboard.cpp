#include "srhd/game/session/ascii_keyboard.hpp"

#include "srhd/ui/text/compose.hpp"
#include "srhd/ui/text/font.hpp"

#include <algorithm>
#include <cctype>

namespace srhd::game::session {
namespace {

using ui::Color;

constexpr Color kKeyColor{60, 66, 78, 255};
constexpr Color kKeyInk{235, 238, 242, 255};
constexpr Color kFocusColor{240, 200, 90, 255};
constexpr Color kPanelColor{24, 28, 36, 255};
constexpr Color kDraftColor{12, 14, 18, 255};
constexpr Color kDraftInk{240, 240, 240, 255};

// The rows of the original English layout (keyboard_layout.cpp, the recovery
// layout): three letter rows, the digits and the symbol rows.
constexpr char kRowTop[] = "qwertyuiop";
constexpr char kRowMiddle[] = "asdfghjkl";
constexpr char kRowBottom[] = "zxcvbnm";
constexpr char kDigits[] = "1234567890";
constexpr char kSymbolsTop[] = "@#$%&*()";
constexpr char kSymbolsMiddle[] = ",.;:!?";
constexpr char kSymbolsBottom[] = "+-=/";

std::size_t length_of(const char* row) {
  return std::char_traits<char>::length(row);
}

char shifted_character(char character) {
  return static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
}

} // namespace

AsciiKeyboard::AsciiKeyboard() = default;

Key AsciiKeyboard::make_key(int x, int y, int w, KeyAction action, char label,
                            char symbol) const {
  Key key;
  key.x = x;
  key.y = y;
  key.w = w;
  key.h = kKeyHeight;
  key.action = action;
  key.label = label;
  key.symbol = symbol;
  return key;
}

void AsciiKeyboard::open(std::string initial, std::size_t max_length) {
  text_ = std::move(initial);
  if (text_.size() > max_length) {
    text_.resize(max_length);
  }
  max_length_ = max_length == 0 ? kMaxLength : max_length;
  shifted_ = false;
  symbols_ = false;
  row_ = 0;
  column_ = 0;
  open_ = true;
  rebuild();
}

void AsciiKeyboard::set_text(std::string value) {
  text_ = std::move(value);
  if (text_.size() > max_length_) {
    text_.resize(max_length_);
  }
}

void AsciiKeyboard::rebuild() {
  grid_.clear();
  // The geometry of the original: the rows start at the top of the keyboard
  // area, every key is at most kMaxKeyWidth wide, the last letter row carries
  // the shift and delete keys on its sides, and the row is centred.
  const char* rows[3] = {symbols_ ? kSymbolsTop : kRowTop,
                         symbols_ ? kSymbolsMiddle : kRowMiddle,
                         symbols_ ? kSymbolsBottom : kRowBottom};
  int y = kKeysTop;
  for (std::size_t index = 0; index < 3; ++index) {
    const std::size_t count = length_of(rows[index]);
    const bool last = index + 1 == 3;
    const int side = last ? kSideKeyWidth : 0;
    const int available =
        (kScreenWidth - 2 * kBottomMargin) -
        (last ? 2 * (side + kGap) : 0);
    const int key_width = static_cast<int>(std::min<std::size_t>(
        kMaxKeyWidth, (available - (static_cast<int>(count) - 1) * kGap) /
                          static_cast<int>(count)));
    const int width = static_cast<int>(count) * (key_width + kGap) - kGap +
                      (last ? 2 * (side + kGap) : 0);
    int x = kScreenWidth / 2 - width / 2;
    std::vector<Key> line;
    if (last) {
      line.push_back(make_key(x, y, side, KeyAction::kShift, 0));
      x += side + kGap;
    }
    for (std::size_t key = 0; key < count; ++key) {
      const char character = rows[index][key];
      // The digit row of the original sits above the letters as the first
      // alternative of the top row; the slice keeps it as its own row.
      const char digit = index == 0 && key < length_of(kDigits)
                             ? kDigits[key]
                             : 0;
      line.push_back(make_key(x, y, key_width, KeyAction::kCharacter,
                              symbols_ ? character
                                       : (shifted_ ? shifted_character(character)
                                                   : character),
                              digit));
      x += key_width + kGap;
    }
    if (last) {
      line.push_back(make_key(x, y, side, KeyAction::kDelete, 0));
    }
    grid_.push_back(std::move(line));
    y += kKeyHeight + kGap;
  }

  // The digit row: always available, so a seed can be typed without leaving
  // the letter layer.
  {
    const std::size_t count = length_of(kDigits);
    const int key_width = static_cast<int>(std::min<std::size_t>(
        kMaxKeyWidth, ((kScreenWidth - 2 * kBottomMargin) -
                       (static_cast<int>(count) - 1) * kGap) /
                          static_cast<int>(count)));
    const int width = static_cast<int>(count) * (key_width + kGap) - kGap;
    int x = kScreenWidth / 2 - width / 2;
    std::vector<Key> line;
    for (std::size_t key = 0; key < count; ++key) {
      line.push_back(make_key(x, y, key_width, KeyAction::kCharacter,
                              kDigits[key]));
      x += key_width + kGap;
    }
    grid_.push_back(std::move(line));
    y += kKeyHeight + kGap;
  }

  // The bottom row of the original: the editing keys on the sides and the
  // space bar between them.
  {
    std::vector<Key> line;
    int x = kBottomMargin;
    const auto add = [&](int width, KeyAction action, char label) {
      line.push_back(make_key(x, y, width, action, label));
      x += width + kGap;
    };
    add(72, KeyAction::kSymbols, 0);
    add(72, KeyAction::kClear, 0);
    add(512, KeyAction::kSpace, ' ');
    add(120, KeyAction::kCancel, 0);
    add(120, KeyAction::kOk, 0);
    grid_.push_back(std::move(line));
  }

  row_ = std::max(0, std::min(row_, static_cast<int>(grid_.size()) - 1));
  column_ = std::max(
      0, std::min(column_, static_cast<int>(grid_[static_cast<std::size_t>(row_)].size()) - 1));
}

void AsciiKeyboard::press(const Key& key, KeyboardResult& result) {
  switch (key.action) {
  case KeyAction::kCharacter: {
    const char character = key.label;
    if (text_.size() < max_length_ && character != 0) {
      text_.push_back(character);
    }
    // The shift is released after a character, the way the original does.
    shifted_ = false;
    break;
  }
  case KeyAction::kSpace:
    if (text_.size() < max_length_) {
      text_.push_back(' ');
    }
    break;
  case KeyAction::kShift:
    shifted_ = !shifted_;
    symbols_ = false;
    break;
  case KeyAction::kSymbols:
    symbols_ = !symbols_;
    shifted_ = false;
    break;
  case KeyAction::kDelete:
    if (!text_.empty()) {
      text_.pop_back();
    }
    break;
  case KeyAction::kClear:
    text_.clear();
    break;
  case KeyAction::kOk:
    result = KeyboardResult::kSubmitted;
    open_ = false;
    return;
  case KeyAction::kCancel:
    result = KeyboardResult::kCancelled;
    open_ = false;
    return;
  }
  rebuild();
}

bool AsciiKeyboard::tap(int x, int y, KeyboardResult& result) {
  if (!open_) {
    return false;
  }
  for (std::size_t row = 0; row < grid_.size(); ++row) {
    for (std::size_t column = 0; column < grid_[row].size(); ++column) {
      const Key& key = grid_[row][column];
      if (!key.contains(x, y)) {
        continue;
      }
      row_ = static_cast<int>(row);
      column_ = static_cast<int>(column);
      press(key, result);
      return true;
    }
  }
  return false;
}

void AsciiKeyboard::activate(KeyboardResult& result) {
  if (!open_ || grid_.empty()) {
    return;
  }
  const auto row = static_cast<std::size_t>(row_);
  const auto column = static_cast<std::size_t>(column_);
  if (row >= grid_.size() || column >= grid_[row].size()) {
    return;
  }
  press(grid_[row][column], result);
}

void AsciiKeyboard::move_focus(int delta_row, int delta_column) {
  if (grid_.empty()) {
    return;
  }
  if (delta_row != 0) {
    // The original keeps the horizontal position when the row changes: the
    // column that is nearest to the focus on the new row wins.
    const int focus_x = grid_[static_cast<std::size_t>(row_)][static_cast<std::size_t>(column_)].x +
                        grid_[static_cast<std::size_t>(row_)][static_cast<std::size_t>(column_)].w / 2;
    row_ = (row_ + delta_row + static_cast<int>(grid_.size())) %
           static_cast<int>(grid_.size());
    const auto& line = grid_[static_cast<std::size_t>(row_)];
    int best = 0;
    int best_distance = 1 << 30;
    for (std::size_t key = 0; key < line.size(); ++key) {
      const int distance = std::abs(line[key].x + line[key].w / 2 - focus_x);
      if (distance < best_distance) {
        best_distance = distance;
        best = static_cast<int>(key);
      }
    }
    column_ = best;
    return;
  }
  const auto& line = grid_[static_cast<std::size_t>(row_)];
  column_ = (column_ + delta_column +
             static_cast<int>(line.size())) %
            static_cast<int>(line.size());
}

void AsciiKeyboard::type(char character) {
  if (!open_ || text_.size() >= max_length_) {
    return;
  }
  if (character == '\b') {
    if (!text_.empty()) {
      text_.pop_back();
    }
    return;
  }
  text_.push_back(character);
}

void AsciiKeyboard::draw(slice::Image& image) const {
  if (!open_) {
    return;
  }
  const int panel_top = kKeysTop - 72;
  ui::fill_rect(image, 0, panel_top, kScreenWidth,
                kScreenHeight - panel_top, kPanelColor);
  // The draft line above the keys.
  ui::fill_rect(image, kBottomMargin, panel_top + 8,
                kScreenWidth - 2 * kBottomMargin, 40, kDraftColor);
  std::string shown = text_;
  if (shown.empty()) {
    shown = "_";
  }
  ui::draw_text(image, shown, kBottomMargin + 8, panel_top + 20, 2,
                kDraftInk);
  ui::draw_text(image, "SHIFT", kBottomMargin + 8, panel_top + 52, 1,
                shifted_ ? kFocusColor : kKeyInk);

  for (std::size_t row = 0; row < grid_.size(); ++row) {
    for (std::size_t column = 0; column < grid_[row].size(); ++column) {
      const Key& key = grid_[row][column];
      const bool focused = static_cast<int>(row) == row_ &&
                           static_cast<int>(column) == column_;
      ui::fill_rect(image, key.x, key.y, key.w, key.h,
                    focused ? kFocusColor : kKeyColor);
      std::string label;
      switch (key.action) {
      case KeyAction::kCharacter:
        label = std::string(1, key.label);
        break;
      case KeyAction::kShift:
        label = "SHIFT";
        break;
      case KeyAction::kSymbols:
        label = symbols_ ? "ABC" : "SYM";
        break;
      case KeyAction::kSpace:
        label = "SPACE";
        break;
      case KeyAction::kDelete:
        label = "DEL";
        break;
      case KeyAction::kClear:
        label = "CLEAR";
        break;
      case KeyAction::kOk:
        label = "OK";
        break;
      case KeyAction::kCancel:
        label = "BACK";
        break;
      }
      const int scale = label.size() > 2 ? 1 : 2;
      const int text_w = ui::text_width(label, scale);
      const int text_h = ui::text_height(scale);
      ui::draw_text(image, label, key.x + (key.w - text_w) / 2,
                    key.y + (key.h - text_h) / 2, scale,
                    focused ? kPanelColor : kKeyInk);
    }
  }
}

} // namespace srhd::game::session
