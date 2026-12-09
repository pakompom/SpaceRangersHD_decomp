#pragma once

#include <cstdint>

namespace srhd::core {

std::uint32_t step_random_seed(std::uint32_t seed) noexcept;

int seeded_random_int_range(int bound_a, int bound_b, std::uint32_t seed) noexcept;

int random_int_range(int bound_a, int bound_b, std::uint32_t& seed) noexcept;

} // namespace srhd::core
