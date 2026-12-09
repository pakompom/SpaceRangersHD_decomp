#include "srhd/game/simulation/types.hpp"

#include <cmath>

namespace srhd::game::simulation {

namespace {

constexpr float kPolarDegreesToRadians = 0.01745329238474369049f;

} // namespace

double point_distance(const Point& a, const Point& b) noexcept {
  const float dx = static_cast<float>(a.x) - static_cast<float>(b.x);
  const float dy = static_cast<float>(a.y) - static_cast<float>(b.y);
  return std::sqrt(static_cast<double>(dx * dx + dy * dy));
}

float point_distance_squared(const Point& a, const Point& b) noexcept {
  const float dx = static_cast<float>(a.x) - static_cast<float>(b.x);
  const float dy = static_cast<float>(a.y) - static_cast<float>(b.y);
  return dx * dx + dy * dy;
}

Point polar_to_point(double radius, double angle_degrees) noexcept {
  const double radians = angle_degrees * static_cast<double>(kPolarDegreesToRadians);
  return Point{std::sin(radians) * radius, -std::cos(radians) * radius};
}

} // namespace srhd::game::simulation
