#include "srhd/assets/gi_decoder.hpp"

#include "srhd/package_reader.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using srhd::slice::DecodeError;
using srhd::slice::Image;

constexpr std::size_t kHeaderSize = 0x40;
constexpr std::size_t kPlaneSize = 0x20;

void check(bool condition, const std::string& message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

void write_u32(std::vector<std::uint8_t>& bytes, std::size_t offset,
               std::uint32_t value) {
  for (unsigned index = 0; index < 4; ++index) {
    bytes[offset + index] = static_cast<std::uint8_t>(value >> (8 * index));
  }
}

void append_u16(std::vector<std::uint8_t>& bytes, std::uint16_t value) {
  bytes.push_back(static_cast<std::uint8_t>(value));
  bytes.push_back(static_cast<std::uint8_t>(value >> 8));
}

void append_u32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
  for (unsigned index = 0; index < 4; ++index) {
    bytes.push_back(static_cast<std::uint8_t>(value >> (8 * index)));
  }
}

std::uint16_t read_u16(const std::uint8_t* bytes) {
  return static_cast<std::uint16_t>(bytes[0]) |
         (static_cast<std::uint16_t>(bytes[1]) << 8);
}

struct PlaneSpec {
  std::int64_t offset = -1;
  std::int64_t size = -1;
  std::int32_t left = 0;
  std::int32_t top = 0;
  std::int32_t right = 0;
  std::int32_t bottom = 0;
};

std::vector<std::uint8_t>
make_gi(std::int32_t format, std::int32_t width, std::int32_t height,
        std::uint32_t alpha_mask, const std::vector<PlaneSpec>& specs,
        const std::vector<std::vector<std::uint8_t>>& payloads) {
  check(specs.size() == payloads.size(), "fixture plane count mismatch");
  std::vector<std::uint8_t> blob(
      kHeaderSize + specs.size() * kPlaneSize, 0);
  blob[0] = 'g';
  blob[1] = 'i';
  write_u32(blob, 4, 1);
  write_u32(blob, 0x08, 0);
  write_u32(blob, 0x0c, 0);
  write_u32(blob, 0x10, static_cast<std::uint32_t>(width));
  write_u32(blob, 0x14, static_cast<std::uint32_t>(height));
  write_u32(blob, 0x18, 0xf800);
  write_u32(blob, 0x1c, 0x07e0);
  write_u32(blob, 0x20, 0x001f);
  write_u32(blob, 0x24, alpha_mask);
  write_u32(blob, 0x28, static_cast<std::uint32_t>(format));
  write_u32(blob, 0x2c, static_cast<std::uint32_t>(specs.size()));

  std::size_t cursor = kHeaderSize + specs.size() * kPlaneSize;
  for (std::size_t index = 0; index < specs.size(); ++index) {
    const PlaneSpec& spec = specs[index];
    const std::size_t table = kHeaderSize + index * kPlaneSize;
    const std::uint32_t size =
        spec.size >= 0 ? static_cast<std::uint32_t>(spec.size)
                       : static_cast<std::uint32_t>(payloads[index].size());
    std::uint32_t offset = static_cast<std::uint32_t>(cursor);
    if (spec.offset == 0 || (spec.offset < 0 && payloads[index].empty())) {
      offset = 0;
    } else if (spec.offset > 0) {
      offset = static_cast<std::uint32_t>(spec.offset);
    }
    write_u32(blob, table, offset);
    write_u32(blob, table + 4, offset == 0 ? 0 : size);
    write_u32(blob, table + 8, static_cast<std::uint32_t>(spec.left));
    write_u32(blob, table + 0x0c, static_cast<std::uint32_t>(spec.top));
    write_u32(blob, table + 0x10, static_cast<std::uint32_t>(spec.right));
    write_u32(blob, table + 0x14, static_cast<std::uint32_t>(spec.bottom));
    if (offset != 0 && !payloads[index].empty()) {
      const std::size_t end = offset + payloads[index].size();
      if (blob.size() < end) {
        blob.resize(end, 0);
      }
      std::copy(payloads[index].begin(), payloads[index].end(),
                blob.begin() + offset);
      if (spec.offset < 0) {
        cursor = end;
      }
    }
  }
  return blob;
}

