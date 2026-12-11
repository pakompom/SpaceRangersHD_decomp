#include "srhd/game/arcade/camera.hpp"

#include <cmath>

namespace srhd::game::arcade {
namespace {
constexpr double k_pi = 3.14159265358979323846;

struct Vec3 {
  double x;
  double y;
  double z;
};

Vec3 sph(double longitude_deg, double polar_deg) {
  const double lon = longitude_deg * k_pi / 180.0;
  const double polar = polar_deg * k_pi / 180.0;
  const double sin_polar = std::sin(polar);
  return {std::sin(lon) * sin_polar, -std::cos(polar),
          -std::cos(lon) * sin_polar};
}

Vec3 cross(const Vec3& a, const Vec3& b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
          a.x * b.y - a.y * b.x};
}
double dot(const Vec3& a, const Vec3& b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}
Vec3 normalized(const Vec3& v) {
  const double length = std::sqrt(dot(v, v));
  if (length <= 0.0) return {0.0, 0.0, 0.0};
  return {v.x / length, v.y / length, v.z / length};
}
} // namespace

bool project_point(const ArcadeCamera& camera, double longitude, double polar,
                   double radius, double& screen_x, double& screen_y) {
  const Vec3 c = sph(camera.longitude, camera.polar);
  const Vec3 forward{-c.x, -c.y, -c.z};
  const Vec3 up_hint = sph(camera.longitude, camera.polar + 90.0);
  const Vec3 right = normalized(cross(up_hint, forward));
  const Vec3 up = cross(forward, right);

  const Vec3 point{radius * sph(longitude, polar).x,
                   radius * sph(longitude, polar).y,
                   radius * sph(longitude, polar).z};
  if (dot(point, c) <= 0.0) {
    return false;  // back hemisphere
  }
  const double zv = camera.distance - dot(point, c);
  if (zv <= 0.0) {
    return false;
  }
  const double cot =
      1.0 / std::tan(camera.fov_degrees * k_pi / 360.0);
  const double k = camera.scale * cot;
  screen_x = camera.center_x + k * dot(point, right) / zv;
  screen_y = camera.center_y + k * dot(point, up) / zv;
  return true;
}

} // namespace srhd::game::arcade
