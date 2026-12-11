#include "srhd/game/arcade/map_raster.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include <vector>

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

long long edge(int ax, int ay, int bx, int by, int cx, int cy) {
  return static_cast<long long>(cx - ax) * (by - ay) -
         static_cast<long long>(cy - ay) * (bx - ax);
}

void fill_triangle(slice::Image& target, int ax, int ay, int bx, int by,
                   int cx, int cy, const Color& color, MapRasterStats& stats) {
  const long long area = edge(ax, ay, bx, by, cx, cy);
  if (area == 0) {
    return;
  }
  const int min_x = std::max(0, std::min({ax, bx, cx}));
  const int max_x = std::min(static_cast<int>(target.width) - 1,
                             std::max({ax, bx, cx}));
  const int min_y = std::max(0, std::min({ay, by, cy}));
  const int max_y = std::min(static_cast<int>(target.height) - 1,
                             std::max({ay, by, cy}));
  for (int y = min_y; y <= max_y; ++y) {
    for (int x = min_x; x <= max_x; ++x) {
      const long long w0 = edge(bx, by, cx, cy, x, y);
      const long long w1 = edge(cx, cy, ax, ay, x, y);
      const long long w2 = edge(ax, ay, bx, by, x, y);
      const bool inside = (w0 >= 0 && w1 >= 0 && w2 >= 0) ||
                          (w0 <= 0 && w1 <= 0 && w2 <= 0);
      if (inside) {
        put(target, x, y, color, stats);
        ++stats.polygon_pixels;
        --stats.pixels;  // keep line and polygon pixel counts separate
      }
    }
  }
}

void line(slice::Image& target, int x0, int y0, int x1, int y1,
          const Color& color, MapRasterStats& stats);

Color darken(const Color& color, int numerator, int denominator) {
  Color out;
  out.b = static_cast<std::uint8_t>(color.b * numerator / denominator);
  out.g = static_cast<std::uint8_t>(color.g * numerator / denominator);
  out.r = static_cast<std::uint8_t>(color.r * numerator / denominator);
  return out;
}

void outline_triangle(slice::Image& target, int ax, int ay, int bx, int by,
                      int cx, int cy, const Color& color,
                      MapRasterStats& stats) {
  if (edge(ax, ay, bx, by, cx, cy) == 0) {
    return;
  }
  const int before = stats.pixels;
  line(target, ax, ay, bx, by, color, stats);
  line(target, bx, by, cx, cy, color, stats);
  line(target, cx, cy, ax, ay, color, stats);
  stats.outline_pixels += stats.pixels - before;
  stats.pixels = before;
  ++stats.polygon_outlines;
}

void fill_triangle_depth(slice::Image& target, int ax, int ay, int bx, int by,
                         int cx, int cy, double iz0, double iz1, double iz2,
                         const Color& color, MapRasterStats& stats,
                         std::vector<float>& depth) {
  const long long area = edge(ax, ay, bx, by, cx, cy);
  if (area == 0) {
    return;
  }
  const int min_x = std::max(0, std::min({ax, bx, cx}));
  const int max_x = std::min(static_cast<int>(target.width) - 1,
                             std::max({ax, bx, cx}));
  const int min_y = std::max(0, std::min({ay, by, cy}));
  const int max_y = std::min(static_cast<int>(target.height) - 1,
                             std::max({ay, by, cy}));
  for (int y = min_y; y <= max_y; ++y) {
    for (int x = min_x; x <= max_x; ++x) {
      const long long w0 = edge(bx, by, cx, cy, x, y);
      const long long w1 = edge(cx, cy, ax, ay, x, y);
      const long long w2 = edge(ax, ay, bx, by, x, y);
      const bool inside = (w0 >= 0 && w1 >= 0 && w2 >= 0) ||
                          (w0 <= 0 && w1 <= 0 && w2 <= 0);
      if (!inside) {
        continue;
      }
      const double inv_z = (static_cast<double>(w0) * iz0 +
                            static_cast<double>(w1) * iz1 +
                            static_cast<double>(w2) * iz2) /
                           static_cast<double>(area);
      const std::size_t index =
          static_cast<std::size_t>(y) * target.width +
          static_cast<std::size_t>(x);
      ++stats.depth_tests;
      if (inv_z <= static_cast<double>(depth[index]) + 1e-12) {
        ++stats.depth_rejected;
        continue;
      }
      depth[index] = static_cast<float>(inv_z);
      put(target, x, y, color, stats);
      ++stats.polygon_pixels;
      --stats.pixels;  // keep line and polygon pixel counts separate
    }
  }
}

