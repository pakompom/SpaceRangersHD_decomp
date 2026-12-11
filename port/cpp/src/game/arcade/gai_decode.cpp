#include "srhd/game/arcade/gai.hpp"

#include "srhd/assets/gi_decoder.hpp"

#include <cstddef>
#include <vector>

#include <zlib.h>

namespace srhd::game::arcade {

namespace {
std::int32_t read_i32(const std::vector<std::uint8_t>& bytes, std::size_t at) {
  if (at + 4 > bytes.size()) {
    return 0;
  }
  return static_cast<std::int32_t>(
      static_cast<std::uint32_t>(bytes[at]) |
      (static_cast<std::uint32_t>(bytes[at + 1]) << 8) |
      (static_cast<std::uint32_t>(bytes[at + 2]) << 16) |
      (static_cast<std::uint32_t>(bytes[at + 3]) << 24));
}
} // namespace

bool decode_gai_frame(const std::vector<std::uint8_t>& blob,
                      const GaiFile& file, int frame_index,
                      GaiFrameImage& out) {
  out = GaiFrameImage{};
  if (frame_index < 0 ||
      static_cast<std::size_t>(frame_index) >= file.frames.size()) {
    return false;
  }
  const GaiFrameEntry& entry = file.frames[static_cast<std::size_t>(frame_index)];
  if (entry.data_offset == 0 || entry.data_size == 0) {
    return false;
  }
  if (static_cast<std::size_t>(entry.data_offset) + entry.data_size >
      blob.size()) {
    return false;
  }
  const std::uint8_t* data = blob.data() + entry.data_offset;
  std::size_t size = entry.data_size;
  std::vector<std::uint8_t> raw;
  if (size >= 2 && data[0] == 'Z' && data[1] == 'L') {
    z_stream stream{};
    if (inflateInit(&stream) != Z_OK) {
      return false;
    }
    stream.next_in = const_cast<Bytef*>(data + 2);
    stream.avail_in = static_cast<uInt>(size - 2);
    std::uint8_t chunk[4096];
    int result = Z_OK;
    while (result == Z_OK) {
      stream.next_out = chunk;
      stream.avail_out = sizeof(chunk);
      result = inflate(&stream, Z_NO_FLUSH);
      const std::size_t produced = sizeof(chunk) - stream.avail_out;
      raw.insert(raw.end(), chunk, chunk + produced);
    }
    inflateEnd(&stream);
    if (result != Z_STREAM_END) {
      return false;
    }
  } else {
    raw.assign(data, data + size);
  }
  if (raw.size() < 0x18) {
    return false;
  }
  const std::int32_t left = read_i32(raw, 0x08);
  const std::int32_t top = read_i32(raw, 0x0C);
  const std::int32_t right = read_i32(raw, 0x10);
  const std::int32_t bottom = read_i32(raw, 0x14);
  if (right <= left || bottom <= top) {
    out.present = false;  // empty frame
    return true;
  }
  try {
    out.image = srhd::assets::decode_gi(raw);
  } catch (const std::exception&) {
    return false;
  }
  out.origin_x = left - file.left;
  out.origin_y = top - file.top;
  out.present = true;
  return true;
}

bool decode_gai_frame(const std::vector<std::uint8_t>& blob,
                      const GaiFile& file, int frame_index,
                      slice::Image& out) {
  GaiFrameImage frame;
  if (!decode_gai_frame(blob, file, frame_index, frame) || !frame.present) {
    return false;
  }
  out = std::move(frame.image);
  return true;
}

} // namespace srhd::game::arcade
