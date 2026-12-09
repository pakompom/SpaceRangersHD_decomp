#pragma once

#include <cstdint>

namespace srhd::game::simulation {

struct Point {
  double x = 0.0;
  double y = 0.0;
};

enum class Faction : std::uint8_t {
  kCoalition = 0,
  kDominators = 1,
  kPirates = 2,
};

enum class ShipOrder : std::uint8_t {
  kNone = 0,
  kMove = 1,
  kLand = 2,
  kJump = 3,
  kJumpHole = 4,
  kTakeoff = 5,
  kFollowShip = 6,
  kTeleport = 7,
};

double point_distance(const Point& a, const Point& b) noexcept;

float point_distance_squared(const Point& a, const Point& b) noexcept;

Point polar_to_point(double radius, double angle_degrees) noexcept;

} // namespace srhd::game::simulation
