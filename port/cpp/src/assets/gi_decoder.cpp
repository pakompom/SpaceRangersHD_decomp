#include "srhd/assets/gi_decoder.hpp"

#include <okgf.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

namespace srhd::assets {
namespace {

using srhd::slice::DecodeError;
using srhd::slice::Image;

constexpr std::size_t kHeaderSize = 0x40;
constexpr std::size_t kPlaneSize = 0x20;
constexpr std::size_t kMaxPlaneCount = 32;
constexpr std::uint64_t kRleHeaderSize = 16;

[[noreturn]] void fail(const char* message) { throw DecodeError(message); }

[[noreturn]] void fail(const std::string& message) {
  throw DecodeError(message);
}

std::uint16_t read_u16(const std::uint8_t* bytes) noexcept {
  return static_cast<std::uint16_t>(bytes[0]) |
         (static_cast<std::uint16_t>(bytes[1]) << 8);
}

std::uint32_t read_u32(const std::uint8_t* bytes) noexcept {
  return static_cast<std::uint32_t>(read_u16(bytes)) |
         (static_cast<std::uint32_t>(read_u16(bytes + 2)) << 16);
}

std::int32_t read_i32(const std::uint8_t* bytes) noexcept {
  const std::uint32_t bits = read_u32(bytes);
  std::int32_t value = 0;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

struct Rect {
  std::int64_t left = 0;
  std::int64_t top = 0;
  std::int64_t right = 0;
  std::int64_t bottom = 0;
};

struct PlaneInfo {
  std::int64_t offset = 0;
  std::int64_t size = 0;
  Rect bounds;
};

struct Header {
  Rect bounds;
  std::uint32_t alpha_mask = 0;
  std::int32_t format = -1;
  std::vector<PlaneInfo> planes;
  std::uint64_t width = 0;
  std::uint64_t height = 0;
  std::uint64_t table_end = 0;
};

Header parse_header(const std::uint8_t* bytes, std::size_t size) {
  if (bytes == nullptr || size < kHeaderSize) {
    fail(".gi header is truncated");
  }

  Header header;
  header.bounds = {read_i32(bytes + 0x08), read_i32(bytes + 0x0c),
                   read_i32(bytes + 0x10), read_i32(bytes + 0x14)};
  if (header.bounds.right < header.bounds.left ||
      header.bounds.bottom < header.bounds.top) {
    fail(".gi header bounds are inverted");
  }
  const std::int64_t width = header.bounds.right - header.bounds.left;
  const std::int64_t height = header.bounds.bottom - header.bounds.top;
  if (width <= 0 || height <= 0) {
    fail(".gi header bounds are empty");
  }
  if (width > std::numeric_limits<std::int32_t>::max() ||
      height > std::numeric_limits<std::int32_t>::max() ||
      width > std::numeric_limits<std::int32_t>::max() / 4) {
    fail(".gi image dimensions are too large");
  }
  header.width = static_cast<std::uint64_t>(width);
  header.height = static_cast<std::uint64_t>(height);

  // The original reader never checks magic or version; keep accepting them.
  header.alpha_mask = read_u32(bytes + 0x24);
  header.format = read_i32(bytes + 0x28);

  const std::int32_t plane_count = read_i32(bytes + 0x2c);
  if (plane_count < 0 || plane_count > static_cast<std::int32_t>(kMaxPlaneCount)) {
    fail(".gi plane count is invalid");
  }
  header.table_end =
      kHeaderSize + static_cast<std::uint64_t>(plane_count) * kPlaneSize;
  if (header.table_end > size) {
    fail(".gi plane table is truncated");
  }

  const std::int32_t clip_count = read_i32(bytes + 0x30);
  const std::int32_t clip_offset = read_i32(bytes + 0x34);
  if (clip_count < 0) {
    fail(".gi clip rect count is negative");
  }
  if (clip_count > 0) {
    if (clip_offset < 0 ||
        static_cast<std::uint64_t>(clip_offset) + 1 +
                static_cast<std::uint64_t>(clip_count) * 8 >
            size) {
      fail(".gi clip rect table is outside the blob");
    }
  }

  header.planes.reserve(static_cast<std::size_t>(plane_count));
  for (std::int32_t index = 0; index < plane_count; ++index) {
    const std::uint8_t* plane = bytes + kHeaderSize +
                                static_cast<std::size_t>(index) * kPlaneSize;
    PlaneInfo info;
    info.offset = read_i32(plane);
    info.size = read_i32(plane + 4);
    info.bounds = {read_i32(plane + 0x08), read_i32(plane + 0x0c),
                   read_i32(plane + 0x10), read_i32(plane + 0x14)};
    if (info.bounds.right < info.bounds.left ||
        info.bounds.bottom < info.bounds.top) {
      fail(".gi plane bounds are inverted");
    }
    header.planes.push_back(info);
  }
  return header;
}

std::size_t image_byte_count(const Header& header) {
  const std::uint64_t bytes = header.width * header.height * 4;
  if (bytes > std::numeric_limits<std::size_t>::max()) {
    fail("decoded image is too large");
  }
  return static_cast<std::size_t>(bytes);
}

Image make_image(const Header& header) {
  Image image;
  image.width = static_cast<std::uint32_t>(header.width);
  image.height = static_cast<std::uint32_t>(header.height);
  image.stride_bytes = static_cast<std::uint32_t>(header.width * 4);
  image.format = srhd::slice::PixelFormat::kBgra8888;
  image.pixels.assign(image_byte_count(header), 0);
  return image;
}

const PlaneInfo* find_plane(const Header& header, std::size_t size,
                            std::size_t index, const char* label) {
  if (index >= header.planes.size()) {
    fail(std::string(label) + " plane is missing");
  }
  const PlaneInfo& plane = header.planes[index];
  if (plane.offset == 0) {
    if (plane.size != 0) {
      fail(std::string(label) + " absent plane has a nonzero size");
    }
    return nullptr;
  }
  if (plane.size <= 0) {
    fail(std::string(label) + " plane payload is empty");
  }
  const std::uint64_t offset = static_cast<std::uint64_t>(plane.offset);
  const std::uint64_t payload = static_cast<std::uint64_t>(plane.size);
  if (offset < header.table_end) {
    fail(std::string(label) + " plane overlaps the header or plane table");
  }
  if (offset > size || payload > static_cast<std::uint64_t>(size) - offset) {
    fail(std::string(label) + " plane payload is outside the blob");
  }
  return &plane;
}

const PlaneInfo& require_plane(const Header& header, std::size_t size,
                               std::size_t index, const char* label) {
  const PlaneInfo* plane = find_plane(header, size, index, label);
  if (plane == nullptr) {
    fail(std::string(label) + " plane is absent");
  }
  return *plane;
}

void decode_format0(const Header& header, const std::uint8_t* bytes,
                    std::size_t size, Image& image) {
  const PlaneInfo& plane = require_plane(header, size, 0, "format 0");
  const std::uint64_t expected = header.width * header.height *
                                 (header.alpha_mask == 0 ? 2u : 4u);
  if (static_cast<std::uint64_t>(plane.size) != expected) {
    fail("format 0 payload size does not match the image dimensions");
  }
  const std::uint8_t* source = bytes + plane.offset;
  if (header.alpha_mask != 0) {
    std::memcpy(image.pixels.data(), source, static_cast<std::size_t>(expected));
    return;
  }
  const std::size_t source_pitch = static_cast<std::size_t>(header.width * 2);
  for (std::uint64_t y = 0; y < header.height; ++y) {
    const std::uint8_t* row = source + y * source_pitch;
    std::uint8_t* output = image.pixels.data() + y * image.stride_bytes;
    for (std::uint64_t x = 0; x < header.width; ++x) {
      const std::uint16_t color = read_u16(row + 2 * x);
      output[4 * x + 0] = static_cast<std::uint8_t>((color & 0x1fu) << 3);
      output[4 * x + 1] = static_cast<std::uint8_t>((color >> 3) & 0xfcu);
      output[4 * x + 2] = static_cast<std::uint8_t>((color >> 8) & 0xf8u);
      output[4 * x + 3] = 255;
    }
  }
}

void decode_format4(const Header& header, const std::uint8_t* bytes,
                    std::size_t size, Image& image) {
  const PlaneInfo& indexes = require_plane(header, size, 0, "format 4");
  const PlaneInfo& palette = require_plane(header, size, 1, "format 4");
  if (static_cast<std::uint64_t>(palette.size) % 4 != 0) {
    fail("format 4 palette size is not a multiple of four");
  }
  const std::uint64_t count = static_cast<std::uint64_t>(palette.size) / 4;
  if (count == 0 || count > 256) {
    fail("format 4 palette count is invalid");
  }
  const std::uint64_t pixel_count = header.width * header.height;
  if (static_cast<std::uint64_t>(indexes.size) < pixel_count) {
    fail("format 4 index plane is too small");
  }
  const std::uint8_t* source = bytes + indexes.offset;
  const std::uint8_t* colors = bytes + palette.offset;
  for (std::uint64_t y = 0; y < header.height; ++y) {
    const std::uint8_t* row = source + y * header.width;
    std::uint8_t* output = image.pixels.data() + y * image.stride_bytes;
    for (std::uint64_t x = 0; x < header.width; ++x) {
      const std::uint8_t index = row[x];
      if (index >= count) {
        fail("format 4 palette index is out of range");
      }
      const std::uint8_t* entry = colors + 4 * index;
      output[4 * x + 0] = entry[2];
      output[4 * x + 1] = entry[1];
      output[4 * x + 2] = entry[0];
      output[4 * x + 3] = entry[3];
    }
  }
}

struct RlePlane {
  const std::uint8_t* bytes = nullptr;
  std::uint64_t payload_size = 0;
  std::int32_t stream_bytes = 0;
  std::int32_t width = 0;
  std::int32_t height = 0;
  std::uint32_t format_info = 0;
  std::uint64_t palette_count = 0;
  std::uint64_t palette_bytes = 0;
  const std::uint8_t* commands = nullptr;
  std::uint64_t command_bytes = 0;
  std::int64_t dest_x = 0;
  std::int64_t dest_y = 0;
};

RlePlane parse_rle(const Header& header, const std::uint8_t* bytes,
                   const PlaneInfo& plane, bool indexed, bool premultiplied,
                   const char* label) {
  if (plane.size < static_cast<std::int64_t>(kRleHeaderSize)) {
    fail(std::string(label) + " RLE header is truncated");
  }
  const std::uint8_t* payload = bytes + plane.offset;
  RlePlane rle;
  rle.bytes = payload;
  rle.payload_size = static_cast<std::uint64_t>(plane.size);
  rle.stream_bytes = read_i32(payload);
  rle.width = read_i32(payload + 4);
  rle.height = read_i32(payload + 8);
  rle.format_info = read_u32(payload + 12);
  if (rle.stream_bytes < 0) {
    fail(std::string(label) + " RLE stream size is negative");
  }
  if (rle.width <= 0 || rle.height <= 0) {
    fail(std::string(label) + " RLE dimensions are invalid");
  }

  rle.dest_x = plane.bounds.left - header.bounds.left;
  rle.dest_y = plane.bounds.top - header.bounds.top;
  if (rle.dest_x < 0 || rle.dest_y < 0 ||
      static_cast<std::uint64_t>(rle.dest_x) > header.width ||
      static_cast<std::uint64_t>(rle.dest_y) > header.height ||
      static_cast<std::uint64_t>(rle.width) >
          header.width - static_cast<std::uint64_t>(rle.dest_x) ||
      static_cast<std::uint64_t>(rle.height) >
          header.height - static_cast<std::uint64_t>(rle.dest_y)) {
    fail(std::string(label) + " RLE rectangle is outside the image");
  }

  if (indexed) {
    const std::uint64_t count = payload[12] != 0 ? payload[12] : 256;
    rle.palette_count = count;
    rle.palette_bytes = count * (premultiplied ? 4u : 2u);
  }
  const std::uint64_t used =
      kRleHeaderSize + rle.palette_bytes +
      static_cast<std::uint64_t>(rle.stream_bytes);
  if (used > rle.payload_size) {
    fail(std::string(label) + " RLE payload is truncated");
  }
  rle.commands = payload + kRleHeaderSize + rle.palette_bytes;
  rle.command_bytes = static_cast<std::uint64_t>(rle.stream_bytes);
  return rle;
}

void validate_rle(const RlePlane& rle, std::size_t image_size,
                  std::int64_t pitch, int input_bpp, int output_bpp,
                  bool indexed, const char* label) {
  std::int64_t remaining = rle.stream_bytes;
  std::uint64_t cursor = 0;
  const std::int64_t limit = static_cast<std::int64_t>(image_size);
  std::int64_t offset =
      rle.dest_y * pitch + rle.dest_x * static_cast<std::int64_t>(output_bpp);

  while (remaining > 0) {
    if (cursor >= rle.command_bytes) {
      fail(std::string(label) + " RLE stream is truncated");
    }
    const std::uint8_t command = rle.commands[cursor++];
    --remaining;
    std::int64_t advance = 0;
    if (command == 0) {
      advance = pitch - static_cast<std::int64_t>(rle.width) * output_bpp;
    } else if (command == 128) {
      advance = pitch;
    } else if (command < 128) {
      advance = static_cast<std::int64_t>(command) * output_bpp;
    } else {
      const std::uint64_t count = command & 127u;
      if (count > (rle.command_bytes - cursor) /
                      static_cast<std::uint64_t>(input_bpp)) {
        fail(std::string(label) + " RLE literal run exceeds the stream");
      }
      if (indexed) {
        for (std::uint64_t index = 0; index < count; ++index) {
          if (rle.commands[cursor + index] >= rle.palette_count) {
            fail(std::string(label) + " RLE palette index is out of range");
          }
        }
      }
      const std::int64_t written =
          static_cast<std::int64_t>(count) * output_bpp;
      if (offset < 0 || offset > limit || written > limit - offset) {
        fail(std::string(label) + " RLE literal run is outside the image");
      }
      cursor += count * static_cast<std::uint64_t>(input_bpp);
      remaining -= static_cast<std::int64_t>(count) * input_bpp;
      advance = written;
    }
    offset += advance;
    if (offset < -pitch || offset > limit + pitch) {
      fail(std::string(label) + " RLE offset is outside the image");
    }
  }
}

void draw_rle(Image& image, const RlePlane& rle,
              void(OKGF_CALL* draw)(void*, std::int32_t,
                                    const OkgfRleHeader*)) {
  const std::int64_t pitch = static_cast<std::int64_t>(image.stride_bytes);
  std::uint8_t* destination =
      image.pixels.data() + rle.dest_y * pitch + rle.dest_x * 4;
  draw(destination, static_cast<std::int32_t>(pitch),
       reinterpret_cast<const OkgfRleHeader*>(rle.bytes));
}

void decode_format1(const Header& header, const std::uint8_t* bytes,
                    std::size_t size, Image& image) {
  const PlaneInfo* info = find_plane(header, size, 0, "format 1");
  if (info == nullptr) {
    return;
  }
  const RlePlane rle = parse_rle(header, bytes, *info, false, false, "format 1");
  validate_rle(rle, image.pixels.size(), image.stride_bytes, 2, 4, false,
               "format 1");
  draw_rle(image, rle, OKGR_TransBuf_Draw_RGBA);
}

void decode_format2(const Header& header, const std::uint8_t* bytes,
                    std::size_t size, Image& image) {
  struct Layer {
    std::size_t index;
    const char* label;
    int input_bpp;
    void(OKGF_CALL* draw)(void*, std::int32_t, const OkgfRleHeader*);
  };
  static const Layer kLayers[] = {
      {2, "format 2 alpha", 1, OKGR_AlphaBuf_Draw_RGBA},
      {1, "format 2 trans alpha", 2, OKGR_TransAlphaBuf_Draw_RGBA},
      {0, "format 2 trans", 2, OKGR_TransBuf_Draw_RGBA},
  };
  for (const Layer& layer : kLayers) {
    const PlaneInfo* info =
        find_plane(header, size, layer.index, layer.label);
    if (info == nullptr) {
      continue;
    }
    const RlePlane rle =
        parse_rle(header, bytes, *info, false, false, layer.label);
    validate_rle(rle, image.pixels.size(), image.stride_bytes, layer.input_bpp,
                 4, false, layer.label);
    draw_rle(image, rle, layer.draw);
  }
}

void decode_format3(const Header& header, const std::uint8_t* bytes,
                    std::size_t size, Image& image) {
  struct Layer {
    std::size_t index;
    const char* label;
    bool premultiplied;
    void(OKGF_CALL* draw)(void*, std::int32_t, const OkgfRleHeader*);
  };
  static const Layer kLayers[] = {
      {0, "format 3 indexed", false, OKGR_AlphaIndexed_Draw_RGBA},
      {1, "format 3 indexed alpha", true,
       OKGR_AlphaIndexed_AlphaDraw_RGBA},
  };
  for (const Layer& layer : kLayers) {
    const PlaneInfo* info =
        find_plane(header, size, layer.index, layer.label);
    if (info == nullptr) {
      continue;
    }
    const RlePlane rle =
        parse_rle(header, bytes, *info, true, layer.premultiplied, layer.label);
    validate_rle(rle, image.pixels.size(), image.stride_bytes, 1, 4, true,
                 layer.label);
    draw_rle(image, rle, layer.draw);
  }
}

void validate_f5(const std::uint8_t* payload, std::uint64_t size,
                 std::uint64_t cursor, const Image& image) {
  const std::int64_t pitch = static_cast<std::int64_t>(image.stride_bytes);
  const std::int64_t limit = static_cast<std::int64_t>(image.pixels.size());
  std::int64_t row = 0;
  std::int64_t offset = 0;
  unsigned channel = 0;
  for (;;) {
    if (cursor >= size) {
      fail("F5 stream has no terminator");
    }
    const std::uint8_t command = payload[cursor++];
    if ((command & 128u) != 0) {
      const std::uint64_t count = (command & 15u) + 1u;
      const unsigned bits = 1u << ((command >> 4) & 3u);
      const std::uint64_t needed = (count * bits + 7) / 8;
      if (needed > size - cursor) {
        fail("F5 delta payload is truncated");
      }
      if (row < 0 || row > limit || offset < 0 || offset > limit - row ||
          count * 4 > static_cast<std::uint64_t>(limit - row - offset)) {
        fail("F5 delta run is outside the image");
      }
      cursor += needed;
      offset += 4 * static_cast<std::int64_t>(count);
    } else if (command == 0) {
      if (++channel == 4) {
        channel = 0;
        row += pitch;
      }
      offset = channel;
      if (row > limit) {
        fail("F5 row is outside the image");
      }
    } else if (command == 63) {
      if (size - cursor < 2) {
        fail("F5 skip command is truncated");
      }
      offset += 4 * static_cast<std::int64_t>(read_u16(payload + cursor));
      cursor += 2;
    } else if (command < 64) {
      offset += 4 * static_cast<std::int64_t>(command);
    } else if (command == 64) {
      return;
    }
    if (offset < 0 || offset > limit) {
      fail("F5 offset is outside the image");
    }
  }
}

void decode_format5(const Header& header, const std::uint8_t* bytes,
                    std::size_t size, Image& image) {
  const PlaneInfo& plane = require_plane(header, size, 0, "format 5");
  if (plane.size < static_cast<std::int64_t>(kRleHeaderSize)) {
    fail("F5 header is truncated");
  }
  const std::uint8_t* payload = bytes + plane.offset;
  const std::uint64_t stream_start =
      kRleHeaderSize + 4ull * read_u32(payload + 8);
  if (stream_start > static_cast<std::uint64_t>(plane.size)) {
    fail("F5 row index table is outside the plane");
  }
  validate_f5(payload, static_cast<std::uint64_t>(plane.size), stream_start,
              image);
  OKGR_F5_DrawRGBA(image.pixels.data(),
                   static_cast<std::int32_t>(image.stride_bytes),
                   reinterpret_cast<const OkgfF5Header*>(payload));
}

struct BitCursor {
  const std::uint8_t* bytes;
  std::uint64_t size;
  std::uint64_t byte = 0;
  unsigned bit = 0;

  unsigned read(unsigned count) {
    unsigned result = 0;
    while (count != 0) {
      if (byte >= size) {
        fail("F6 bit stream is truncated");
      }
      unsigned take = 8 - bit;
      if (take > count) {
        take = count;
      }
      result = (result << take) |
               ((bytes[byte] >> bit) & ((1u << take) - 1u));
      bit += take;
      if (bit == 8) {
        bit = 0;
        ++byte;
      }
      count -= take;
    }
    return result;
  }
};

void validate_f6(const std::uint8_t* payload, std::uint64_t size,
                 const Image& image) {
  if (size < 4) {
    fail("F6 header is truncated");
  }
  BitCursor stream{payload + 4, size - 4, 0, 0};
  const std::int64_t pitch = static_cast<std::int64_t>(image.stride_bytes);
  const std::int64_t limit = static_cast<std::int64_t>(image.pixels.size());
  const unsigned segments = read_u16(payload + 2);
  for (unsigned segment = 0; segment < segments; ++segment) {
    const unsigned x = stream.read(10);
    const unsigned y = stream.read(10);
    std::int64_t row = static_cast<std::int64_t>(y) * pitch + 4 * static_cast<std::int64_t>(x);
    for (;;) {
      const unsigned bits = stream.read(3);
      const unsigned channel = stream.read(2);
      if (bits == 0 && channel == 0) {
        row += pitch;
        if (row > limit) {
          fail("F6 row is outside the image");
        }
        continue;
      }
      if (bits == 0 && channel == 1) {
        break;
      }
      if (bits != 0) {
        stream.read(1);
      }
      std::int64_t offset = row + (bits != 0 ? static_cast<std::int64_t>(channel) : 0);
      for (;;) {
        if (stream.read(1) != 0) {
          const std::uint64_t written = bits != 0 ? 1u : 4u;
          if (offset < 0 || offset > limit ||
              written > static_cast<std::uint64_t>(limit - offset)) {
            fail("F6 write is outside the image");
          }
          if (bits != 0) {
            stream.read(bits);
          }
          offset += 4;
        } else {
          const unsigned skip = stream.read(3);
          if (skip == 0) {
            break;
          }
          offset += 4 * static_cast<std::int64_t>(skip);
        }
      }
    }
  }
}

void decode_format6(const Header& header, const std::uint8_t* bytes,
                    std::size_t size, Image& image) {
  const PlaneInfo& plane = require_plane(header, size, 0, "format 6");
  if (plane.size < 4) {
    fail("F6 header is truncated");
  }
  const std::uint8_t* payload = bytes + plane.offset;
  validate_f6(payload, static_cast<std::uint64_t>(plane.size), image);
  OKGR_F6_DrawRGBA(image.pixels.data(),
                   static_cast<std::int32_t>(image.stride_bytes),
                   reinterpret_cast<const OkgfF6Header*>(payload));
}

Image decode(const std::uint8_t* bytes, std::size_t size) {
  const Header header = parse_header(bytes, size);
  if (header.format < 0 || header.format > 6) {
    fail("unsupported .gi format");
  }
  Image image = make_image(header);
  switch (header.format) {
  case 0:
    decode_format0(header, bytes, size, image);
    break;
  case 1:
    decode_format1(header, bytes, size, image);
    break;
  case 2:
    decode_format2(header, bytes, size, image);
    break;
  case 3:
    decode_format3(header, bytes, size, image);
    break;
  case 4:
    decode_format4(header, bytes, size, image);
    break;
  case 5:
    decode_format5(header, bytes, size, image);
    break;
  case 6:
    decode_format6(header, bytes, size, image);
    break;
  default:
    fail("unsupported .gi format");
  }
  return image;
}

} // namespace

Image decode_gi(const std::uint8_t* bytes, std::size_t size) {
  try {
    return decode(bytes, size);
  } catch (const std::bad_alloc&) {
    fail("decoded image could not be allocated");
  } catch (const std::length_error&) {
    fail("decoded image is too large");
  }
}

Image decode_gi(const std::vector<std::uint8_t>& bytes) {
  return decode_gi(bytes.data(), bytes.size());
}

} // namespace srhd::assets
