#include "srhd/ui/text/compose.hpp"

#include <algorithm>
#include <cmath>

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

void blit_sprite(slice::Image& destination, const slice::Image& source, int x,
                 int y, double scale, double alpha) {
  if (source.width == 0 || source.height == 0 || scale <= 0.0 ||
      destination.format != slice::PixelFormat::kBgra8888 ||
      source.format != slice::PixelFormat::kBgra8888) {
    return;
  }
  const int width = static_cast<int>(std::lround(source.width * scale));
  const int height = static_cast<int>(std::lround(source.height * scale));
  for (int dy = 0; dy < height; ++dy) {
    const int py = y + dy;
    if (py < 0 || static_cast<std::uint32_t>(py) >= destination.height) {
      continue;
    }
    const std::uint32_t sy = std::min(
        source.height - 1u, static_cast<std::uint32_t>(dy / scale));
    for (int dx = 0; dx < width; ++dx) {
      const int px = x + dx;
      if (px < 0 || static_cast<std::uint32_t>(px) >= destination.width) {
        continue;
      }
      const std::uint32_t sx = std::min(
          source.width - 1u, static_cast<std::uint32_t>(dx / scale));
      const std::uint8_t* src =
          source.pixels.data() + static_cast<std::size_t>(sy) * source.stride_bytes +
          static_cast<std::size_t>(sx) * 4;
      const double sa = (src[3] / 255.0) * alpha;
      if (sa <= 0.0) {
        continue;
      }
      std::uint8_t* dst =
          destination.pixels.data() +
          static_cast<std::size_t>(py) * destination.stride_bytes +
          static_cast<std::size_t>(px) * 4;
      for (int channel = 0; channel < 3; ++channel) {
        dst[channel] = static_cast<std::uint8_t>(
            std::lround(src[channel] * sa + dst[channel] * (1.0 - sa)));
      }
      dst[3] = 255;
    }
  }
}

void blit_sprite_rotated(slice::Image& destination, const slice::Image& source,
                         int center_x, int center_y, double scale,
                         double angle_degrees, double alpha) {
  if (source.width == 0 || source.height == 0 || scale <= 0.0 ||
      destination.format != slice::PixelFormat::kBgra8888 ||
      source.format != slice::PixelFormat::kBgra8888) {
    return;
  }
  constexpr double k_pi = 3.14159265358979323846;
  const double radians = angle_degrees * k_pi / 180.0;
  const double c = std::cos(radians);
  const double s = std::sin(radians);
  const double half_w = source.width * 0.5;
  const double half_h = source.height * 0.5;
  const int reach = static_cast<int>(
      std::ceil((std::fabs(source.width * c) + std::fabs(source.height * s)) *
                scale * 0.5)) + 1;
  for (int dy = -reach; dy <= reach; ++dy) {
    const int py = center_y + dy;
    if (py < 0 || static_cast<std::uint32_t>(py) >= destination.height) {
      continue;
    }
    for (int dx = -reach; dx <= reach; ++dx) {
      const int px = center_x + dx;
      if (px < 0 || static_cast<std::uint32_t>(px) >= destination.width) {
        continue;
      }
      const double ox = dx + 0.5;
      const double oy = dy + 0.5;
      const double fx = (ox * c + oy * s) / scale + half_w;
      const double fy = (-ox * s + oy * c) / scale + half_h;
      if (fx < 0.0 || fy < 0.0 || fx >= source.width || fy >= source.height) {
        continue;
      }
      const std::uint32_t sx = static_cast<std::uint32_t>(fx);
      const std::uint32_t sy = static_cast<std::uint32_t>(fy);
      const std::uint8_t* src =
          source.pixels.data() +
          static_cast<std::size_t>(sy) * source.stride_bytes +
          static_cast<std::size_t>(sx) * 4;
      const double sa = (src[3] / 255.0) * alpha;
      if (sa <= 0.0) {
        continue;
      }
      std::uint8_t* dst =
          destination.pixels.data() +
          static_cast<std::size_t>(py) * destination.stride_bytes +
          static_cast<std::size_t>(px) * 4;
      for (int channel = 0; channel < 3; ++channel) {
        dst[channel] = static_cast<std::uint8_t>(
            std::lround(src[channel] * sa + dst[channel] * (1.0 - sa)));
      }
      dst[3] = 255;
    }
  }
}

int blit_sprite_rotated_depth(slice::Image& destination,
                              const slice::Image& source,
                              std::vector<float>& depth, int center_x,
                              int center_y, double scale, double angle_degrees,
                              double inverse_depth, double alpha,
                              int* tested) {
  if (source.width == 0 || source.height == 0 || scale <= 0.0 ||
      destination.format != slice::PixelFormat::kBgra8888 ||
      source.format != slice::PixelFormat::kBgra8888 ||
      depth.size() !=
          static_cast<std::size_t>(destination.width) * destination.height) {
    return 0;
  }
  constexpr double k_pi = 3.14159265358979323846;
  const double radians = angle_degrees * k_pi / 180.0;
  const double c = std::cos(radians);
  const double s = std::sin(radians);
  const double half_w = source.width * 0.5;
  const double half_h = source.height * 0.5;
  const int reach = static_cast<int>(
      std::ceil((std::fabs(source.width * c) + std::fabs(source.height * s)) *
                scale * 0.5)) + 1;
  int rejected = 0;
  for (int dy = -reach; dy <= reach; ++dy) {
    const int py = center_y + dy;
    if (py < 0 || static_cast<std::uint32_t>(py) >= destination.height) {
      continue;
    }
    for (int dx = -reach; dx <= reach; ++dx) {
      const int px = center_x + dx;
      if (px < 0 || static_cast<std::uint32_t>(px) >= destination.width) {
        continue;
      }
      const double ox = dx + 0.5;
      const double oy = dy + 0.5;
      const double fx = (ox * c + oy * s) / scale + half_w;
      const double fy = (-ox * s + oy * c) / scale + half_h;
      if (fx < 0.0 || fy < 0.0 || fx >= source.width || fy >= source.height) {
        continue;
      }
      const std::uint32_t sx = static_cast<std::uint32_t>(fx);
      const std::uint32_t sy = static_cast<std::uint32_t>(fy);
      const std::uint8_t* src =
          source.pixels.data() +
          static_cast<std::size_t>(sy) * source.stride_bytes +
          static_cast<std::size_t>(sx) * 4;
      const double sa = (src[3] / 255.0) * alpha;
      if (sa <= 0.0) {
        continue;
      }
      const std::size_t index =
          static_cast<std::size_t>(py) * destination.width +
          static_cast<std::size_t>(px);
      if (tested != nullptr) {
        ++*tested;
      }
      if (inverse_depth <= static_cast<double>(depth[index]) + 1e-12) {
        ++rejected;
        continue;
      }
      depth[index] = static_cast<float>(inverse_depth);
      std::uint8_t* dst =
          destination.pixels.data() +
          static_cast<std::size_t>(py) * destination.stride_bytes +
          static_cast<std::size_t>(px) * 4;
      for (int channel = 0; channel < 3; ++channel) {
        dst[channel] = static_cast<std::uint8_t>(
            std::lround(src[channel] * sa + dst[channel] * (1.0 - sa)));
      }
      dst[3] = 255;
    }
  }
  return rejected;
}

void draw_overlay(slice::Image& image, const Overlay& overlay) {
  for (const Panel& panel : overlay.panels) {
    fill_rect(image, static_cast<int>(panel.x), static_cast<int>(panel.y),
              static_cast<int>(panel.w), static_cast<int>(panel.h),
              panel.color);
  }
}

} // namespace srhd::ui
