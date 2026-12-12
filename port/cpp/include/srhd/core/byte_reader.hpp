#pragma once

#include <cstddef>
#include <cstdint>

namespace srhd::core {

std::uint16_t decode_u16_le(const std::uint8_t* data) noexcept;
std::uint32_t decode_u32_le(const std::uint8_t* data) noexcept;
std::int32_t decode_i32_le(const std::uint8_t* data) noexcept;
float decode_f32_le(const std::uint8_t* data) noexcept;

class ByteReader {
public:
  ByteReader(const std::uint8_t* data, std::size_t size);

  std::uint16_t read_u16();
  std::uint32_t read_u32();
  std::int32_t read_i32();
  float read_f32();
  double read_f64();
  void read_bytes(void* destination, std::size_t count);

  void skip(std::size_t count);
  std::size_t offset() const noexcept { return offset_; }
  std::size_t remaining() const noexcept { return size_ - offset_; }

private:
  void require(std::size_t count) const;

  const std::uint8_t* data_;
  std::size_t size_;
  std::size_t offset_;
};

} // namespace srhd::core