std::vector<PlaneSpec> full_planes(std::int32_t width, std::int32_t height,
                                   std::size_t count) {
  std::vector<PlaneSpec> planes(count);
  for (auto& plane : planes) {
    plane.right = width;
    plane.bottom = height;
  }
  return planes;
}

std::vector<std::uint8_t>
make_rle(std::int32_t width, std::int32_t height, std::uint32_t info,
         const std::vector<std::uint8_t>& palette,
         const std::vector<std::uint8_t>& commands) {
  std::vector<std::uint8_t> payload;
  append_u32(payload, static_cast<std::uint32_t>(commands.size()));
  append_u32(payload, static_cast<std::uint32_t>(width));
  append_u32(payload, static_cast<std::uint32_t>(height));
  append_u32(payload, info);
  payload.insert(payload.end(), palette.begin(), palette.end());
  payload.insert(payload.end(), commands.begin(), commands.end());
  return payload;
}

void expect_pixels(const Image& image, std::uint32_t width,
                   std::uint32_t height,
                   const std::vector<std::array<std::uint8_t, 4>>& expected) {
  check(image.width == width && image.height == height, "image size mismatch");
  check(image.stride_bytes == width * 4, "image stride mismatch");
  check(image.format == srhd::slice::PixelFormat::kBgra8888,
        "image pixel format mismatch");
  check(image.pixels.size() == static_cast<std::size_t>(width) * height * 4,
        "image pixel count mismatch");
  check(expected.size() == static_cast<std::size_t>(width) * height,
        "expected pixel count mismatch");
  for (std::size_t index = 0; index < expected.size(); ++index) {
    for (unsigned channel = 0; channel < 4; ++channel) {
      check(image.pixels[4 * index + channel] == expected[index][channel],
            "pixel " + std::to_string(index) + " channel " +
                std::to_string(channel) + " mismatch");
    }
  }
}

void expect_decode_error(const std::vector<std::uint8_t>& blob) {
  try {
    (void)srhd::assets::decode_gi(blob);
  } catch (const DecodeError&) {
    return;
  } catch (const std::exception& error) {
    throw std::runtime_error(std::string("unexpected exception: ") +
                             error.what());
  }
  throw std::runtime_error("expected DecodeError was not thrown");
}

void test_format0_rgb565() {
  std::vector<std::uint8_t> payload;
  append_u16(payload, 0xf800);
  append_u16(payload, 0x07e0);
  append_u16(payload, 0x001f);
  append_u16(payload, 0xffff);
  const auto blob = make_gi(0, 2, 2, 0, full_planes(2, 2, 1), {payload});
  const Image image = srhd::assets::decode_gi(blob);
  expect_pixels(image, 2, 2,
                {{{0, 0, 248, 255},
                  {0, 252, 0, 255},
                  {248, 0, 0, 255},
                  {248, 252, 248, 255}}});
  const Image again =
      srhd::assets::decode_gi(blob.data(), blob.size());
  check(image.pixels == again.pixels, "decoding is not deterministic");
}

void test_format0_bgra() {
  const std::vector<std::uint8_t> payload{1, 2, 3, 4, 5, 6, 7, 8,
                                          9, 10, 11, 12, 13, 14, 15, 16};
  const auto blob = make_gi(0, 2, 2, 0xff000000u, full_planes(2, 2, 1),
                            {payload});
  expect_pixels(srhd::assets::decode_gi(blob), 2, 2,
                {{{1, 2, 3, 4},
                  {5, 6, 7, 8},
                  {9, 10, 11, 12},
                  {13, 14, 15, 16}}});
}

