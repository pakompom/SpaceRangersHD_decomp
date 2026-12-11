#pragma once

#include "srhd/slice_contract.hpp"

#include <cstdint>
#include <vector>

namespace srhd::game::arcade {

struct GaiFrameEntry {
  std::uint32_t data_offset = 0;  // absolute from the blob, 0 = absent
  std::uint32_t data_size = 0;
};

struct GaiSequenceFrame {
  std::int32_t source_frame = 0;
  std::int32_t delay_ms = 0;
};

struct GaiSequence {
  std::vector<GaiSequenceFrame> frames;
};

struct GaiFile {
  std::uint32_t version = 0;
  std::int32_t left = 0;
  std::int32_t top = 0;
  std::int32_t right = 0;
  std::int32_t bottom = 0;
  std::uint32_t frame_count = 0;
  std::uint32_t flags = 0;
  std::uint32_t sequence_table_offset = 0;
  std::uint32_t sequence_table_size = 0;
  std::vector<GaiFrameEntry> frames;
  std::vector<GaiSequence> sequences;
};

// Parses an .gai blob's header, frame catalog and sequence table (no frame
// decoding).  Returns false on a bad magic or truncated input.
bool parse_gai(const std::vector<std::uint8_t>& bytes, GaiFile& out);

// Decodes one frame (raw or 'ZL'-zlib) through the GI decoder into `out`.
bool decode_gai_frame(const std::vector<std::uint8_t>& blob,
                      const GaiFile& file, int frame_index,
                      slice::Image& out);

} // namespace srhd::game::arcade
