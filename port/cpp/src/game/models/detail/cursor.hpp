#pragma once

#include "srhd/core/byte_reader.hpp"
#include "srhd/game/models/model_error.hpp"
#include "srhd/resources/byte_buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace srhd::game::models::detail {

inline constexpr std::size_t kMaxWideStringUnits = 4096;

class Stream {
public:
  explicit Stream(srhd::resources::ByteBuffer& buffer) : buffer_(buffer) {}

  std::uint8_t byte() {
    require(1);
    return buffer_.get_byte();
  }

  std::uint16_t u16() {
    require(2);
    const auto value = core::ByteReader(current(), 2).read_u16();
    advance(2);
    return value;
  }

  std::uint32_t u32() {
    require(4);
    const auto value = core::ByteReader(current(), 4).read_u32();
    advance(4);
    return value;
  }

  std::int32_t i32() {
    require(4);
    const auto value = core::ByteReader(current(), 4).read_i32();
    advance(4);
    return value;
  }

  float f32() {
    require(4);
    const auto value = core::ByteReader(current(), 4).read_f32();
    advance(4);
    return value;
  }

  std::u16string wide_string() {
    std::u16string result;
    for (;;) {
      const std::uint16_t unit = u16();
      if (unit == 0) {
        return result;
      }
      if (result.size() >= kMaxWideStringUnits) {
        throw ModelFormatError("model wide string exceeds limit");
      }
      result.push_back(static_cast<char16_t>(unit));
    }
  }

  std::size_t remaining() const noexcept {
    return buffer_.size() - buffer_.position();
  }

private:
  const std::uint8_t* current() const noexcept {
    const std::uint8_t* data = buffer_.data();
    return data == nullptr ? data : data + buffer_.position();
  }

  void require(std::size_t count) const {
    if (count > remaining()) {
      throw ModelFormatError("truncated model buffer");
    }
  }

  void advance(std::size_t count) {
    buffer_.set_position(buffer_.position() + count);
  }

  srhd::resources::ByteBuffer& buffer_;
};

} // namespace srhd::game::models::detail