void test_format4() {
  const std::vector<std::uint8_t> indexes{0, 1, 2, 1};
  const std::vector<std::uint8_t> palette{10, 20, 30, 40,
                                          50, 60, 70, 80,
                                          90, 100, 110, 120};
  auto planes = full_planes(2, 2, 2);
  const auto blob = make_gi(4, 2, 2, 0, planes, {indexes, palette});
  expect_pixels(srhd::assets::decode_gi(blob), 2, 2,
                {{{30, 20, 10, 40},
                  {70, 60, 50, 80},
                  {110, 100, 90, 120},
                  {70, 60, 50, 80}}});
}

void test_format1_transbuf() {
  const auto payload = make_rle(2, 1, 0, {}, {0x82, 0x00, 0xf8, 0x1f, 0x00, 0x00});
  const auto blob = make_gi(1, 2, 1, 0, full_planes(2, 1, 1), {payload});
  expect_pixels(srhd::assets::decode_gi(blob), 2, 1,
                {{{0, 0, 248, 255}, {248, 0, 0, 255}}});
}

void test_format2_composite() {
  auto planes = full_planes(2, 1, 3);
  planes[0].offset = 0;
  const auto alpha =
      make_rle(2, 1, 0, {}, {0x82, 0x00, 0x01, 0x00});
  const auto trans_alpha =
      make_rle(2, 1, 0, {}, {0x82, 0x00, 0x78, 0xc0, 0x03, 0x00});
  const auto blob = make_gi(2, 2, 1, 0, planes,
                            {{}, trans_alpha, alpha});
  expect_pixels(srhd::assets::decode_gi(blob), 2, 1,
                {{{0, 0, 121, 252}, {0, 123, 0, 248}}});
}

void test_format3_indexed() {
  const std::vector<std::uint8_t> palette{0x00, 0xf8, 0x1f, 0x00};
  const auto payload = make_rle(2, 1, 2, palette, {0x82, 0x00, 0x01, 0x00});
  const auto blob = make_gi(3, 2, 1, 0, full_planes(2, 1, 2),
                            {payload, {}});
  expect_pixels(srhd::assets::decode_gi(blob), 2, 1,
                {{{0, 0, 248, 255}, {248, 0, 0, 255}}});
}

void test_format5_delta() {
  std::vector<std::uint8_t> payload(16, 0);
  payload[12] = 7;
  const std::vector<std::uint8_t> commands{0x80, 0x01, 0x40};
  payload.insert(payload.end(), commands.begin(), commands.end());
  const auto blob = make_gi(5, 2, 1, 0, full_planes(2, 1, 1), {payload});
  expect_pixels(srhd::assets::decode_gi(blob), 2, 1,
                {{{4, 0, 0, 0}, {0, 0, 0, 0}}});
}

struct BitWriter {
  std::vector<std::uint8_t> bytes;
  unsigned bit = 0;

  void put(unsigned value, unsigned count) {
    for (unsigned index = 0; index < count; ++index) {
      if (bit % 8 == 0) {
        bytes.push_back(0);
      }
      if ((value >> index) & 1u) {
        bytes.back() = static_cast<std::uint8_t>(bytes.back() |
                                                 (1u << (bit % 8)));
      }
      ++bit;
    }
  }
};

void test_format6_delta() {
  BitWriter bits;
  bits.put(0, 10);
  bits.put(0, 10);
  bits.put(3, 3);
  bits.put(0, 2);
  bits.put(0, 1);
  bits.put(1, 1);
  bits.put(0, 3);
  bits.put(0, 1);
  bits.put(0, 3);
  bits.put(0, 3);
  bits.put(1, 2);
  std::vector<std::uint8_t> payload{0x07, 0x00, 0x01, 0x00};
  payload.insert(payload.end(), bits.bytes.begin(), bits.bytes.end());
  const auto blob = make_gi(6, 2, 1, 0, full_planes(2, 1, 1), {payload});
  expect_pixels(srhd::assets::decode_gi(blob), 2, 1,
                {{{2, 0, 0, 0}, {0, 0, 0, 0}}});
}

