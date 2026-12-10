#include "srhd/ui/screens/screens.hpp"

#include "srhd/ui/text/compose.hpp"
#include "srhd/ui/text/font.hpp"

#include <algorithm>

namespace srhd::ui {
namespace {
constexpr Color kText{255, 255, 255, 255};
constexpr Color kHighlight{40, 80, 140, 255};
constexpr int kTitleScale = 2;
constexpr int kRowScale = 1;
constexpr int kRowPitch = 14;
constexpr int kFirstRowY = 24;
} // namespace

Screen make_list_screen(std::string title, std::vector<std::string> rows,
                        std::size_t max_rows) {
  Screen screen;
  screen.title = std::move(title);
  if (rows.size() > max_rows) {
    rows.resize(max_rows);
  }
  screen.rows = std::move(rows);
  return screen;
}

int scroll_offset(int selected, int count, int visible) {
  if (visible <= 0 || count <= 0 || selected < visible) {
    return 0;
  }
  int offset = selected - visible + 1;
  const int maximum = count - visible;
  if (offset > maximum) {
    offset = maximum;
  }
  return offset < 0 ? 0 : offset;
}

int step_selection(int selected, int delta, int count) {
  if (count <= 0) {
    return 0;
  }
  int value = (selected + delta) % count;
  if (value < 0) {
    value += count;
  }
  return value;
}

void draw_screen(slice::Image& frame, const Screen& screen, int selected,
                 int x, int y, int visible_rows) {
  draw_text(frame, screen.title, x, y, kTitleScale, kText);
  const int count = static_cast<int>(screen.rows.size());
  const int offset = scroll_offset(selected, count, visible_rows);
  int row_y = y + kFirstRowY;
  const int last = count < offset + visible_rows ? count : offset + visible_rows;
  for (int i = offset; i < last; ++i) {
    if (i == selected) {
      fill_rect(frame, x - 4, row_y - 2, 320, kRowPitch, kHighlight);
    }
    draw_text(frame, screen.rows[static_cast<std::size_t>(i)], x, row_y,
              kRowScale, kText);
    row_y += kRowPitch;
  }
}

} // namespace srhd::ui
