#pragma once

namespace srhd::game::arcade {

// Camera distance transition (zoom-out/zoom-in) used by the arcade view changes.
struct CameraTransition {
  double distance = 2300.0;

  // Moves toward `target` by `up`/`down` and returns true at the target.
  bool update(double target, double up, double down);
  bool zoom_out(double far_distance);
  bool zoom_in(double near_distance);
};

} // namespace srhd::game::arcade
