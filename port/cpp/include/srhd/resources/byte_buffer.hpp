#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace srhd::resources {

class ByteBuffer {
public:
  ByteBuffer() = default;
  explicit ByteBuffer(std::vector<std::uint8_t> bytes);
  ByteBuffer(const std::uint8_t* data, std::size_t size);

  std::size_t size() const noexcept { return data_.size(); }
  std::size_t position() const noexcept { return position_; }
  bool empty() const noexcept { return data_.empty(); }
  bool is_at_end() const noexcept { return position_ >= data_.size(); }
  const std::uint8_t* data() const noexcept { return data_.data(); }
  std::uint8_t* mutable_data() noexcept { return data_.data(); }
  const std::vector<std::uint8_t>& bytes() const noexcept { return data_; }

  void clear() noexcept;
  void set_size(std::size_t size);
  void set_position(std::size_t position);
  void ensure_write_capacity(std::size_t added);

  void add_bytes(const void* source, std::size_t count);
  void add_byte(std::uint8_t value);
  void add_u16(std::uint16_t value);
  void add_i32(std::int32_t value);
  void add_u32(std::uint32_t value);
  void add_i64(std::int64_t value);
  void add_f32(float value);
  void add_f64(double value);
  void add_bool(bool value);
  void add_cstring(std::string_view value);
  void add_wide_string_z(std::u16string_view value);
  void add_wide_string_utf8(std::string_view value);
  void add_raw(std::string_view value);
  void add_wide_raw(std::u16string_view value);
  void add_wide_raw_utf8(std::string_view value);
  void add_buffer(const ByteBuffer& source);

  void set_byte_at(std::size_t offset, std::uint8_t value);
  void set_u32_at(std::size_t offset, std::uint32_t value);
  std::uint8_t get_byte_at(std::size_t offset) const;
  std::uint32_t get_u32_at(std::size_t offset) const;
  std::int32_t get_i32_at(std::size_t offset) const;

  void read_bytes(void* destination, std::size_t count);
  std::uint8_t get_byte();
  std::uint16_t get_u16();
  std::int32_t get_i32();
  std::uint32_t get_u32();
  std::int64_t get_i64();
  float get_f32();
  double get_f64();
  bool get_bool();
  ByteBuffer read_length_prefixed_buffer();

  std::size_t wide_string_length(std::size_t offset) const;
  std::size_t ansi_line_length(std::size_t offset) const;
  std::size_t wide_line_length(std::size_t offset) const;
  std::u16string read_wide_string();
  std::string read_wide_string_utf8();
  std::string read_ansi_text_line();
  std::u16string read_wide_text_line();

  bool compress_zlib(bool fast_mode = false);
  bool expand_zlib();
  void apply_dat_xor_cipher(std::int32_t seed);
  std::uint32_t crc32() const;
  std::uint32_t crc32_range(std::size_t begin, std::size_t end) const;

  static ByteBuffer from_file(const std::string& path);
  void save_to_file(const std::string& path) const;

private:
  void require(std::size_t offset, std::size_t count) const;
  void ensure_writable(std::size_t offset, std::size_t count);

  std::vector<std::uint8_t> data_;
  std::size_t position_ = 0;
};

} // namespace srhd::resources
