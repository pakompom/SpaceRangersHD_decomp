#include "srhd/game/arcade/gai.hpp"

#include <cstring>

namespace srhd::game::arcade {
namespace {
struct Reader {
  const std::uint8_t* data;
  std::size_t size;
  std::size_t offset = 0;
  bool u32_at(std::size_t at, std::uint32_t& value) const {
    if (at + 4 > size) return false;
    value = static_cast<std::uint32_t>(data[at]) |
            (static_cast<std::uint32_t>(data[at + 1]) << 8) |
            (static_cast<std::uint32_t>(data[at + 2]) << 16) |
            (static_cast<std::uint32_t>(data[at + 3]) << 24);
    return true;
  }
};
} // namespace

bool parse_gai(const std::vector<std::uint8_t>& bytes, GaiFile& out) {
  out = GaiFile{};
  if (bytes.size() < 0x30) {
    return false;
  }
  Reader reader{bytes.data(), bytes.size(), 0};
  std::uint32_t magic = 0;
  if (!reader.u32_at(0x00, magic) || magic != 0x00696167u) {
    return false;
  }
  reader.u32_at(0x04, out.version);
  reader.u32_at(0x08, reinterpret_cast<std::uint32_t&>(out.left));
  reader.u32_at(0x0C, reinterpret_cast<std::uint32_t&>(out.top));
  reader.u32_at(0x10, reinterpret_cast<std::uint32_t&>(out.right));
  reader.u32_at(0x14, reinterpret_cast<std::uint32_t&>(out.bottom));
  reader.u32_at(0x18, out.frame_count);
  reader.u32_at(0x1C, out.flags);
  reader.u32_at(0x20, out.sequence_table_offset);
  reader.u32_at(0x24, out.sequence_table_size);
  if (out.frame_count > 4096) {
    return false;
  }
  const std::size_t catalog = 0x30;
  if (catalog + out.frame_count * 8u > bytes.size()) {
    return false;
  }
  out.frames.resize(out.frame_count);
  for (std::uint32_t i = 0; i < out.frame_count; ++i) {
    std::uint32_t offset = 0;
    std::uint32_t size = 0;
    reader.u32_at(catalog + i * 8u, offset);
    reader.u32_at(catalog + i * 8u + 4u, size);
    out.frames[i] = GaiFrameEntry{offset, size};
  }
  if (out.sequence_table_offset != 0) {
    const std::size_t table = out.sequence_table_offset;
    std::uint32_t sequence_count = 0;
    if (!reader.u32_at(table, sequence_count) || sequence_count > 256 ||
        table + 4u + sequence_count * 8u > bytes.size()) {
      return false;
    }
    out.sequences.resize(sequence_count);
    for (std::uint32_t i = 0; i < sequence_count; ++i) {
      std::uint32_t reserved = 0;
      std::uint32_t block_rel = 0;
      reader.u32_at(table + 4u + i * 8u, reserved);
      reader.u32_at(table + 4u + i * 8u + 4u, block_rel);
      const std::size_t block = table + block_rel;
      std::uint32_t frame_total = 0;
      if (!reader.u32_at(block, frame_total) || frame_total > 4096 ||
          block + 4u + frame_total * 8u > bytes.size()) {
        return false;
      }
      GaiSequence& sequence = out.sequences[i];
      sequence.frames.resize(frame_total);
      for (std::uint32_t f = 0; f < frame_total; ++f) {
        std::uint32_t source = 0;
        std::uint32_t delay = 0;
        reader.u32_at(block + 4u + f * 8u, source);
        reader.u32_at(block + 4u + f * 8u + 4u, delay);
        sequence.frames[f] = GaiSequenceFrame{
            static_cast<std::int32_t>(source), static_cast<std::int32_t>(delay)};
      }
    }
  }
  return true;
}

} // namespace srhd::game::arcade
