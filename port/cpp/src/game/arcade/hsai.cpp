#include "srhd/game/arcade/hsai.hpp"

#include <cstddef>

namespace srhd::game::arcade {

namespace {
constexpr std::uint32_t kMagic = 0x04210420;
constexpr std::uint32_t kPaletteBytes = 1024;

std::uint32_t read_u32(const std::vector<std::uint8_t>& bytes, std::size_t at) {
  if (at + 4 > bytes.size()) {
    return 0;
  }
  return static_cast<std::uint32_t>(bytes[at]) |
         (static_cast<std::uint32_t>(bytes[at + 1]) << 8) |
         (static_cast<std::uint32_t>(bytes[at + 2]) << 16) |
         (static_cast<std::uint32_t>(bytes[at + 3]) << 24);
}
} // namespace

bool parse_hsai(const std::vector<std::uint8_t>& bytes, HsaiFile& out) {
  out = HsaiFile{};
  if (bytes.size() < 0x34 || read_u32(bytes, 0) != kMagic) {
    return false;
  }
  out.width = read_u32(bytes, 0x04);
  out.height = read_u32(bytes, 0x08);
  out.frame_count = read_u32(bytes, 0x10);
  out.frame_size = read_u32(bytes, 0x14);
  if (out.width == 0 || out.height == 0 || out.frame_count == 0) {
    return false;
  }
  const std::uint64_t pixels =
      static_cast<std::uint64_t>(out.width) * out.height;
  if (out.frame_size < kPaletteBytes + pixels ||
      pixels > static_cast<std::uint64_t>(0x7fffffff)) {
    return false;
  }
  const std::uint64_t needed = static_cast<std::uint64_t>(out.header_size) +
                               static_cast<std::uint64_t>(out.frame_count) *
                                   out.frame_size;
  return needed <= bytes.size();
}

bool decode_hsai_frame(const std::vector<std::uint8_t>& bytes,
                       const HsaiFile& file, int frame_index,
                       slice::Image& out) {
  out = slice::Image{};
  if (frame_index < 0 ||
      static_cast<std::uint32_t>(frame_index) >= file.frame_count) {
    return false;
  }
  const std::uint64_t offset =
      static_cast<std::uint64_t>(file.header_size) +
      static_cast<std::uint64_t>(frame_index) * file.frame_size;
  const std::uint64_t pixels =
      static_cast<std::uint64_t>(file.width) * file.height;
  if (offset + file.frame_size > bytes.size() ||
      offset + kPaletteBytes + pixels > bytes.size()) {
    return false;
  }
  const std::uint8_t* palette =
      bytes.data() + static_cast<std::size_t>(offset);
  const std::uint8_t* indices =
      palette + kPaletteBytes;

  out.width = file.width;
  out.height = file.height;
  out.stride_bytes = file.width * 4;
  out.pixels.assign(static_cast<std::size_t>(pixels) * 4, 0);
  for (std::uint64_t i = 0; i < pixels; ++i) {
    const std::uint8_t* color =
        palette + static_cast<std::size_t>(indices[i]) * 4;
    std::uint8_t* pixel = out.pixels.data() + static_cast<std::size_t>(i) * 4;
    pixel[0] = color[0];
    pixel[1] = color[1];
    pixel[2] = color[2];
    pixel[3] = color[3];
  }
  return true;
}

} // namespace srhd::game::arcade
