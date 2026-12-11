#pragma once

#include "srhd/slice_contract.hpp"

#include <cstdint>
#include <vector>

namespace srhd::game::arcade {

struct HsaiFile {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::uint32_t frame_count = 0;
  std::uint32_t frame_size = 0;  // palette + indexed pixels per frame
  std::uint32_t header_size = 0x34;
};

// Parses a .hai header ("HSAI" magic 0x04210420).  Each frame is a 1024-byte
// BGRA palette followed by width*height 8-bit palette indices.
bool parse_hsai(const std::vector<std::uint8_t>& bytes, HsaiFile& out);

// Decodes one 8bpp frame into a BGRA image.  Returns false on bad input.
bool decode_hsai_frame(const std::vector<std::uint8_t>& bytes,
                       const HsaiFile& file, int frame_index,
                       slice::Image& out);

} // namespace srhd::game::arcade
