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

  World gravity_world(config);
  Ship pulled;
  pulled.gravity_enabled = true;
  pulled.state.longitude = 0.0;
  pulled.state.polar = 90.0;
  gravity_world.ships().push_back(pulled);
  ArcadeZone gravity_zone;
  gravity_zone.longitude = 0.0f;
  gravity_zone.polar_angle = 0.0f;  // north pole
  gravity_zone.gravity_strength = 50;
  gravity_world.set_zones({gravity_zone});
  gravity_world.step();
  const Ship& moved_by_gravity = gravity_world.ships()[0];
  check(moved_by_gravity.state.polar < 90.0, "gravity pulls toward the zone");
  check(std::sqrt(moved_by_gravity.velocity_x * moved_by_gravity.velocity_x +
                  moved_by_gravity.velocity_y * moved_by_gravity.velocity_y) > 0.0,
        "gravity changes velocity");

  World damage_world(config);
  Ship damaged;
  damaged.zone_damage_enabled = true;
  damaged.state.longitude = 0.0;
  damaged.state.polar = 90.0;
  damaged.zone_radius = 5.4;
  damage_world.ships().push_back(damaged);
  ArcadeZone damage_zone;
  damage_zone.longitude = 0.0f;
  damage_zone.polar_angle = 90.0f;
  damage_zone.radius_degrees = 100.0f;
  damage_zone.damage_per_tick = 10;
  damage_world.set_zones({damage_zone});
  damage_world.step();
  check_near(damage_world.ships()[0].health, 190.0, 1e-9,
             "a damage zone lowers health");

  World wall_world(config);
  Ship bouncer;
  bouncer.wall_collision_enabled = true;
  bouncer.state.longitude = 0.0;
  bouncer.state.polar = 90.0;
  bouncer.state.bearing = 0.0;
  bouncer.velocity_x = 0.0;
  bouncer.velocity_y = -0.5;  // moving north, 0.5 units per tick
  wall_world.ships().push_back(bouncer);
  std::vector<ArcadePoint> wall_points;
  ArcadePoint left; left.longitude = -0.01f; left.polar_angle = 89.99f;
  ArcadePoint right; right.longitude = 0.01f; right.polar_angle = 89.99f;
  wall_points.push_back(left);
  wall_points.push_back(right);
  ArcadeLine wall;
  wall.first = 0;
  wall.last = 1;
  wall.visible = true;
  wall.collidable = true;
  wall_world.set_stop_map(wall_points, {wall});
  wall_world.step();
  const Ship& bounced = wall_world.ships()[0];
  const double bounced_speed = std::sqrt(
      bounced.velocity_x * bounced.velocity_x +
      bounced.velocity_y * bounced.velocity_y);
  check(bounced.velocity_y > 0.0, "the ship bounces off the stop line");
  check_near(bounced_speed, 0.4, 1e-6, "the bounce keeps 80% of the speed");

  World repel_world(config);
  Ship ship_a;
  ship_a.state.longitude = 0.0;
  ship_a.state.polar = 90.0;
  ship_a.velocity_x = 0.0;
  ship_a.velocity_y = 0.0;
  ship_a.zone_radius = 5.4;
  Ship ship_b = ship_a;
  ship_b.state.longitude = 0.001;
  repel_world.ships().push_back(ship_a);
  repel_world.ships().push_back(ship_b);
  repel_world.step();  // tick 1: odd, no repulsion
  check(repel_world.ships()[0].velocity_x == 0.0 &&
            repel_world.ships()[0].velocity_y == 0.0,
        "repulsion waits for an even tick");
  repel_world.step();  // tick 2: even
  const double repelled = std::sqrt(
      repel_world.ships()[0].velocity_x * repel_world.ships()[0].velocity_x +
      repel_world.ships()[0].velocity_y * repel_world.ships()[0].velocity_y);
  check(repelled > 0.0, "overlapping ships push apart on even ticks");
}

} // namespace

int main() {
  test_sph();
  test_world();
  if (failures == 0) std::printf("world_tests: all checks passed\n");
  return failures == 0 ? 0 : 1;
}
