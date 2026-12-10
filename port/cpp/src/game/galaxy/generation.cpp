#include "srhd/game/galaxy/generation.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <utility>
#include <vector>

namespace srhd::game::galaxy {
namespace {

// Stream A: the Galaxy.RandomState recurrence NextRandomIntRange uses
// (aMyFunction.pas:201).  Cardinal arithmetic wraps like the original.
struct GalaxyRng {
  std::uint32_t state = 0;

  std::int32_t next_int(std::int32_t low, std::int32_t high) {
    const std::uint32_t old = state;
    state = state * 7981u + 567u + state / 7981u;
    if (state == old) {
      state = state * 7281u + 517u + state / 7181u;
    }
    const std::int32_t base = low < high ? low : high;
    const std::uint32_t span = static_cast<std::uint32_t>(
        low < high ? high - low + 1 : low - high + 1);
    return base + static_cast<std::int32_t>(state % span);
  }
};

// Stream B: a fixed 32-bit LCG standing in for the Delphi System.Random the port
// cannot reproduce from the provided sources, advanced in the same order.
struct DelphyRandom {
  std::uint32_t seed = 1;

  std::uint32_t next() { return seed = seed * 0x08088405u + 1u; }
  std::int32_t next_int(std::int32_t low, std::int32_t high) {
    const std::uint32_t span =
        static_cast<std::uint32_t>(high - low + 1);
    return low + static_cast<std::int32_t>(next() % span);
  }
};

int round_half_even(double value) {
  return static_cast<int>(std::nearbyint(value));
}

} // namespace

GeneratedGalaxy generate_galaxy(std::uint32_t seed,
                                const GenerationConfig& config) {
  GeneratedGalaxy galaxy;
  galaxy.generation_seed = seed;

  const std::uint32_t star_count =
      config.star_count == 0 ? 73u : config.star_count;
  const std::int32_t size_x = config.size_x;
  const std::int32_t size_y = config.size_y;

  // A coarse grid holds every star so the layout guarantees the minimum spacing
  // without retries: a cell wide enough that horizontal neighbours differ by at
  // least seven in X after the jitter, which also rules out the forbidden
  // |dx| < 7 && |dy| < 2 pairs.
  const int columns = 11;
  const int rows = 7;
  const int cell_count = columns * rows;
  if (static_cast<int>(star_count) > cell_count) {
    return galaxy; // not used with the shipped 73 <= 77
  }
  const int x0 = 8;
  const int x1 = size_x - 8;
  const int y0 = 5;
  const int y1 = size_y - 8;

  // Shuffle the cell indices so the stars spread out deterministically.
  std::vector<int> cells(static_cast<std::size_t>(cell_count));
  std::iota(cells.begin(), cells.end(), 0);
  DelphyRandom random;
  random.seed = seed ^ 0x9E3779B9u;
  if (random.seed == 0) {
    random.seed = 1;
  }
  for (int i = cell_count - 1; i > 0; --i) {
    const std::int32_t j = random.next_int(0, i);
    std::swap(cells[static_cast<std::size_t>(i)],
              cells[static_cast<std::size_t>(j)]);
  }

  GalaxyRng stream_a;
  stream_a.state = seed;
  galaxy.stars.reserve(star_count);
  for (std::uint32_t index = 0; index < star_count; ++index) {
    const int cell = cells[static_cast<std::size_t>(index)];
    const int column = cell % columns;
    const int row = cell / columns;
    const double center_x =
        columns == 1 ? x0 : x0 + (x1 - x0) * (static_cast<double>(column) /
                                              (columns - 1));
    const double center_y =
        rows == 1 ? y0 : y0 + (y1 - y0) * (static_cast<double>(row) / (rows - 1));
    int x = round_half_even(center_x) + random.next_int(-2, 2);
    int y = round_half_even(center_y) + random.next_int(-2, 2);
    if (x < x0) x = x0;
    if (x > x1) x = x1;
    if (y < y0) y = y0;
    if (y > y1) y = y1;

    GeneratedStar star;
    star.id = index + 1;
    star.x = static_cast<float>(x);
    star.y = static_cast<float>(y);
    star.control_faction = 0; // sfCoalition at generation
    star.random_state = static_cast<std::uint32_t>(
        stream_a.next_int(100000, 0x7FFFFFFF));
    star.constellation = -1;
    galaxy.stars.push_back(std::move(star));
  }
  galaxy.galaxy_random_state = stream_a.state;

  // G2: twenty constellations on a 5x4 center grid.
  const int constellation_count = config.constellation_count;
  if (constellation_count > 0) {
    galaxy.constellations.resize(static_cast<std::size_t>(constellation_count));
    const int center_columns = 5;
    const int center_rows =
        (constellation_count + center_columns - 1) / center_columns;
    for (int index = 0; index < constellation_count; ++index) {
      GeneratedConstellation& constellation =
          galaxy.constellations[static_cast<std::size_t>(index)];
      constellation.id = static_cast<std::uint32_t>(index) + 1;
      const int column = index % center_columns;
      const int row = index / center_columns;
      constellation.center_x = static_cast<float>(
          center_columns == 1
              ? x0
              : x0 + (x1 - x0) * (static_cast<double>(column) /
                                  (center_columns - 1)));
      constellation.center_y = static_cast<float>(
          center_rows == 1
              ? y0
              : y0 + (y1 - y0) * (static_cast<double>(row) /
                                  (center_rows - 1)));
    }

    // Membership: the original formula, with the I >= 51 reassignment proxied by
    // "fewest stars" (largest area per star) since the port has no outline areas.
    const double reassign_threshold =
        static_cast<double>(star_count) / 1.46;
    for (std::uint32_t index = 0; index < star_count; ++index) {
      const int i = static_cast<int>(index);
      int target = 0;
      if (i == 70 || i == 71) {
        target = constellation_count - 1;
      } else {
        if (i < 65) {
          target = i % 18;
        } else {
          target = 18;
          if (i > 68) {
            target = i % (constellation_count - 1);
          }
        }
        if (static_cast<double>(i) > reassign_threshold &&
            random.next() % 1000u < 600u) {
          int fewest = 0;
          for (int c = 1; c < constellation_count; ++c) {
            if (galaxy.constellations[static_cast<std::size_t>(c)].stars.size() <
                galaxy.constellations[static_cast<std::size_t>(fewest)]
                    .stars.size()) {
              fewest = c;
            }
          }
          target = fewest;
        }
      }
      if (target < 0 || target >= constellation_count) {
        target = 0;
      }
      galaxy.stars[index].constellation = target;
      galaxy.constellations[static_cast<std::size_t>(target)].stars.push_back(i);
    }

    // Simplified symmetric adjacency: each constellation joins its two nearest
    // centers.
    std::vector<std::vector<char>> linked(
        static_cast<std::size_t>(constellation_count),
        std::vector<char>(static_cast<std::size_t>(constellation_count), 0));
    for (int c = 0; c < constellation_count; ++c) {
      std::vector<std::pair<float, int>> by_distance;
      for (int other = 0; other < constellation_count; ++other) {
        if (other == c) {
          continue;
        }
        const float dx =
            galaxy.constellations[static_cast<std::size_t>(c)].center_x -
            galaxy.constellations[static_cast<std::size_t>(other)].center_x;
        const float dy =
            galaxy.constellations[static_cast<std::size_t>(c)].center_y -
            galaxy.constellations[static_cast<std::size_t>(other)].center_y;
        by_distance.emplace_back(dx * dx + dy * dy, other);
      }
      std::stable_sort(by_distance.begin(), by_distance.end(),
                       [](const auto& left, const auto& right) {
                         return left.first < right.first;
                       });
      const int neighbours =
          std::min<int>(2, static_cast<int>(by_distance.size()));
      for (int n = 0; n < neighbours; ++n) {
        const int other = by_distance[static_cast<std::size_t>(n)].second;
        linked[static_cast<std::size_t>(c)][static_cast<std::size_t>(other)] = 1;
        linked[static_cast<std::size_t>(other)][static_cast<std::size_t>(c)] = 1;
      }
    }
    for (int c = 0; c < constellation_count; ++c) {
      for (int other = 0; other < constellation_count; ++other) {
        if (linked[static_cast<std::size_t>(c)][static_cast<std::size_t>(other)] != 0) {
          galaxy.constellations[static_cast<std::size_t>(c)].adjacent.push_back(
              other);
        }
      }
    }

    // Home-distance tiers by center distance to the map middle; the nearest
    // constellations are visible (a proxy for the home outline).
    const double map_x = size_x / 2.0;
    const double map_y = size_y / 2.0;
    std::vector<std::pair<double, int>> ranked;
    for (int c = 0; c < constellation_count; ++c) {
      const double dx =
          galaxy.constellations[static_cast<std::size_t>(c)].center_x - map_x;
      const double dy =
          galaxy.constellations[static_cast<std::size_t>(c)].center_y - map_y;
      ranked.emplace_back(dx * dx + dy * dy, c);
    }
    std::stable_sort(ranked.begin(), ranked.end(),
                     [](const auto& left, const auto& right) {
                       return left.first < right.first;
                     });
    for (std::size_t rank = 0; rank < ranked.size(); ++rank) {
      GeneratedConstellation& constellation =
          galaxy.constellations[static_cast<std::size_t>(ranked[rank].second)];
      const std::uint8_t tier = rank < 3    ? 0
                                : rank < 7  ? 1
                                : rank < 12 ? 2
                                            : 3;
      constellation.home_distance_tier = tier;
      constellation.visible = tier == 0;
    }
  }

  return galaxy;
}

} // namespace srhd::game::galaxy