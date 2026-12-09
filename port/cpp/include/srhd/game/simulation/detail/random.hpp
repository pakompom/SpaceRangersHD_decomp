#pragma once

#include <cstdint>

namespace srhd::game::simulation::detail {

int next_int_range(int bound_a, int bound_b, std::uint32_t& seed) noexcept;

double next_unit_float(std::uint32_t& seed) noexcept;

double next_float_range(double bound_a, double bound_b,
                        std::uint32_t& seed) noexcept;

} // namespace srhd::game::simulation::detail
