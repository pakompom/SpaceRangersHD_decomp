#include "srhd/game/arcade/camera.hpp"

#include "srhd/game/arcade/sph.hpp"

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
  double depth = 0.0;
  return project_point_depth(camera, longitude, polar, radius, screen_x,
                             screen_y, depth);
}

bool project_point_depth(const ArcadeCamera& camera, double longitude,
                         double polar, double radius, double& screen_x,
                         double& screen_y, double& depth) {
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
  depth = zv;
  return true;
}

bool offscreen_anchor(const ArcadeCamera& camera, double longitude, double polar,
                      double margin, double& screen_x, double& screen_y) {
  double dummy_x = 0.0;
  double dummy_y = 0.0;
  if (project_point(camera, longitude, polar, 1000.0, dummy_x, dummy_y)) {
    return false;
  }
  SphericalState from;
  from.longitude = camera.longitude;
  from.polar = camera.polar;
  SphericalState to;
  to.longitude = longitude;
  to.polar = polar;
  const double delta =
      heading_difference(camera.bearing, bearing_to(from, to));
  const double angle = delta * k_pi / 180.0;
  const double dir_x = std::sin(angle);
  const double dir_y = -std::cos(angle);
  const double left = margin;
  const double right = 960.0 - margin;
  const double top = margin;
  const double bottom = 544.0 - margin;
  double t = 1e30;
  if (dir_x > 1e-9) {
    t = std::min(t, (right - camera.center_x) / dir_x);
  } else if (dir_x < -1e-9) {
    t = std::min(t, (left - camera.center_x) / dir_x);
  }
  if (dir_y > 1e-9) {
    t = std::min(t, (bottom - camera.center_y) / dir_y);
  } else if (dir_y < -1e-9) {
    t = std::min(t, (top - camera.center_y) / dir_y);
  }
  if (t >= 1e30) {
    t = 0.0;
  }
  screen_x = camera.center_x + dir_x * t;
  screen_y = camera.center_y + dir_y * t;
  return true;
}

} // namespace srhd::game::arcade
