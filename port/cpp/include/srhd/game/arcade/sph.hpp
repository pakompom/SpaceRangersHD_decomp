#pragma once

namespace srhd::game::arcade {

struct SphericalState {
  double longitude = 0.0;  // degrees, [0,360)
  double polar = 90.0;     // degrees, 0..180
  double bearing = 0.0;    // degrees, [0,360)
};

double wrap_heading(double angle);
double heading_difference(double from, double to);
double remap_clamped(double value, double in_min, double in_max, double out_min,
                     double out_max);
double spherical_distance(const SphericalState& source,
                          const SphericalState& target, double sphere_radius);

// Absolute bearing (degrees, zero up, clockwise) from source to target.
double bearing_to(const SphericalState& source, const SphericalState& target);

// AdvanceSphericalStateAlongBearing: moves `state` `arc_distance` along a travel
// bearing and keeps its own bearing relative to that travel.
SphericalState advance_along_bearing(const SphericalState& state,
                                     double travel_bearing, double arc_distance,
                                     double sphere_radius);

// AdvanceSphericalStateAndTravelBearing: the same, but also updates the travel
// bearing in place to the resulting bearing.
SphericalState advance_and_travel_bearing(const SphericalState& state,
                                          double& travel_bearing,
                                          double arc_distance,
                                          double sphere_radius);

} // namespace srhd::game::arcade
