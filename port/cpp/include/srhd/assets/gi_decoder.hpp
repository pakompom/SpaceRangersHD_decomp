#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "srhd/slice_contract.hpp"

namespace srhd::assets {

srhd::slice::Image decode_gi(const std::uint8_t* bytes, std::size_t size);

srhd::slice::Image decode_gi(const std::vector<std::uint8_t>& bytes);

} // namespace srhd::assets
