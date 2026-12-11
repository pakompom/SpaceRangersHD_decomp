#include "srhd/game/arcade/journey.hpp"

namespace srhd::game::arcade {

void ArcadeJourney::build(const std::vector<ArcadeZone>& zones,
                          const std::vector<ArcadeZoneLink>& links) {
  count_ = static_cast<int>(zones.size());
  danger_.assign(static_cast<std::size_t>(count_), 0);
  adjacency_.assign(static_cast<std::size_t>(count_), {});
  for (int i = 0; i < count_; ++i) {
    danger_[static_cast<std::size_t>(i)] =
        zones[static_cast<std::size_t>(i)].kind;
  }
  for (const ArcadeZoneLink& link : links) {
    if (link.first < 0 || link.last < 0 || link.first >= count_ ||
        link.last >= count_) {
      continue;
    }
    adjacency_[static_cast<std::size_t>(link.first)].push_back(link.last);
    adjacency_[static_cast<std::size_t>(link.last)].push_back(link.first);
  }
}

int ArcadeJourney::danger(int zone) const {
  if (zone < 0 || zone >= count_) {
    return 0;
  }
  return danger_[static_cast<std::size_t>(zone)];
}

int ArcadeJourney::next_space(int current) const {
  if (current < 0 || current >= count_) {
    return -1;
  }
  int best = -1;
  for (const int neighbour : adjacency_[static_cast<std::size_t>(current)]) {
    if (best < 0 || danger_[static_cast<std::size_t>(neighbour)] <
                        danger_[static_cast<std::size_t>(best)] ||
        (danger_[static_cast<std::size_t>(neighbour)] ==
             danger_[static_cast<std::size_t>(best)] &&
         neighbour < best)) {
      best = neighbour;
    }
  }
  return best;
}

bool ArcadeJourney::should_enter_battle(int danger_value, unsigned int seed) {
  unsigned int state = seed == 0 ? 1u : seed;
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  if (danger_value <= 0) {
    return false;
  }
  return 1 + static_cast<int>(state % 100u) <= danger_value;
}

} // namespace srhd::game::arcade
