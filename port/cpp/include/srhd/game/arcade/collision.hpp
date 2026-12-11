#pragma once

namespace srhd::game::arcade {

struct Vec2 {
  double x = 0.0;
  double y = 0.0;
};

// Reflects `movement` (origin -> origin+movement) off the segment a-b, scaling
// the reflected vector by `damping` (0.8 in the original).  The movement
// parameter has no upper bound, matching the source's pre-contact bounce.
// Returns true when the segment is crossed.
bool collide_and_reflect(Vec2& movement, Vec2 a, Vec2 b, double damping = 0.8);

} // namespace srhd::game::arcade
