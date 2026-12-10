#include "srhd/game/space/position.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

int failures = 0;

void check_close(double actual, double expected, double tolerance,
                 const std::string& description) {
  if (std::fabs(actual - expected) > tolerance) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (got %g, expected %g)\n",
                 description.c_str(), actual, expected);
  }
}

using srhd::game::space::planet_orbit_position;
using srhd::game::space::PointF;
using srhd::game::space::point_bearing_degrees;
using srhd::game::space::point_distance;
using srhd::game::space::point_distance_squared;
using srhd::game::space::polar_to_point;
using srhd::game::space::wrap_heading_degrees;

void test_distance() {
  check_close(point_distance_squared({0.0f, 0.0f}, {3.0f, 4.0f}), 25.0, 1e-6,
              "point_distance_squared of a 3-4-5 triangle is 25");
  check_close(point_distance({0.0f, 0.0f}, {3.0f, 4.0f}), 5.0, 1e-9,
              "point_distance of a 3-4-5 triangle is 5");
  check_close(point_distance({3.0f, 4.0f}, {0.0f, 0.0f}), 5.0, 1e-9,
              "point_distance is symmetric");
  check_close(point_distance({0.0f, 0.0f}, {0.0f, 0.0f}), 0.0, 1e-9,
              "point_distance of a point to itself is zero");
}

void test_polar() {
  const PointF up = polar_to_point(0.0, 100.0);
  check_close(up.x, 0.0, 1e-4, "polar angle 0 points straight up in X");
  check_close(up.y, -100.0, 1e-4, "polar angle 0 points straight up in Y");
  const PointF right = polar_to_point(90.0, 100.0);
  check_close(right.x, 100.0, 1e-4, "polar angle 90 points right in X");
  check_close(right.y, 0.0, 1e-4, "polar angle 90 has no Y");
  const PointF down = polar_to_point(180.0, 100.0);
  check_close(down.x, 0.0, 1e-4, "polar angle 180 has no X");
  check_close(down.y, 100.0, 1e-4, "polar angle 180 points down in Y");
}

void test_bearing() {
  check_close(point_bearing_degrees({0.0f, 0.0f}, {0.0f, -10.0f}), 0.0, 1e-3,
              "bearing up is 0 degrees");
  check_close(point_bearing_degrees({0.0f, 0.0f}, {10.0f, 0.0f}), 90.0, 1e-3,
              "bearing right is 90 degrees");
  check_close(point_bearing_degrees({0.0f, 0.0f}, {0.0f, 10.0f}), 180.0, 1e-3,
              "bearing down is 180 degrees");
  check_close(point_bearing_degrees({0.0f, 0.0f}, {-10.0f, 0.0f}), 270.0, 1e-3,
              "bearing left is 270 degrees");
}

void test_wrap() {
  check_close(wrap_heading_degrees(370.0f), 10.0, 1e-6,
              "wrap_heading_degrees folds 370 to 10");
  check_close(wrap_heading_degrees(-10.0f), 350.0, 1e-6,
              "wrap_heading_degrees folds -10 to 350");
  check_close(wrap_heading_degrees(720.0f), 0.0, 1e-6,
              "wrap_heading_degrees folds 720 to 0");
}

void test_planet_orbit() {
  const PointF orbit = planet_orbit_position(100.0, 90.0);
  check_close(orbit.x, 100.0, 1e-4, "Planet.GetPosition reuses PolarToPoint in X");
  check_close(orbit.y, 0.0, 1e-4, "Planet.GetPosition reuses PolarToPoint in Y");
}

} // namespace

int main() {
  test_distance();
  test_polar();
  test_bearing();
  test_wrap();
  test_planet_orbit();
  if (failures == 0) {
    std::printf("space_position_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}