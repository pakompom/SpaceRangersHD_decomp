#include "srhd/game/arcade/transition.hpp"

#include <cstdio>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) { ++failures; std::fprintf(stderr, "FAIL: %s\n", what); }
}
using namespace srhd::game::arcade;

void run() {
  CameraTransition camera;
  check(!camera.zoom_out(2300.0) == false, "an already-at-target zoom reports done");
  camera.distance = 1000.0;
  int steps = 0;
  while (!camera.zoom_out(2100.0) && steps < 1000) {
    ++steps;
  }
  check(camera.distance == 2100.0, "zoom out reaches the far distance");
  check(steps > 0 && steps <= 100, "zoom out takes a bounded number of steps");

  camera.distance = 21000.0;
  steps = 0;
  while (!camera.zoom_in(2300.0) && steps < 10000) {
    ++steps;
  }
  check(camera.distance == 2300.0, "zoom in reaches the near distance");
}
} // namespace

int main() { run(); if (failures == 0) std::printf("transition_state_tests: all checks passed\n"); return failures == 0 ? 0 : 1; }
