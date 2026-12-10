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
                 int x, int y) {
  draw_text(frame, screen.title, x, y, kTitleScale, kText);
  int row_y = y + kFirstRowY;
  for (std::size_t i = 0; i < screen.rows.size(); ++i) {
    if (static_cast<int>(i) == selected) {
      fill_rect(frame, x - 4, row_y - 2, 320, kRowPitch, kHighlight);
    }
    draw_text(frame, screen.rows[i], x, row_y, kRowScale, kText);
    row_y += kRowPitch;
  }
}

} // namespace srhd::ui
