#include "srhd/game/simulation/detail/random.hpp"

#include "srhd/core/rng.hpp"

#include <cmath>
#include <cstdint>

namespace srhd::game::simulation::detail {

int next_int_range(int bound_a, int bound_b, std::uint32_t& seed) noexcept {
  const std::uint32_t old_seed = seed;
  seed = srhd::core::step_random_seed(seed) + seed / 7981u;
  if (seed == old_seed) {
    seed = seed * 7281u + 517u + seed / 7181u;
  }
  return srhd::core::seeded_random_int_range(bound_a, bound_b, seed);
}

double next_unit_float(std::uint32_t& seed) noexcept {
  const std::uint32_t old_seed = seed;
  seed = srhd::core::step_random_seed(seed) + 5604u;
  if (seed == old_seed) {
    seed = seed * 5331u + 3417u;
  }
  const double scaled = static_cast<double>(seed) / 10011001.0;
  return scaled - std::floor(scaled);
}

double next_float_range(double bound_a, double bound_b,
                        std::uint32_t& seed) noexcept {
  const std::uint32_t old_seed = seed;
  seed = srhd::core::step_random_seed(seed) + seed / 7931u;
  if (seed == old_seed) {
    seed = seed * 6281u + 317u + seed / 7311u;
  }
  const int low = static_cast<int>(std::trunc(bound_a * 1000.0 + 1.0));
  const int high = static_cast<int>(std::trunc(bound_b * 1000.0 + 1.0));
  return static_cast<double>(
             srhd::core::seeded_random_int_range(low, high, seed)) /
         1000.0;
}

} // namespace srhd::game::simulation::detail
