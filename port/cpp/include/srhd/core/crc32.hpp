#pragma once

#include <cstddef>
#include <cstdint>

namespace srhd::core {

constexpr std::uint32_t kCrc32Initial = 0xFFFFFFFFu;

std::uint32_t crc32_init() noexcept;
std::uint32_t crc32_update(std::uint32_t state, const std::uint8_t* data,
                           std::size_t size);
std::uint32_t crc32_finish(std::uint32_t state) noexcept;
std::uint32_t crc32_compute(const std::uint8_t* data, std::size_t size);

} // namespace srhd::core
