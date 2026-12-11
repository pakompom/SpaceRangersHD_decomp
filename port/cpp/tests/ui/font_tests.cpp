#include "srhd/ui/text/compose.hpp"
#include "srhd/ui/text/font.hpp"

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

using srhd::slice::Image;
using srhd::slice::PixelFormat;
using srhd::ui::Color;
using srhd::ui::draw_text;
using srhd::ui::text_height;
using srhd::ui::text_width;

Image make_image(int w, int h) {
  Image image;
  image.width = static_cast<std::uint32_t>(w);
  image.height = static_cast<std::uint32_t>(h);
  image.stride_bytes = static_cast<std::uint32_t>(w) * 4;
  image.format = PixelFormat::kBgra8888;
  image.pixels.assign(static_cast<std::size_t>(w) * h * 4, 0);
  return image;
}

std::uint8_t red_at(const Image& image, int x, int y) {
  return image.pixels[static_cast<std::size_t>(y) * image.stride_bytes +
                      static_cast<std::size_t>(x) * 4 + 2];
}

void run() {
  check(text_width("AB", 1) == 11, "two glyphs advance eleven pixels");
  check(text_width("", 1) == 0, "empty text has no width");
  check(text_height(2) == 14, "scale two doubles the height");

  Image image = make_image(20, 10);
  const Color white{255, 255, 255, 255};
  draw_text(image, "A", 0, 0, 1, white);
  // 'A' row 0 is 0b01110, so column 1 at y=0 is lit.
  check(red_at(image, 1, 0) == 255, "the A top bar is drawn");
  check(red_at(image, 0, 0) == 0, "the A left margin stays clear");
  check(red_at(image, 1, 3) == 255, "the A cross bar is drawn");

  Image scaled = make_image(30, 20);
  draw_text(scaled, "1", 0, 0, 2, white);
  check(red_at(scaled, 4, 0) == 255 && red_at(scaled, 5, 0) == 255,
        "scale two draws a 2x2 pixel block");

  Image clipped = make_image(4, 4);
  draw_text(clipped, "ABCDEF", 0, 0, 1, white);
  check(true, "draw_text clips without crashing");

  Image source = make_image(4, 2);
  for (std::size_t i = 0; i < source.pixels.size(); i += 4) {
    source.pixels[i + 2] = 200;  // red source
  }
  const Image screen = srhd::ui::compose_screen(source);
  check(screen.width == 960 && screen.height == 544,
        "the composed screen is 960x544");
  check(red_at(screen, 0, 0) == 0, "the letterbox is black");
  check(red_at(screen, 480, 272) == 200, "the source fills the middle");

  Image sprite = make_image(1, 1);
  sprite.pixels[0] = 0;
  sprite.pixels[1] = 0;
  sprite.pixels[2] = 255;
  sprite.pixels[3] = 128;
  Image target = make_image(4, 4);
  srhd::ui::blit_sprite(target, sprite, 1, 1, 2.0, 1.0);
  check(red_at(target, 1, 1) > 120 && red_at(target, 1, 1) < 135,
        "blit_sprite alpha-composites the red channel");
  check(red_at(target, 0, 0) == 0, "blit_sprite clips to its rectangle");

  Image canvas = make_image(10, 10);
  srhd::ui::fill_rect(canvas, -3, -3, 6, 6, white);
  check(red_at(canvas, 0, 0) == 255, "fill_rect clips and paints");
}

} // namespace

int main() {
  run();
  if (failures == 0) {
    std::printf("font_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
