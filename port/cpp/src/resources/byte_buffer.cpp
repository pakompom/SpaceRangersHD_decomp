#include "srhd/resources/byte_buffer.hpp"

#include "srhd/core/crc32.hpp"
#include "srhd/core/text.hpp"
#include "resources/text_codec.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <utility>

#include <zlib.h>

namespace srhd::resources {
namespace {

void put_u16(std::vector<std::uint8_t>& bytes, std::size_t offset,
             std::uint16_t value) {
  bytes[offset] = static_cast<std::uint8_t>(value);
  bytes[offset + 1] = static_cast<std::uint8_t>(value >> 8);
}

void put_u32(std::vector<std::uint8_t>& bytes, std::size_t offset,
             std::uint32_t value) {
  for (std::size_t index = 0; index < 4; ++index) {
    bytes[offset + index] = static_cast<std::uint8_t>(value >> (8 * index));
  }
}

std::uint16_t load_u16(const std::vector<std::uint8_t>& bytes,
                       std::size_t offset) {
  return static_cast<std::uint16_t>(
      static_cast<std::uint16_t>(bytes[offset]) |
      static_cast<std::uint16_t>(
          static_cast<std::uint16_t>(bytes[offset + 1]) << 8));
}

std::uint32_t load_u32(const std::vector<std::uint8_t>& bytes,
                       std::size_t offset) {
  std::uint32_t value = 0;
  for (std::size_t index = 0; index < 4; ++index) {
    value |= static_cast<std::uint32_t>(bytes[offset + index])
             << (8 * index);
  }
  return value;
}

std::uint8_t next_xor_byte(std::int64_t& state) {
  const std::int64_t high = state / 127773;
  const std::int64_t low = state % 127773;
  const std::int64_t product = 16807 * low - 2836 * high;
  auto wrapped = static_cast<std::int32_t>(static_cast<std::uint32_t>(product));
  if (wrapped <= 0) {
    wrapped = static_cast<std::int32_t>(
        static_cast<std::uint64_t>(wrapped) + 0x7FFFFFFFu);
  }
  state = wrapped;
  const auto stream_value = static_cast<std::uint64_t>(wrapped) - 1u;
  return static_cast<std::uint8_t>(stream_value);
}

} // namespace

ByteBuffer::ByteBuffer(std::vector<std::uint8_t> bytes)
    : data_(std::move(bytes)) {}

ByteBuffer::ByteBuffer(const std::uint8_t* data, std::size_t size) {
  if (size != 0 && data == nullptr) {
    throw std::runtime_error("ByteBuffer source is null");
  }
  if (size != 0) {
    data_.assign(data, data + size);
  }
}

void ByteBuffer::clear() noexcept {
  data_.clear();
  position_ = 0;
}

void ByteBuffer::set_size(std::size_t size) {
  if (size == 0) {
    clear();
    return;
  }
  data_.resize(size);
  position_ = std::min(position_, size);
}

void ByteBuffer::set_position(std::size_t position) {
  if (position > data_.size()) {
    throw std::runtime_error("ByteBuffer position is outside the payload");
  }
  position_ = position;
}

void ByteBuffer::ensure_write_capacity(std::size_t added) {
  if (added == 0) {
    throw std::runtime_error("ByteBuffer added byte count must be positive");
  }
  if (added > data_.size() - position_) {
    data_.resize(position_ + added);
  }
}

void ByteBuffer::require(std::size_t offset, std::size_t count) const {
  if (offset > data_.size() || count > data_.size() - offset) {
    throw std::runtime_error("ByteBuffer read is outside the payload");
  }
}

void ByteBuffer::ensure_writable(std::size_t offset, std::size_t count) {
  if (offset > data_.size() || count > data_.size() - offset) {
    if (offset > data_.size()) {
      throw std::runtime_error("ByteBuffer write offset is outside the payload");
    }
    data_.resize(offset + count);
  }
}

void ByteBuffer::add_bytes(const void* source, std::size_t count) {
  if (count == 0) {
    return;
  }
  if (source == nullptr) {
    throw std::runtime_error("ByteBuffer source is null");
  }
  ensure_write_capacity(count);
  std::memcpy(data_.data() + position_, source, count);
  position_ += count;
}

void ByteBuffer::add_byte(std::uint8_t value) {
  ensure_write_capacity(1);
  data_[position_++] = value;
}

void ByteBuffer::add_u16(std::uint16_t value) {
  ensure_write_capacity(2);
  put_u16(data_, position_, value);
  position_ += 2;
}

void ByteBuffer::add_u32(std::uint32_t value) {
  ensure_write_capacity(4);
  put_u32(data_, position_, value);
  position_ += 4;
}

void ByteBuffer::add_i32(std::int32_t value) {
  add_u32(static_cast<std::uint32_t>(value));
}

void ByteBuffer::add_i64(std::int64_t value) {
  const auto bits = static_cast<std::uint64_t>(value);
  add_u32(static_cast<std::uint32_t>(bits));
  add_u32(static_cast<std::uint32_t>(bits >> 32));
}

void ByteBuffer::add_f32(float value) {
  std::uint32_t bits = 0;
  static_assert(sizeof(bits) == sizeof(value));
  std::memcpy(&bits, &value, sizeof(bits));
  add_u32(bits);
}

void ByteBuffer::add_f64(double value) {
  std::uint64_t bits = 0;
  static_assert(sizeof(bits) == sizeof(value));
  std::memcpy(&bits, &value, sizeof(bits));
  add_u32(static_cast<std::uint32_t>(bits));
  add_u32(static_cast<std::uint32_t>(bits >> 32));
}

void ByteBuffer::add_bool(bool value) {
  add_byte(value ? 1u : 0u);
}

void ByteBuffer::add_cstring(std::string_view value) {
  add_bytes(value.data(), value.size());
  add_byte(0);
}

void ByteBuffer::add_wide_string_z(std::u16string_view value) {
  for (const char16_t unit : value) {
    add_u16(static_cast<std::uint16_t>(unit));
  }
  add_u16(0);
}

void ByteBuffer::add_wide_string_utf8(std::string_view value) {
  add_wide_string_z(detail::utf8_to_utf16(value));
}

void ByteBuffer::add_raw(std::string_view value) {
  add_bytes(value.data(), value.size());
}

void ByteBuffer::add_wide_raw(std::u16string_view value) {
  for (const char16_t unit : value) {
    add_u16(static_cast<std::uint16_t>(unit));
  }
}

void ByteBuffer::add_wide_raw_utf8(std::string_view value) {
  const auto units = detail::utf8_to_utf16(value);
  add_wide_raw(units);
}

void ByteBuffer::add_buffer(const ByteBuffer& source) {
  add_u32(static_cast<std::uint32_t>(source.size()));
  add_bytes(source.data(), source.size());
}

void ByteBuffer::set_byte_at(std::size_t offset, std::uint8_t value) {
  ensure_writable(offset, 1);
  data_[offset] = value;
}

void ByteBuffer::set_u32_at(std::size_t offset, std::uint32_t value) {
  ensure_writable(offset, 4);
  put_u32(data_, offset, value);
}

std::uint8_t ByteBuffer::get_byte_at(std::size_t offset) const {
  require(offset, 1);
  return data_[offset];
}

std::uint32_t ByteBuffer::get_u32_at(std::size_t offset) const {
  require(offset, 4);
  return load_u32(data_, offset);
}

std::int32_t ByteBuffer::get_i32_at(std::size_t offset) const {
  return static_cast<std::int32_t>(get_u32_at(offset));
}

void ByteBuffer::read_bytes(void* destination, std::size_t count) {
  if (count == 0) {
    return;
  }
  if (destination == nullptr) {
    throw std::runtime_error("ByteBuffer destination is null");
  }
  require(position_, count);
  std::memcpy(destination, data_.data() + position_, count);
  position_ += count;
}

std::uint8_t ByteBuffer::get_byte() {
  require(position_, 1);
  return data_[position_++];
}

std::uint16_t ByteBuffer::get_u16() {
  require(position_, 2);
  const auto value = load_u16(data_, position_);
  position_ += 2;
  return value;
}

std::uint32_t ByteBuffer::get_u32() {
  require(position_, 4);
  const auto value = load_u32(data_, position_);
  position_ += 4;
  return value;
}

std::int32_t ByteBuffer::get_i32() {
  return static_cast<std::int32_t>(get_u32());
}

std::int64_t ByteBuffer::get_i64() {
  const auto low = get_u32();
  const auto high = get_u32();
  return static_cast<std::int64_t>(
      static_cast<std::uint64_t>(low) |
      (static_cast<std::uint64_t>(high) << 32));
}

float ByteBuffer::get_f32() {
  const auto bits = get_u32();
  float value = 0.0f;
  static_assert(sizeof(bits) == sizeof(value));
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

double ByteBuffer::get_f64() {
  const auto low = get_u32();
  const auto high = get_u32();
  const auto bits = static_cast<std::uint64_t>(low) |
                    (static_cast<std::uint64_t>(high) << 32);
  double value = 0.0;
  static_assert(sizeof(bits) == sizeof(value));
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

bool ByteBuffer::get_bool() {
  return get_byte() != 0;
}

ByteBuffer ByteBuffer::read_length_prefixed_buffer() {
  const auto count = get_u32();
  if (count > std::numeric_limits<std::size_t>::max()) {
    throw std::runtime_error("ByteBuffer length prefix is too large");
  }
  require(position_, count);
  ByteBuffer result;
  result.set_size(count);
  if (count != 0) {
    read_bytes(result.mutable_data(), count);
  }
  return result;
}

std::size_t ByteBuffer::wide_string_length(std::size_t offset) const {
  std::size_t count = 0;
  while (offset + 1 < data_.size() && load_u16(data_, offset) != 0) {
    ++count;
    offset += 2;
  }
  return count;
}

std::size_t ByteBuffer::ansi_line_length(std::size_t offset) const {
  std::size_t count = 0;
  while (offset < data_.size()) {
    const auto byte = data_[offset];
    if (byte == 0 || byte == 13 || byte == 10) {
      break;
    }
    ++count;
    ++offset;
  }
  return count;
}

std::size_t ByteBuffer::wide_line_length(std::size_t offset) const {
  std::size_t count = 0;
  while (offset + 1 < data_.size()) {
    const auto unit = load_u16(data_, offset);
    if (unit == 0 || unit == 13 || unit == 10) {
      break;
    }
    ++count;
    offset += 2;
  }
  return count;
}

std::u16string ByteBuffer::read_wide_string() {
  const auto count = wide_string_length(position_);
  std::u16string result;
  result.reserve(count);
  for (std::size_t index = 0; index < count; ++index) {
    result.push_back(static_cast<char16_t>(load_u16(data_, position_)));
    position_ += 2;
  }
  position_ = std::min(position_ + 2, data_.size());
  return result;
}

std::string ByteBuffer::read_wide_string_utf8() {
  return detail::utf16_to_utf8(read_wide_string());
}

std::string ByteBuffer::read_ansi_text_line() {
  const auto count = ansi_line_length(position_);
  const std::string result(
      reinterpret_cast<const char*>(data_.data() + position_), count);
  position_ += count;
  for (int consumed = 0; consumed < 2 && position_ < data_.size(); ++consumed) {
    const auto byte = data_[position_];
    if (byte != 0 && byte != 13 && byte != 10) {
      break;
    }
    ++position_;
  }
  return result;
}

std::u16string ByteBuffer::read_wide_text_line() {
  const auto count = wide_line_length(position_);
  std::u16string result;
  result.reserve(count);
  for (std::size_t index = 0; index < count; ++index) {
    result.push_back(static_cast<char16_t>(load_u16(data_, position_)));
    position_ += 2;
  }
  for (int consumed = 0; consumed < 2 && position_ + 1 < data_.size();
       ++consumed) {
    const auto unit = load_u16(data_, position_);
    if (unit != 0 && unit != 13 && unit != 10) {
      break;
    }
    position_ += 2;
  }
  return result;
}

bool ByteBuffer::compress_zlib(bool fast_mode) {
  (void)fast_mode;
  if (data_.size() < 8 || data_.size() > std::numeric_limits<uLong>::max()) {
    return false;
  }
  const auto bound = compressBound(static_cast<uLong>(data_.size()));
  std::vector<std::uint8_t> output(bound);
  uLongf output_size = static_cast<uLongf>(output.size());
  const int level = fast_mode ? Z_BEST_SPEED : Z_DEFAULT_COMPRESSION;
  const int status = compress2(output.data(), &output_size, data_.data(),
                               static_cast<uLong>(data_.size()), level);
  if (status != Z_OK) {
    return false;
  }
  output.resize(output_size);
  data_ = std::move(output);
  position_ = 0;
  return true;
}

bool ByteBuffer::expand_zlib() {
  if (data_.size() < 8 || data_.size() > std::numeric_limits<uInt>::max()) {
    return false;
  }
  std::size_t input_offset = 0;
  if (data_[0] == 'Z' && data_[1] == 'L') {
    input_offset = 8;
  }
  const auto input_size = data_.size() - input_offset;
  if (input_size > std::numeric_limits<uInt>::max()) {
    return false;
  }
  z_stream stream{};
  if (inflateInit(&stream) != Z_OK) {
    return false;
  }
  std::vector<std::uint8_t> output;
  output.reserve(input_size * 4);
  std::array<std::uint8_t, 16384> scratch{};
  stream.next_in = const_cast<Bytef*>(data_.data() + input_offset);
  stream.avail_in = static_cast<uInt>(input_size);
  int status = Z_OK;
  do {
    stream.next_out = scratch.data();
    stream.avail_out = static_cast<uInt>(scratch.size());
    status = inflate(&stream, Z_NO_FLUSH);
    const auto produced = scratch.size() - stream.avail_out;
    output.insert(output.end(), scratch.data(), scratch.data() + produced);
    if (status == Z_STREAM_END) {
      break;
    }
    if (status != Z_OK &&
        !(status == Z_BUF_ERROR && stream.avail_in == 0 && produced == 0)) {
      break;
    }
    if (status == Z_BUF_ERROR && stream.avail_in == 0 && produced == 0) {
      break;
    }
  } while (output.size() < (1u << 28));
  inflateEnd(&stream);
  if (status != Z_STREAM_END) {
    return false;
  }
  data_ = std::move(output);
  position_ = 0;
  return true;
}

void ByteBuffer::apply_dat_xor_cipher(std::int32_t seed) {
  std::int64_t state = seed;
  for (auto& byte : data_) {
    byte ^= next_xor_byte(state);
  }
}

std::uint32_t ByteBuffer::crc32() const {
  return core::crc32_compute(data_.data(), data_.size());
}

std::uint32_t ByteBuffer::crc32_range(std::size_t begin,
                                      std::size_t end) const {
  if (end < begin) {
    throw std::runtime_error("ByteBuffer CRC range is inverted");
  }
  require(begin, end - begin);
  auto state = core::crc32_init();
  state = core::crc32_update(state, data_.data() + begin, end - begin);
  return core::crc32_finish(state);
}

ByteBuffer ByteBuffer::from_file(const std::string& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    throw std::runtime_error("Could not open file: " + path);
  }
  input.seekg(0, std::ios::end);
  const auto end = input.tellg();
  if (end < 0) {
    throw std::runtime_error("Could not determine file size: " + path);
  }
  input.seekg(0, std::ios::beg);
  ByteBuffer result;
  result.set_size(static_cast<std::size_t>(end));
  if (end > 0) {
    input.read(reinterpret_cast<char*>(result.mutable_data()), end);
    if (input.gcount() != end) {
      throw std::runtime_error("Could not read file: " + path);
    }
  }
  return result;
}

void ByteBuffer::save_to_file(const std::string& path) const {
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  if (!output) {
    throw std::runtime_error("Could not create file: " + path);
  }
  if (!data_.empty()) {
    output.write(reinterpret_cast<const char*>(data_.data()),
                 static_cast<std::streamsize>(data_.size()));
  }
  if (!output) {
    throw std::runtime_error("Could not write file: " + path);
  }
}

} // namespace srhd::resources