void line_depth(slice::Image& target, int x0, int y0, int x1, int y1,
                double iz0, double iz1, const Color& color,
                MapRasterStats& stats, std::vector<float>& depth) {
  int dx = std::abs(x1 - x0);
  int dy = -std::abs(y1 - y0);
  const int sx = x0 < x1 ? 1 : -1;
  const int sy = y0 < y1 ? 1 : -1;
  const int steps = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
  int step = 0;
  int error = dx + dy;
  while (true) {
    const double t = steps > 0 ? static_cast<double>(step) / steps : 0.0;
    const double inv_z = iz0 + (iz1 - iz0) * t;
    if (x0 >= 0 && y0 >= 0 &&
        static_cast<std::uint32_t>(x0) < target.width &&
        static_cast<std::uint32_t>(y0) < target.height) {
      const std::size_t index =
          static_cast<std::size_t>(y0) * target.width +
          static_cast<std::size_t>(x0);
      if (inv_z > static_cast<double>(depth[index]) + 1e-12) {
        depth[index] = static_cast<float>(inv_z);
        put(target, x0, y0, color, stats);
      } else {
        ++stats.line_depth_rejected;
      }
    }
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
    ++step;
  }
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
  std::vector<float> unused_depth;
  rasterize_map(target, map, camera, options, stats, unused_depth);
}

void rasterize_map(slice::Image& target, const ArcadeMap& map,
                   const ArcadeCamera& camera, const MapRasterOptions& options,
                   MapRasterStats& stats, std::vector<float>& depth_buffer) {
  stats = MapRasterStats{};
  if (target.width == 0 || target.height == 0 || map.points.empty()) {
    return;
  }
  const bool use_depth =
      options.depth_test &&
      depth_buffer.size() == static_cast<std::size_t>(target.width) * target.height;
  if (use_depth) {
    std::fill(depth_buffer.begin(), depth_buffer.end(), 0.0f);
  }
  if (options.include_polygons) {
    struct Projected {
      int sx[3];
      int sy[3];
      double inv_z[3];
      double depth;
      Color color;
    };
    std::vector<Projected> projected;
    projected.reserve(map.polygons.size());
    for (const ArcadePolygon& polygon : map.polygons) {
      int index[3] = {polygon.points[0], polygon.points[1], polygon.points[2]};
      if (index[0] < 0 || index[1] < 0 || index[2] < 0 ||
          static_cast<std::size_t>(index[0]) >= map.points.size() ||
          static_cast<std::size_t>(index[1]) >= map.points.size() ||
          static_cast<std::size_t>(index[2]) >= map.points.size()) {
        continue;
      }
      Projected entry;
      entry.depth = 0.0;
      bool visible = true;
      for (int i = 0; i < 3; ++i) {
        const ArcadePoint& p = map.points[static_cast<std::size_t>(index[i])];
        const double radius = p.radius > 0.0f ? p.radius : options.radius;
        double px = 0.0;
        double py = 0.0;
        double depth = 0.0;
        if (!project_point_depth(camera, p.longitude, p.polar_angle, radius, px,
                                 py, depth)) {
          visible = false;
          break;
        }
        entry.sx[i] = static_cast<int>(std::lround(px));
        entry.sy[i] = static_cast<int>(std::lround(py));
        entry.inv_z[i] = 1.0 / depth;
        entry.depth += depth;
      }
      if (!visible) {
        ++stats.culled_polygons;
        continue;
      }
      entry.depth /= 3.0;
      entry.color = color_at(map, polygon.color_offsets[0]);
      projected.push_back(entry);
    }
    // Painter's algorithm: draw far triangles first, near ones last.
    std::stable_sort(projected.begin(), projected.end(),
                     [](const Projected& a, const Projected& b) {
                       return a.depth > b.depth;
                     });
    for (const Projected& entry : projected) {
      if (use_depth) {
        fill_triangle_depth(target, entry.sx[0], entry.sy[0], entry.sx[1],
                            entry.sy[1], entry.sx[2], entry.sy[2],
                            entry.inv_z[0], entry.inv_z[1], entry.inv_z[2],
                            entry.color, stats, depth_buffer);
      } else {
        fill_triangle(target, entry.sx[0], entry.sy[0], entry.sx[1],
                      entry.sy[1], entry.sx[2], entry.sy[2], entry.color,
                      stats);
      }
      if (options.include_polygon_outlines) {
        outline_triangle(target, entry.sx[0], entry.sy[0], entry.sx[1],
                         entry.sy[1], entry.sx[2], entry.sy[2],
                         darken(entry.color, 3, 5), stats);
      }
      ++stats.polygons;
    }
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
    double az = 0.0;
    double bz = 0.0;
    if (!project_point_depth(camera, a.longitude, a.polar_angle, radius_a, ax,
                             ay, az) ||
        !project_point_depth(camera, b.longitude, b.polar_angle, radius_b, bx,
                             by, bz)) {
      ++stats.culled;
      continue;
    }
    const Color color = color_at(map, link.first_color);
    const int ix0 = static_cast<int>(std::lround(ax));
    const int iy0 = static_cast<int>(std::lround(ay));
    const int ix1 = static_cast<int>(std::lround(bx));
    const int iy1 = static_cast<int>(std::lround(by));
    if (use_depth && options.depth_test_lines) {
      line_depth(target, ix0, iy0, ix1, iy1, 1.0 / az, 1.0 / bz, color, stats,
                 depth_buffer);
    } else {
      line(target, ix0, iy0, ix1, iy1, color, stats);
    }
    ++stats.segments;
  }
}

} // namespace srhd::game::arcade