void test_invalid_headers() {
  expect_decode_error({});
  expect_decode_error(std::vector<std::uint8_t>(kHeaderSize - 1, 0));

  {
    auto blob = make_gi(0, 2, 2, 0, full_planes(2, 2, 1),
                        {std::vector<std::uint8_t>(8, 0)});
    write_u32(blob, 0x08, 3);
    expect_decode_error(blob);
  }
  {
    auto blob = make_gi(0, 2, 2, 0, full_planes(2, 2, 1),
                        {std::vector<std::uint8_t>(8, 0)});
    write_u32(blob, 0x14, 0);
    expect_decode_error(blob);
  }
  {
    auto blob = make_gi(0, 2, 2, 0, full_planes(2, 2, 1),
                        {std::vector<std::uint8_t>(8, 0)});
    write_u32(blob, 0x10, 0x7fffffff);
    expect_decode_error(blob);
  }
  {
    auto blob = make_gi(0, 2, 2, 0, full_planes(2, 2, 1),
                        {std::vector<std::uint8_t>(8, 0)});
    write_u32(blob, 0x2c, 0xffffffff);
    expect_decode_error(blob);
  }
  {
    auto blob = make_gi(0, 2, 2, 0, full_planes(2, 2, 1),
                        {std::vector<std::uint8_t>(8, 0)});
    write_u32(blob, 0x2c, 64);
    expect_decode_error(blob);
  }
  {
    auto blob = make_gi(0, 2, 2, 0, full_planes(2, 2, 1),
                        {std::vector<std::uint8_t>(8, 0)});
    write_u32(blob, 0x30, 1);
    write_u32(blob, 0x34, 0xfffffff0);
    expect_decode_error(blob);
  }
  {
    auto blob = make_gi(7, 2, 2, 0, full_planes(2, 2, 1),
                        {std::vector<std::uint8_t>(8, 0)});
    expect_decode_error(blob);
  }
}

void test_invalid_planes() {
  {
    auto blob = make_gi(0, 2, 2, 0, full_planes(2, 2, 1),
                        {std::vector<std::uint8_t>(8, 0)});
    write_u32(blob, kHeaderSize, 0x20);
    expect_decode_error(blob);
  }
  {
    auto blob = make_gi(0, 2, 2, 0, full_planes(2, 2, 1),
                        {std::vector<std::uint8_t>(8, 0)});
    write_u32(blob, kHeaderSize, 0x7ffffff0);
    write_u32(blob, kHeaderSize + 4, 0x7ffffff0);
    expect_decode_error(blob);
  }
  {
    auto blob = make_gi(0, 2, 2, 0, full_planes(2, 2, 1),
                        {std::vector<std::uint8_t>(8, 0)});
    write_u32(blob, kHeaderSize, 0);
    write_u32(blob, kHeaderSize + 4, 8);
    expect_decode_error(blob);
  }
  {
    auto blob = make_gi(0, 2, 2, 0, full_planes(2, 2, 1),
                        {std::vector<std::uint8_t>(7, 0)});
    expect_decode_error(blob);
  }
  {
    auto blob = make_gi(4, 2, 2, 0, full_planes(2, 2, 2),
                        {std::vector<std::uint8_t>(4, 0),
                         std::vector<std::uint8_t>(7, 0)});
    expect_decode_error(blob);
  }
  {
    auto blob = make_gi(4, 2, 2, 0, full_planes(2, 2, 2),
                        {std::vector<std::uint8_t>{0, 0, 0, 2},
                         std::vector<std::uint8_t>(8, 0)});
    expect_decode_error(blob);
  }
  {
    auto blob = make_gi(4, 2, 2, 0, full_planes(2, 2, 2),
                        {std::vector<std::uint8_t>{0, 0, 0, 1},
                         std::vector<std::uint8_t>(4, 0)});
    expect_decode_error(blob);
  }
}

