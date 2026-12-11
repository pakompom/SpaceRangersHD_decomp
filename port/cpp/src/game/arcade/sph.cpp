#include "srhd/game/arcade/sph.hpp"

#include <algorithm>
#include <cmath>

namespace srhd::game::arcade {
namespace {
constexpr double k_pi = 3.14159265358979323846;

double radians_to_heading(double angle) {
  if (angle < 0.0) {
    angle += 2.0 * k_pi;
  }
  return angle * 180.0 / k_pi;
}

double heading_to_radians(double angle) {
  if (angle > 180.0) {
    angle -= 360.0;
  }
  return angle * k_pi / 180.0;
}
} // namespace

double wrap_heading(double angle) {
  angle = std::fmod(angle, 360.0);
  if (angle < 0.0) {
    angle += 360.0;
  }
  return angle;
}

double heading_difference(double from, double to) {
  double result = to - from;
  if (from < 180.0) {
    if (result > 180.0) {
      result -= 360.0;
    }
  } else if (result < -180.0) {
    result += 360.0;
  }
  return result;
}

double remap_clamped(double value, double in_min, double in_max, double out_min,
                     double out_max) {
  if (!(value > in_min)) return out_min;
  if (!(value < in_max)) return out_max;
  return ((value - in_min) / (in_max - in_min)) * (out_max - out_min) + out_min;
}

double spherical_distance(const SphericalState& source,
                          const SphericalState& target, double sphere_radius) {
  const double source_polar = heading_to_radians(source.polar);
  const double target_polar = heading_to_radians(target.polar);
  const double delta =
      heading_to_radians(wrap_heading(target.longitude - source.longitude));
  double value = std::cos(target_polar) * std::cos(source_polar) +
                 std::sin(target_polar) * std::sin(source_polar) *
                     std::cos(delta);
  value = std::max(-1.0, std::min(1.0, value));
  return std::acos(value) * sphere_radius;
}

double bearing_to(const SphericalState& source, const SphericalState& target) {
  const double source_polar = heading_to_radians(source.polar);
  const double target_polar = heading_to_radians(target.polar);
  const double delta =
      heading_to_radians(wrap_heading(target.longitude - source.longitude));
  double value = std::cos(target_polar) * std::cos(source_polar) +
                 std::sin(target_polar) * std::sin(source_polar) *
                     std::cos(delta);
  value = std::max(-1.0, std::min(1.0, value));
  const double arc = std::acos(value);
  if (arc == 0.0) {
    return 0.0;
  }
  value = (std::sin(source_polar) * std::cos(target_polar) -
           std::cos(source_polar) * std::sin(target_polar) * std::cos(delta)) /
          std::sin(arc);
  value = std::max(-1.0, std::min(1.0, value));
  double bearing = std::acos(value);
  if (heading_difference(source.longitude, target.longitude) < 0.0) {
    bearing = -bearing;
  }
  return radians_to_heading(bearing);
}

namespace {
void advance_bearing(SphericalState& state, double bearing, double arc_distance,
                     double sphere_radius) {
  bool reverse = false;
  if (arc_distance < 0.0) {
    reverse = true;
    arc_distance = -arc_distance;
    bearing = wrap_heading(bearing + 180.0);
  }
  const double old_bearing = heading_to_radians(bearing);
  const double arc_angle = arc_distance / sphere_radius;
  const double old_polar = heading_to_radians(state.polar);
  const double new_polar =
      std::acos(std::cos(old_polar) * std::cos(arc_angle) +
                std::sin(old_polar) * std::sin(arc_angle) * std::cos(old_bearing));
  const double inv_sin =
      new_polar < 0.00001 ? 99999999.0 : 1.0 / std::sin(new_polar);
  double value =
      (std::sin(old_polar) * std::cos(arc_angle) -
       std::cos(old_polar) * std::sin(arc_angle) * std::cos(old_bearing)) *
      inv_sin;
  value = std::max(-1.0, std::min(1.0, value));
  const double longitude_delta = std::acos(value);
  value = (std::sin(arc_angle) * std::cos(old_polar) -
           std::cos(arc_angle) * std::sin(old_polar) * std::cos(old_bearing)) *
          inv_sin;
  value = std::max(-1.0, std::min(1.0, value));
  const double new_bearing = std::acos(value);
  if (bearing > 180.0) {
    state.bearing = wrap_heading(radians_to_heading(k_pi + new_bearing));
    state.longitude =
        wrap_heading(state.longitude - radians_to_heading(longitude_delta));
  } else {
    state.bearing = wrap_heading(radians_to_heading(k_pi - new_bearing));
    state.longitude =
        wrap_heading(state.longitude + radians_to_heading(longitude_delta));
  }
  state.polar = radians_to_heading(new_polar);
  if (reverse) {
    state.bearing = wrap_heading(state.bearing + 180.0);
  }
}
} // namespace

SphericalState advance_along_bearing(const SphericalState& state,
                                     double travel_bearing, double arc_distance,
                                     double sphere_radius) {
  SphericalState result = state;
  const double relative =
      heading_difference(travel_bearing, result.bearing);
  advance_bearing(result, travel_bearing, arc_distance, sphere_radius);
  result.bearing = wrap_heading(travel_bearing + relative);
  return result;
}

SphericalState advance_and_travel_bearing(const SphericalState& state,
                                          double& travel_bearing,
                                          double arc_distance,
                                          double sphere_radius) {
  SphericalState result = state;
  const double relative =
      heading_difference(travel_bearing, result.bearing);
  advance_bearing(result, travel_bearing, arc_distance, sphere_radius);
  result.bearing = wrap_heading(travel_bearing + relative);
  return result;
}

} // namespace srhd::game::arcade
