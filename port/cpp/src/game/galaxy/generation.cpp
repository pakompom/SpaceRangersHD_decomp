#include "srhd/game/galaxy/generation.hpp"

#include <cmath>
#include <cstddef>
#include <numeric>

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
  return galaxy;
}

} // namespace srhd::game::galaxy