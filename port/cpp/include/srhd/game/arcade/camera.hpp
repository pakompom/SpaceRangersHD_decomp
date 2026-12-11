#pragma once

namespace srhd::game::arcade {

// A perspective camera looking at the arcade sphere origin from D along
// Sph(longitude, polar).  bearing is a view-space roll (0 for now).
struct ArcadeCamera {
  double longitude = 0.0;   // degrees
  double polar = 90.0;      // degrees
  double bearing = 0.0;     // degrees (roll)
  double distance = 2300.0; // D
  double fov_degrees = 88.0;
  double scale = 960.0;
  double center_x = 480.0;
  double center_y = 272.0;
};

// Projects a sphere point (lon/polar degrees at `radius`) to screen pixels.
// Returns false when the point is on the back hemisphere or behind the camera.
bool project_point(const ArcadeCamera& camera, double longitude, double polar,
                   double radius, double& screen_x, double& screen_y);

// Same as project_point but also returns the view-space depth zv (distance
// along the camera axis); larger values are farther from the camera.
bool project_point_depth(const ArcadeCamera& camera, double longitude,
                         double polar, double radius, double& screen_x,
                         double& screen_y, double& depth);

// For a point that does not project (behind the camera), computes an edge
// anchor (margin pixels from the border) in the direction of the point and
// returns true.  Returns false when the point is on screen.
bool offscreen_anchor(const ArcadeCamera& camera, double longitude, double polar,
                      double margin, double& screen_x, double& screen_y);

} // namespace srhd::game::arcade
