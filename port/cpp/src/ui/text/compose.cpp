#include "srhd/ui/text/compose.hpp"

#include <algorithm>

namespace srhd::ui {

slice::Image compose_screen(const slice::Image& source, int screen_width,
                            int screen_height) {
  slice::Image out;
  out.width = static_cast<std::uint32_t>(screen_width);
  out.height = static_cast<std::uint32_t>(screen_height);
  out.stride_bytes = static_cast<std::uint32_t>(screen_width) * 4;
  out.format = slice::PixelFormat::kBgra8888;
  out.pixels.assign(static_cast<std::size_t>(screen_width) * screen_height * 4,
                    0);
  for (std::size_t i = 3; i < out.pixels.size(); i += 4) {
    out.pixels[i] = 255;  // opaque black letterbox
  }
  if (source.width == 0 || source.height == 0) {
    return out;
  }
  const double scale =
      std::min(static_cast<double>(screen_width) / source.width,
               static_cast<double>(screen_height) / source.height);
  const int draw_w = static_cast<int>(source.width * scale);
  const int draw_h = static_cast<int>(source.height * scale);
  const int offset_x = (screen_width - draw_w) / 2;
  const int offset_y = (screen_height - draw_h) / 2;
  for (int y = 0; y < draw_h; ++y) {
    const int sy = std::min(static_cast<int>(source.height) - 1,
                            static_cast<int>(y / scale));
    for (int x = 0; x < draw_w; ++x) {
      const int sx = std::min(static_cast<int>(source.width) - 1,
                              static_cast<int>(x / scale));
      const std::uint8_t* src =
          source.pixels.data() +
          static_cast<std::size_t>(sy) * source.stride_bytes +
          static_cast<std::size_t>(sx) * 4;
      std::uint8_t* dst =
          out.pixels.data() +
          static_cast<std::size_t>(offset_y + y) * out.stride_bytes +
          static_cast<std::size_t>(offset_x + x) * 4;
      dst[0] = src[0];
      dst[1] = src[1];
      dst[2] = src[2];
      dst[3] = src[3];
    }
  }
  return out;
}

void fill_rect(slice::Image& image, int x, int y, int width, int height,
               const Color& color) {
  if (width <= 0 || height <= 0 ||
      image.format != slice::PixelFormat::kBgra8888) {
    return;
  }
  const int x0 = std::max(0, x);
  const int y0 = std::max(0, y);
  const int x1 = std::min(static_cast<int>(image.width), x + width);
  const int y1 = std::min(static_cast<int>(image.height), y + height);
  for (int py = y0; py < y1; ++py) {
    std::uint8_t* row = image.pixels.data() +
                        static_cast<std::size_t>(py) * image.stride_bytes;
    for (int px = x0; px < x1; ++px) {
      std::uint8_t* pixel = row + static_cast<std::size_t>(px) * 4;
      pixel[0] = color.b;
      pixel[1] = color.g;
      pixel[2] = color.r;
      pixel[3] = color.a;
    }
  }
}

void draw_overlay(slice::Image& image, const Overlay& overlay) {
  for (const Panel& panel : overlay.panels) {
    fill_rect(image, static_cast<int>(panel.x), static_cast<int>(panel.y),
              static_cast<int>(panel.w), static_cast<int>(panel.h),
              panel.color);
  }
}

} // namespace srhd::ui
