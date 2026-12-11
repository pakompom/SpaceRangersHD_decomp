#include "srhd/game/arcade/camera.hpp"

#include <cmath>
#include <cstdio>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) { ++failures; std::fprintf(stderr, "FAIL: %s\n", what); }
}
using namespace srhd::game::arcade;

void run() {
  ArcadeCamera camera;  // lon 0, polar 90
  double x = 0, y = 0;
  check(project_point(camera, 0, 90, 1000, x, y), "the view centre projects");
  check(std::fabs(x - 480.0) < 1e-6 && std::fabs(y - 272.0) < 1e-6,
        "the camera centre is at 480,272");
  check(project_point(camera, 10, 90, 1000, x, y) && x > 480.0,
        "an eastern point projects to the right");
  check(project_point(camera, 0, 80, 1000, x, y) && y < 272.0,
        "a northern point projects above centre");
  check(!project_point(camera, 180, 90, 1000, x, y),
        "the back hemisphere is culled");
}
} // namespace

int main() { run(); if (failures == 0) std::printf("camera_tests: all checks passed\n"); return failures == 0 ? 0 : 1; }
