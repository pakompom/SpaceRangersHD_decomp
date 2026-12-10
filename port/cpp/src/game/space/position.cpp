#include "srhd/game/space/position.hpp"

#include <cmath>

namespace srhd::game::space {

float point_distance_squared(PointF a, PointF b) noexcept {
  // X := PointA.X - PointB.X is Single; X*X + Y*Y evaluates in Extended and the
  // Single result rounds it back.
  const float x = a.x - b.x;
  const float y = a.y - b.y;
  return static_cast<float>(static_cast<double>(x) * x +
                            static_cast<double>(y) * y);
}

double point_distance(PointF a, PointF b) noexcept {
  const float x = a.x - b.x;
  const float y = a.y - b.y;
  return std::sqrt(static_cast<double>(x) * x + static_cast<double>(y) * y);
}

PointF polar_to_point(double angle_degrees, double radius) noexcept {
  const double radians = angle_degrees * k_polar_degrees_to_radians;
  return PointF{static_cast<float>(std::sin(radians) * radius),
                static_cast<float>(-std::cos(radians) * radius)};
}

double radians_to_heading_degrees(double radians) noexcept {
  double result = radians * (180.0 / 3.1415926);
  if (result < 0.0) {
    result = 360.0 + result;
  }
  return result;
}

double heading_degrees_to_radians(double degrees) noexcept {
  if (degrees > 180.0) {
    degrees -= 360.0;
  }
  return degrees * (3.1415926 / 180.0);
}

float wrap_heading_degrees(float degrees) noexcept {
  while (degrees >= 360.0f) {
    degrees -= 360.0f;
  }
  while (degrees < 0.0f) {
    degrees += 360.0f;
  }
  return degrees;
}

double point_bearing_degrees(PointF a, PointF b) noexcept {
  return radians_to_heading_degrees(
      std::atan2(static_cast<double>(b.x - a.x),
                 -static_cast<double>(b.y - a.y)));
}

PointF planet_orbit_position(double orbit_radius,
                             double orbit_angle_degrees) noexcept {
  return polar_to_point(orbit_angle_degrees, orbit_radius);
}

} // namespace srhd::game::space