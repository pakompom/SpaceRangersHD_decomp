#include "srhd/game/arcade/collision.hpp"

#include <cmath>
#include <cstdio>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) { ++failures; std::fprintf(stderr, "FAIL: %s\n", what); }
}
using namespace srhd::game::arcade;

void run() {
  // A horizontal line below the origin; movement down crosses it.
  Vec2 movement{0.0, 5.0};
  check(collide_and_reflect(movement, {-50.0, 10.0}, {50.0, 10.0}),
        "the movement crosses the line");
  check(movement.x == 0.0 && std::fabs(movement.y + 4.0) < 1e-9,
        "the movement reflects and loses 20% speed");

  Vec2 miss{5.0, 0.0};
  check(!collide_and_reflect(miss, {-50.0, 10.0}, {50.0, 10.0}),
        "parallel movement misses");
  check(miss.x == 5.0 && miss.y == 0.0, "a miss leaves the movement unchanged");

  Vec2 beyond{0.0, 5.0};
  check(!collide_and_reflect(beyond, {100.0, 10.0}, {200.0, 10.0}),
        "a segment to the side is not crossed");
}
} // namespace

int main() { run(); if (failures == 0) std::printf("collision_tests: all checks passed\n"); return failures == 0 ? 0 : 1; }
