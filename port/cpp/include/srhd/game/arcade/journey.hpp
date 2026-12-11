#pragma once

#include "srhd/game/arcade/map.hpp"

#include <vector>

namespace srhd::game::arcade {

// The arcade map-to-map journey: zone adjacency with a danger value per zone.
class ArcadeJourney {
 public:
  void build(const std::vector<ArcadeZone>& zones,
             const std::vector<ArcadeZoneLink>& links);

  int zone_count() const noexcept { return count_; }
  int danger(int zone) const;
  // The next space from `current`: the neighbouring zone with the lowest danger
  // (ties by id), or -1.
  int next_space(int current) const;
  // Roll 1..100 <= danger.
  static bool should_enter_battle(int danger, unsigned int seed);

 private:
  int count_ = 0;
  std::vector<int> danger_;
  std::vector<std::vector<int>> adjacency_;
};

} // namespace srhd::game::arcade
