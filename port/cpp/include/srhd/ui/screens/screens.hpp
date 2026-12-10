#pragma once

#include "srhd/slice_contract.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace srhd::ui {

// A simple list screen: a title and up to a fixed number of text rows.
struct Screen {
  std::string title;
  std::vector<std::string> rows;
};

// Builds a title-plus-rows screen, keeping at most `max_rows` rows.
Screen make_list_screen(std::string title, std::vector<std::string> rows,
                        std::size_t max_rows = 8);

// Wraps a selection index by `delta` into [0, count); count <= 0 gives 0.
int step_selection(int selected, int delta, int count);

// First visible row for a selection window of `visible` rows; 0 when it fits.
int scroll_offset(int selected, int count, int visible);

// Draws the title and rows into a BGRA8888 frame at (x, y), highlighting the
// row at `selected`.
void draw_screen(slice::Image& frame, const Screen& screen, int selected, int x,
                 int y, int visible_rows = 8);

} // namespace srhd::ui
