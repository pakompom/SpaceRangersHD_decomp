#include "srhd/game/arcade/hsai.hpp"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}
using namespace srhd::game::arcade;

void put_u32(std::vector<std::uint8_t>& bytes, std::size_t at,
             std::uint32_t value) {
  bytes[at] = static_cast<std::uint8_t>(value);
  bytes[at + 1] = static_cast<std::uint8_t>(value >> 8);
  bytes[at + 2] = static_cast<std::uint8_t>(value >> 16);
  bytes[at + 3] = static_cast<std::uint8_t>(value >> 24);
}

std::vector<std::uint8_t> make_hsai() {
  const std::uint32_t width = 2;
  const std::uint32_t height = 2;
  const std::uint32_t frame_size = 1024 + width * height;
  std::vector<std::uint8_t> bytes(0x34 + 2 * frame_size, 0);
  put_u32(bytes, 0, 0x04210420);
  put_u32(bytes, 0x04, width);
  put_u32(bytes, 0x08, height);
  put_u32(bytes, 0x10, 2);
  put_u32(bytes, 0x14, frame_size);
  const std::uint8_t colors[3][4] = {{0, 0, 255, 255},
                                     {0, 255, 0, 128},
                                     {255, 0, 0, 0}};
  for (int frame = 0; frame < 2; ++frame) {
    const std::size_t base = 0x34 + static_cast<std::size_t>(frame) * frame_size;
    for (int i = 0; i < 3; ++i) {
      for (int c = 0; c < 4; ++c) {
        bytes[base + static_cast<std::size_t>(i) * 4 + c] = colors[i][c];
      }
    }
    const std::size_t data = base + 1024;
    bytes[data] = static_cast<std::uint8_t>(0 + frame);
    bytes[data + 1] = static_cast<std::uint8_t>(1 + frame);
    bytes[data + 2] = 2;
    bytes[data + 3] = 0;
  }
  return bytes;
}

void parses_and_decodes() {
  const std::vector<std::uint8_t> bytes = make_hsai();
  HsaiFile file;
  check(parse_hsai(bytes, file), "the header parses");
  check(file.width == 2 && file.height == 2, "the size is read");
  check(file.frame_count == 2, "the frame count is read");

  srhd::slice::Image image;
  check(decode_hsai_frame(bytes, file, 1, image), "frame one decodes");
  check(image.width == 2 && image.height == 2, "the image size matches");
  check(image.stride_bytes == 8, "the stride is width times four");
  check(image.pixels[0] == 0 && image.pixels[1] == 255 && image.pixels[2] == 0,
        "palette entry one maps to BGRA");
  check(image.pixels[3] == 128, "the palette alpha is kept");
  check(image.pixels[8] == 255 && image.pixels[10] == 0 && image.pixels[11] == 0,
        "a transparent palette entry keeps its channels");
}

void rejects_bad_input() {
  std::vector<std::uint8_t> bytes = make_hsai();
  HsaiFile file;
  bytes[0] = 0;
  check(!parse_hsai(bytes, file), "a bad magic is rejected");
  bytes = make_hsai();
  bytes[0x14] = 0x10;
  check(!parse_hsai(bytes, file), "a small frame size is rejected");
  bytes = make_hsai();
  bytes.resize(0x34 + 1024 + 4);
  check(!parse_hsai(bytes, file), "truncated data is rejected");
  bytes = make_hsai();
  check(parse_hsai(bytes, file), "the rebuilt file still parses");
  srhd::slice::Image image;
  check(!decode_hsai_frame(bytes, file, 2, image), "a bad index is rejected");
}
} // namespace

int main() {
  parses_and_decodes();
  rejects_bad_input();
  if (failures == 0) {
    std::puts("hsai_tests: all checks passed");
    return 0;
  }
  return 1;
}
