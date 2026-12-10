#include "srhd/ui/screens/screens.hpp"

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
}

} // namespace

int main() {
  run();
  if (failures == 0) {
    std::printf("screens_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
