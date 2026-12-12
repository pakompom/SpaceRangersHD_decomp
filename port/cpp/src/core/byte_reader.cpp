#include "srhd/core/byte_reader.hpp"

#include <cstring>
#include <stdexcept>
#include <string>

namespace srhd::core {
namespace {

std::runtime_error truncated(std::size_t available, std::size_t needed) {
  return std::runtime_error("Not enough bytes to read " +
                            std::to_string(needed) + " bytes (" +
                            std::to_string(available) + " available)");
}

} // namespace

std::uint16_t decode_u16_le(const std::uint8_t* data) noexcept {
  return static_cast<std::uint16_t>(
      static_cast<std::uint16_t>(data[0]) |
      static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[1]) << 8));
}

std::uint32_t decode_u32_le(const std::uint8_t* data) noexcept {
  return static_cast<std::uint32_t>(data[0]) |
         (static_cast<std::uint32_t>(data[1]) << 8) |
         (static_cast<std::uint32_t>(data[2]) << 16) |
         (static_cast<std::uint32_t>(data[3]) << 24);
}

std::int32_t decode_i32_le(const std::uint8_t* data) noexcept {
  const std::uint32_t bits = decode_u32_le(data);
  std::int32_t value = 0;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

float decode_f32_le(const std::uint8_t* data) noexcept {
  const std::uint32_t bits = decode_u32_le(data);
  float value = 0.0f;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

ByteReader::ByteReader(const std::uint8_t* data, std::size_t size)
    : data_(data), size_(size), offset_(0) {
  if (data == nullptr && size != 0) {
    throw std::runtime_error("ByteReader received a null buffer with nonzero size");
  }
}

void ByteReader::require(std::size_t count) const {
  if (count > remaining()) {
    throw truncated(remaining(), count);
  }
}

std::uint16_t ByteReader::read_u16() {
  require(2);
  const std::uint16_t value = decode_u16_le(data_ + offset_);
  offset_ += 2;
  return value;
}

std::uint32_t ByteReader::read_u32() {
  require(4);
  const std::uint32_t value = decode_u32_le(data_ + offset_);
  offset_ += 4;
  return value;
}

std::int32_t ByteReader::read_i32() {
  require(4);
  const std::int32_t value = decode_i32_le(data_ + offset_);
  offset_ += 4;
  return value;
}

float ByteReader::read_f32() {
  require(4);
  const float value = decode_f32_le(data_ + offset_);
  offset_ += 4;
  return value;
}

void ByteReader::skip(std::size_t count) {
  require(count);
  offset_ += count;
}

double ByteReader::read_f64() {
  require(8);
  std::uint64_t bits = 0;
  for (int byte = 0; byte < 8; ++byte) {
    bits |= static_cast<std::uint64_t>(data_[offset_ + byte]) << (8 * byte);
  }
  offset_ += 8;
  double value = 0.0;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

void ByteReader::read_bytes(void* destination, std::size_t count) {
  require(count);
  if (count != 0) {
    std::memcpy(destination, data_ + offset_, count);
    offset_ += count;
  }
}

} // namespace srhd::core
