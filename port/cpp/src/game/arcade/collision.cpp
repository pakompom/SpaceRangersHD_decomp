#include "srhd/game/arcade/collision.hpp"

#include <cmath>

namespace srhd::game::arcade {
namespace {
double cross(const Vec2& a, const Vec2& b) { return a.x * b.y - a.y * b.x; }
double dot(const Vec2& a, const Vec2& b) { return a.x * b.x + a.y * b.y; }
} // namespace

bool collide_and_reflect(Vec2& movement, Vec2 a, Vec2 b, double damping) {
  const Vec2 r = movement;
  const Vec2 s{b.x - a.x, b.y - a.y};
  const double denominator = cross(r, s);
  if (std::fabs(denominator) < 1e-12) {
    return false;
  }
  const double t = cross(a, s) / denominator;  // movement parameter
  const double u = cross(a, r) / denominator;  // segment parameter
  if (t < 0.0 || u < -1e-4 || u > 1.0001) {
    return false;
  }
  const double length = std::sqrt(s.x * s.x + s.y * s.y);
  if (length <= 0.0) {
    return false;
  }
  const Vec2 normal{-s.y / length, s.x / length};
  const double projection = dot(movement, normal);
  movement.x = damping * (movement.x - 2.0 * projection * normal.x);
  movement.y = damping * (movement.y - 2.0 * projection * normal.y);
  return true;
}

} // namespace srhd::game::arcade
