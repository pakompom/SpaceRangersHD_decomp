#include "srhd/core/crc32.hpp"

#include <array>
#include <stdexcept>

namespace srhd::core {
namespace {

constexpr std::uint32_t kReflectedPolynomial = 0xEDB88320u;

constexpr std::uint32_t make_entry(std::uint32_t value) {
  for (int bit = 0; bit < 8; ++bit) {
    value = (value & 1u) != 0 ? (value >> 1) ^ kReflectedPolynomial
                             : (value >> 1);
  }
  return value;
}

constexpr std::array<std::uint32_t, 256> make_table() {
  std::array<std::uint32_t, 256> table{};
  for (std::uint32_t index = 0; index < table.size(); ++index) {
    table[index] = make_entry(index);
  }
  return table;
}

constexpr auto kTable = make_table();

} // namespace

std::uint32_t crc32_init() noexcept { return kCrc32Initial; }

std::uint32_t crc32_update(std::uint32_t state, const std::uint8_t* data,
                           std::size_t size) {
  if (data == nullptr && size != 0) {
    throw std::runtime_error("CRC32 update received a null buffer with nonzero size");
  }
  for (std::size_t index = 0; index < size; ++index) {
    const std::uint32_t slot = (state ^ data[index]) & 0xFFu;
    state = kTable[slot] ^ (state >> 8);
  }
  return state;
}

std::uint32_t crc32_finish(std::uint32_t state) noexcept { return ~state; }

std::uint32_t crc32_compute(const std::uint8_t* data, std::size_t size) {
  return crc32_finish(crc32_update(crc32_init(), data, size));
}

} // namespace srhd::core
