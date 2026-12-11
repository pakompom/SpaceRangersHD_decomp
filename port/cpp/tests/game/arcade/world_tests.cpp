#include "srhd/game/arcade/sph.hpp"
#include "srhd/game/arcade/world.hpp"

#include <cmath>
#include <cstdio>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) { ++failures; std::fprintf(stderr, "FAIL: %s\n", what); }
}
void check_near(double actual, double expected, double tol, const char* what) {
  if (std::fabs(actual - expected) > tol) {
    ++failures; std::fprintf(stderr, "FAIL: %s (%g vs %g)\n", what, actual, expected);
  }
}
using namespace srhd::game::arcade;

void test_sph() {
  check_near(wrap_heading(370.0), 10.0, 1e-9, "wrap 370");
  check_near(wrap_heading(-10.0), 350.0, 1e-9, "wrap -10");
  check_near(heading_difference(0.0, 90.0), 90.0, 1e-9, "difference 0->90");
  check_near(heading_difference(350.0, 10.0), 20.0, 1e-9, "difference wraps");
  SphericalState a; a.longitude = 0; a.polar = 90;
  SphericalState b = a; b.longitude = 90;
  check_near(spherical_distance(a, b, 1000.0), 3.14159265358979323846 / 2 * 1000.0,
             0.5, "quarter-sphere distance");

  SphericalState north; north.longitude = 0; north.polar = 90; north.bearing = 0;
  const auto moved = advance_along_bearing(
      north, 0.0, 3.14159265358979323846 / 2 * 1000.0, 1000.0);
  check_near(moved.polar, 0.0, 0.05, "advance north reaches the pole");
  check_near(moved.bearing, 0.0, 1.0, "advance keeps the bearing");
}

void test_world() {
  WorldConfig config;
  config.low_speed_drag = 0.0;
  config.high_speed_drag = 0.0;
  World world(config);
  Ship ship;
  ship.mass = 10.0;
  ship.thrust = 2.5;
  ship.max_speed = 10.0;
  world.ships().push_back(ship);
  world.step();
  const Ship& moved = world.ships()[0];
  const double speed = std::sqrt(moved.velocity_x * moved.velocity_x +
                                 moved.velocity_y * moved.velocity_y);
  check_near(speed, 0.25, 1e-9, "thrust 2.5 on mass 10 gives 0.25");
  check_near(moved.distance_travelled, 0.25, 1e-9, "distance travelled");
  check(world.tick() == 1, "the world tick advances");

  World turn_world(config);
  Ship turner;
  turner.turn_speed = 2.0;
  turner.turn_input = 100.0;
  turn_world.ships().push_back(turner);
  turn_world.step();
  check_near(turn_world.ships()[0].state.bearing, 2.0, 1e-9,
             "turn input clamps to the turn speed");

  World first(config);
  World second(config);
  Ship seeded;
  seeded.thrust = 1.5;
  seeded.turn_speed = 3.3;
  seeded.is_player = true;
  seeded.max_speed = 11.0;
  first.ships().push_back(seeded);
  second.ships().push_back(seeded);
  for (int i = 0; i < 200; ++i) {
    const double input = (i % 20 < 10) ? 100.0 : -100.0;
    first.ships()[0].turn_input = input;
    second.ships()[0].turn_input = input;
    first.ships()[0].thrust = (i % 7 == 0) ? 3.0 : 1.0;
    second.ships()[0].thrust = (i % 7 == 0) ? 3.0 : 1.0;
    first.step();
    second.step();
  }
  const Ship& a = first.ships()[0];
  const Ship& b = second.ships()[0];
  check_near(a.state.longitude, b.state.longitude, 1e-9, "determinism lon");
  check_near(a.state.polar, b.state.polar, 1e-9, "determinism polar");
  check(std::isfinite(a.state.longitude) && std::isfinite(a.state.polar) &&
            std::isfinite(a.state.bearing),
        "the state stays finite");
}

} // namespace

int main() {
  test_sph();
  test_world();
  if (failures == 0) std::printf("world_tests: all checks passed\n");
  return failures == 0 ? 0 : 1;
}
