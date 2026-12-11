#pragma once

#include "srhd/game/arcade/map.hpp"

#include <vector>

namespace srhd::game::arcade {

// A zone navigation graph: links weighted by the spherical distance between the
// zone centres, with an all-pairs next-hop table (ab_Zone route relaxation).
class ZoneGraph {
 public:
  void build(const std::vector<ArcadeZone>& zones,
             const std::vector<ArcadeZoneLink>& links, double sphere_radius);

  int zone_count() const noexcept { return count_; }
  bool connected(int from, int to) const;
  // The first step from `from` toward `to`, or -1.
  int next_hop(int from, int to) const;
  double route_distance(int from, int to) const;

 private:
  int count_ = 0;
  std::vector<std::vector<double>> distance_;
  std::vector<std::vector<int>> next_;
};

} // namespace srhd::game::arcade
