#include "srhd/game/arcade/transition.hpp"

#include <algorithm>

namespace srhd::game::arcade {

bool CameraTransition::update(double target, double up, double down) {
  if (distance < target) {
    distance = std::min(target, distance + up);
  } else if (distance > target) {
    distance = std::max(target, distance - down);
  }
  return distance == target;
}

bool CameraTransition::zoom_out(double far_distance) {
  return update(far_distance, 20.0, 5.0);
}

bool CameraTransition::zoom_in(double near_distance) {
  return update(near_distance, 50.0, 10.0);
}

} // namespace srhd::game::arcade
