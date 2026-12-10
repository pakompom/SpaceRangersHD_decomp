#pragma once

namespace srhd::game::space {

// TPointF of source/core/EC_Struct.pas:9, the single-precision point every world
// object position uses.
struct PointF {
  float x = 0.0f;
  float y = 0.0f;
};

// PolarDegreesToRadians of source/core/aMyFunction.pas:99.
inline constexpr float k_polar_degrees_to_radians = 0.01745329238474369049f;

// PointDistanceSquared of aMyFunction.pas:707: the difference is Single and the
// result is Single.
float point_distance_squared(PointF a, PointF b) noexcept;

// PointDistance of aMyFunction.pas:717: the difference is Single and the root is
// Double.
double point_distance(PointF a, PointF b) noexcept;

// PolarToPoint of aMyFunction.pas:343: X = sin(angle) * radius, Y = -cos(angle) *
// radius, with the angle clockwise from straight up and the point relative to the
// star at (0, 0).
PointF polar_to_point(double angle_degrees, double radius) noexcept;

// RadiansToHeadingDegrees of aMyFunction.pas:384: degrees clockwise from up,
// normalised once (a negative angle gains 360).
double radians_to_heading_degrees(double radians) noexcept;

// HeadingDegreesToRadians of aMyFunction.pas:392.
double heading_degrees_to_radians(double degrees) noexcept;

// WrapHeadingDegrees of aMyFunction.pas:419.
float wrap_heading_degrees(float degrees) noexcept;

// PointBearingDegrees of aMyFunction.pas:400: the bearing from `a` to `b`, degrees
// clockwise from up.
double point_bearing_degrees(PointF a, PointF b) noexcept;

// TPlanet.GetPosition of source/game/aPlanet.pas:3319: PolarToPoint(Orbit), with
// no addition of the star position, so the result is in the star system's local
// coordinates.
PointF planet_orbit_position(double orbit_radius,
                             double orbit_angle_degrees) noexcept;

} // namespace srhd::game::space