void test_invalid_rle() {
  {
    auto payload =
        make_rle(2, 1, 0, {}, {0x82, 0x00, 0x01, 0x00});
    write_u32(payload, 0, 100);
    const auto blob = make_gi(1, 2, 1, 0, full_planes(2, 1, 1), {payload});
    expect_decode_error(blob);
  }
  {
    const auto payload =
        make_rle(2, 1, 0, {}, {0x8f, 0x00, 0x01, 0x00});
    const auto blob = make_gi(1, 2, 1, 0, full_planes(2, 1, 1), {payload});
    expect_decode_error(blob);
  }
  {
    const std::vector<std::uint8_t> palette{0x00, 0xf8};
    const auto payload =
        make_rle(2, 1, 2, palette, {0x82, 0x00, 0x02, 0x00});
    const auto blob = make_gi(3, 2, 1, 0, full_planes(2, 1, 2),
                              {payload, {}});
    expect_decode_error(blob);
  }
  {
    const auto payload =
        make_rle(1, 1, 0, {}, {0x8f, 0x01, 0x00});
    auto planes = full_planes(1, 1, 1);
    planes[0].right = 2;
    const auto blob = make_gi(1, 1, 1, 0, planes, {payload});
    expect_decode_error(blob);
  }
}

void test_smoke_real_entries() {
  const char* root = std::getenv("SRHD_GOG_ROOT");
  if (root == nullptr || *root == '\0') {
    std::cout << "smoke: SRHD_GOG_ROOT is not set, skipped\n";
    return;
  }
  const std::string package =
      std::string(root) + "/DATA/mainmenu.pkg";
  if (!std::filesystem::exists(package)) {
    std::cout << "smoke: package is not available, skipped\n";
    return;
  }
  const srhd::PackageReader reader(package);

  const auto micro = reader.read_file("DATA/FormMain3/MicroText.gi");
  const Image micro_image = srhd::assets::decode_gi(micro);
  check(micro_image.width == 40 && micro_image.height == 704,
        "MicroText.gi dimensions mismatch");
  check(micro_image.stride_bytes == 160, "MicroText.gi stride mismatch");
  const bool has_content =
      std::any_of(micro_image.pixels.begin(), micro_image.pixels.end(),
                  [](std::uint8_t value) { return value != 0; });
  check(has_content, "MicroText.gi decoded to an empty image");
  std::cout << "smoke: MicroText.gi " << micro.size() << " bytes -> "
            << micro_image.width << "x" << micro_image.height << "\n";

  const auto background = reader.read_file("DATA/FormMain3/2bg.gi");
  const Image background_image = srhd::assets::decode_gi(background);
  check(background_image.width == 4200 && background_image.height == 1600,
        "2bg.gi dimensions mismatch");
  check(background_image.stride_bytes == 16800, "2bg.gi stride mismatch");
  check(background_image.pixels.size() == 16800u * 1600u,
        "2bg.gi pixel count mismatch");
  const std::uint16_t first = read_u16(background.data() + 96);
  const std::array<std::uint8_t, 4> expected{
      static_cast<std::uint8_t>((first & 0x1fu) << 3),
      static_cast<std::uint8_t>((first >> 3) & 0xfcu),
      static_cast<std::uint8_t>((first >> 8) & 0xf8u), 255};
  for (unsigned channel = 0; channel < 4; ++channel) {
    check(background_image.pixels[channel] == expected[channel],
          "2bg.gi first pixel mismatch");
  }
  std::cout << "smoke: 2bg.gi " << background.size() << " bytes -> "
            << background_image.width << "x" << background_image.height
            << "\n";
}

} // namespace

int main() {
  test_format0_rgb565();
  test_format0_bgra();
  test_format4();
  test_format1_transbuf();
  test_format2_composite();
  test_format3_indexed();
  test_format5_delta();
  test_format6_delta();
  test_invalid_headers();
  test_invalid_planes();
  test_invalid_rle();
  test_smoke_real_entries();
  std::cout << "gi_decoder_tests: OK\n";
  return 0;
}
