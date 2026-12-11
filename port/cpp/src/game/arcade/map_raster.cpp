#include "srhd/game/arcade/map_raster.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace srhd::game::arcade {

namespace {
struct Color {
  std::uint8_t b = 255;
  std::uint8_t g = 255;
  std::uint8_t r = 255;
};

Color color_at(const ArcadeMap& map, int offset) {
  Color color;
  if (offset < 0 ||
      static_cast<std::size_t>(offset) + 3 >= map.color_buffer.size()) {
    return color;
  }
  const std::uint8_t* rgba = map.color_buffer.data() + offset;
  color.r = rgba[0];
  color.g = rgba[1];
  color.b = rgba[2];
  return color;
}

void put(slice::Image& target, int x, int y, const Color& color,
         MapRasterStats& stats) {
  if (x < 0 || y < 0 || static_cast<std::uint32_t>(x) >= target.width ||
      static_cast<std::uint32_t>(y) >= target.height) {
    return;
  }
  std::uint8_t* pixel = target.pixels.data() +
                        static_cast<std::size_t>(y) * target.stride_bytes +
                        static_cast<std::size_t>(x) * 4;
  pixel[0] = color.b;
  pixel[1] = color.g;
  pixel[2] = color.r;
  pixel[3] = 255;
  ++stats.pixels;
}

void line(slice::Image& target, int x0, int y0, int x1, int y1,
          const Color& color, MapRasterStats& stats) {
  int dx = std::abs(x1 - x0);
  int dy = -std::abs(y1 - y0);
  const int sx = x0 < x1 ? 1 : -1;
  const int sy = y0 < y1 ? 1 : -1;
  int error = dx + dy;
  while (true) {
    put(target, x0, y0, color, stats);
    if (x0 == x1 && y0 == y1) {
      break;
    }
    const int twice = 2 * error;
    if (twice >= dy) {
      error += dy;
      x0 += sx;
    }
    if (twice <= dx) {
      error += dx;
      y0 += sy;
    }
  }
}
} // namespace

void rasterize_map(slice::Image& target, const ArcadeMap& map,
                   const ArcadeCamera& camera, const MapRasterOptions& options,
                   MapRasterStats& stats) {
  stats = MapRasterStats{};
  if (target.width == 0 || target.height == 0 || map.points.empty()) {
    return;
  }
  for (const ArcadeLine& link : map.lines) {
    if (!link.visible || link.first < 0 || link.last < 0 ||
        static_cast<std::size_t>(link.first) >= map.points.size() ||
        static_cast<std::size_t>(link.last) >= map.points.size()) {
      continue;
    }
    const ArcadePoint& a = map.points[static_cast<std::size_t>(link.first)];
    const ArcadePoint& b = map.points[static_cast<std::size_t>(link.last)];
    const double radius_a = a.radius > 0.0f ? a.radius : options.radius;
    const double radius_b = b.radius > 0.0f ? b.radius : options.radius;
    double ax = 0.0;
    double ay = 0.0;
    double bx = 0.0;
    double by = 0.0;
    if (!project_point(camera, a.longitude, a.polar_angle, radius_a, ax, ay) ||
        !project_point(camera, b.longitude, b.polar_angle, radius_b, bx, by)) {
      ++stats.culled;
      continue;
    }
    const Color color = color_at(map, link.first_color);
    line(target, static_cast<int>(std::lround(ax)),
         static_cast<int>(std::lround(ay)), static_cast<int>(std::lround(bx)),
         static_cast<int>(std::lround(by)), color, stats);
    ++stats.segments;
  }
}

} // namespace srhd::game::arcade
