#include "srhd/core/rng.hpp"

#include <algorithm>
#include <cstdint>

namespace srhd::core {

std::uint32_t step_random_seed(std::uint32_t seed) noexcept {
  return seed * 7981u + 567u;
}

int seeded_random_int_range(int bound_a, int bound_b,
                            std::uint32_t seed) noexcept {
  const std::int64_t low = std::min(bound_a, bound_b);
  const std::int64_t high = std::max(bound_a, bound_b);
  const std::uint32_t limit =
      static_cast<std::uint32_t>(static_cast<std::uint64_t>(high - low + 1));
  return static_cast<int>(static_cast<std::int64_t>(seed % limit) + low);
}

int random_int_range(int bound_a, int bound_b, std::uint32_t& seed) noexcept {
  seed = step_random_seed(seed);
  return seeded_random_int_range(bound_a, bound_b, seed);
}

} // namespace srhd::core
