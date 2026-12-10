#include "srhd/ui/screens/screens.hpp"
#include "srhd/ui/text/compose.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}

using srhd::ui::make_list_screen;
using srhd::ui::step_selection;

void run() {
  std::vector<std::string> rows;
  for (int i = 0; i < 12; ++i) {
    rows.push_back("ROW " + std::to_string(i));
  }
  const auto screen = make_list_screen("INVENTORY", rows, 8);
  check(screen.title == "INVENTORY", "the title is kept");
  check(screen.rows.size() == 8, "rows are capped at the maximum");
  check(screen.rows.front() == "ROW 0", "rows keep their order");

  check(step_selection(0, 1, 3) == 1, "selection moves forward");
  check(step_selection(2, 1, 3) == 0, "selection wraps forward");
  check(step_selection(0, -1, 3) == 2, "selection wraps backward");
  check(step_selection(5, 2, 0) == 0, "an empty list selects zero");
  using srhd::ui::scroll_offset;
  check(scroll_offset(0, 20, 8) == 0, "a selection inside the window does not scroll");
  check(scroll_offset(10, 20, 8) == 3, "the window follows the selection");
  check(scroll_offset(19, 20, 8) == 12, "the window stops at the last page");

  srhd::slice::Image frame;
  frame.width = 200;
  frame.height = 100;
  frame.stride_bytes = 200 * 4;
  frame.format = srhd::slice::PixelFormat::kBgra8888;
  frame.pixels.assign(200u * 100u * 4u, 0);
  const auto list = make_list_screen("LIST",
                                     {"ROW A", "ROW B", "ROW C"});
  draw_screen(frame, list, 1, 20, 10);
  // The highlight sits behind row B at y = 10 + 24 + 14 - 2 = 46.
  const std::size_t offset =
      static_cast<std::size_t>(46) * frame.stride_bytes + 16u * 4u;
  check(frame.pixels[offset] == 140 && frame.pixels[offset + 1] == 80 &&
            frame.pixels[offset + 2] == 40,
        "the selected row is highlighted");
}

} // namespace

int main() {
  run();
  if (failures == 0) {
    std::printf("screens_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
