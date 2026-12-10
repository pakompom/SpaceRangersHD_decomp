#include "srhd/ui/overlay/overlay.hpp"

#include <cstdio>

namespace {

int failures = 0;

void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}

using srhd::ui::build_hud;
using srhd::ui::HudModel;

void run() {
  HudModel model;
  model.turn = 33;
  model.money = 12345;
  model.stars = 73;
  const auto calm = build_hud(model);
  check(calm.panels.size() == 4, "the hud has four panels");
  if (calm.panels.size() != 4) {
    return;
  }
  check(calm.panels[0].x == 0.0f && calm.panels[0].y == 0.0f &&
            calm.panels[0].w == 960.0f && calm.panels[0].h == 40.0f,
        "the top bar spans the screen");
  check(calm.panels[1].y + calm.panels[1].h == 544.0f,
        "the bottom bar sits on the screen edge");
  check(calm.panels[2].x + calm.panels[2].w <= 960.0f,
        "the credits panel stays on screen");
  check(calm.panels[3].color.r == 40 && calm.panels[3].color.g == 90,
        "the calm alert panel is green");

  model.alert = true;
  const auto alert = build_hud(model);
  check(alert.panels[3].color.r == 180 && alert.panels[3].color.g == 40,
        "an alert turns the panel red");

  bool sizes_ok = true;
  for (const auto& panel : alert.panels) {
    if (panel.w <= 0.0f || panel.h <= 0.0f || panel.x < 0.0f ||
        panel.y < 0.0f) {
      sizes_ok = false;
    }
  }
  check(sizes_ok, "every panel has a positive size");
}

} // namespace

int main() {
  run();
  if (failures == 0) {
    std::printf("overlay_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
