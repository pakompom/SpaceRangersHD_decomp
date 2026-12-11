#include "srhd/game/arcade/nav.hpp"

#include "srhd/game/arcade/sph.hpp"

#include <cmath>

namespace srhd::game::arcade {
namespace {
constexpr double k_infinity = 1e30;
SphericalState state_of(const ArcadeZone& zone) {
  SphericalState state;
  state.longitude = zone.longitude;
  state.polar = zone.polar_angle;
  return state;
}
} // namespace

void ZoneGraph::build(const std::vector<ArcadeZone>& zones,
                      const std::vector<ArcadeZoneLink>& links,
                      double sphere_radius) {
  count_ = static_cast<int>(zones.size());
  distance_.assign(static_cast<std::size_t>(count_),
                   std::vector<double>(static_cast<std::size_t>(count_),
                                       k_infinity));
  next_.assign(static_cast<std::size_t>(count_),
               std::vector<int>(static_cast<std::size_t>(count_), -1));
  for (int i = 0; i < count_; ++i) {
    distance_[static_cast<std::size_t>(i)][static_cast<std::size_t>(i)] = 0.0;
  }
  for (const ArcadeZoneLink& link : links) {
    if (link.first < 0 || link.last < 0 || link.first >= count_ ||
        link.last >= count_) {
      continue;
    }
    const double weight = spherical_distance(
        state_of(zones[static_cast<std::size_t>(link.first)]),
        state_of(zones[static_cast<std::size_t>(link.last)]), sphere_radius);
    for (const auto pair : {std::pair<int, int>{link.first, link.last},
                            std::pair<int, int>{link.last, link.first}}) {
      auto& slot = distance_[static_cast<std::size_t>(pair.first)]
                            [static_cast<std::size_t>(pair.second)];
      if (weight < slot) {
        slot = weight;
        next_[static_cast<std::size_t>(pair.first)]
             [static_cast<std::size_t>(pair.second)] = pair.second;
      }
    }
  }
  for (int k = 0; k < count_; ++k) {
    for (int i = 0; i < count_; ++i) {
      if (distance_[static_cast<std::size_t>(i)][static_cast<std::size_t>(k)] >=
          k_infinity) {
        continue;
      }
      for (int j = 0; j < count_; ++j) {
        const double through =
            distance_[static_cast<std::size_t>(i)][static_cast<std::size_t>(k)] +
            distance_[static_cast<std::size_t>(k)][static_cast<std::size_t>(j)];
        if (through <
            distance_[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)]) {
          distance_[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)] =
              through;
          next_[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)] =
              next_[static_cast<std::size_t>(i)][static_cast<std::size_t>(k)];
        }
      }
    }
  }
}

bool ZoneGraph::connected(int from, int to) const {
  if (from < 0 || to < 0 || from >= count_ || to >= count_) {
    return false;
  }
  if (from == to) {
    return true;
  }
  return distance_[static_cast<std::size_t>(from)][static_cast<std::size_t>(to)] <
         k_infinity;
}

int ZoneGraph::next_hop(int from, int to) const {
  if (!connected(from, to) || from == to) {
    return -1;
  }
  return next_[static_cast<std::size_t>(from)][static_cast<std::size_t>(to)];
}

double ZoneGraph::route_distance(int from, int to) const {
  if (from < 0 || to < 0 || from >= count_ || to >= count_) {
    return k_infinity;
  }
  return distance_[static_cast<std::size_t>(from)][static_cast<std::size_t>(to)];
}

} // namespace srhd::game::arcade
