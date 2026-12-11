#include "srhd/game/arcade/map_raster.hpp"

#include <cstdio>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}
using namespace srhd::game::arcade;

srhd::slice::Image make_target(int size) {
  srhd::slice::Image image;
  image.width = static_cast<std::uint32_t>(size);
  image.height = static_cast<std::uint32_t>(size);
  image.stride_bytes = static_cast<std::uint32_t>(size) * 4;
  image.pixels.assign(static_cast<std::size_t>(size) * size * 4, 0);
  return image;
}

ArcadeCamera make_camera(int size) {
  ArcadeCamera camera;
  camera.longitude = 0.0;
  camera.polar = 90.0;
  camera.scale = size;
  camera.center_x = size / 2.0;
  camera.center_y = size / 2.0;
  return camera;
}

ArcadeLine line(int first, int last) {
  ArcadeLine link;
  link.first = first;
  link.last = last;
  link.visible = true;
  return link;
}

void draws_front_lines() {
  ArcadeMap map;
  ArcadePoint a;
  a.longitude = -20.0f;
  a.polar_angle = 90.0f;
  ArcadePoint b;
  b.longitude = 20.0f;
  b.polar_angle = 90.0f;
  map.points = {a, b};
  map.lines = {line(0, 1)};
  auto target = make_target(64);
  MapRasterStats stats;
  rasterize_map(target, map, make_camera(64), {}, stats);
  check(stats.segments == 1, "the visible line is drawn");
  check(stats.pixels > 5, "the line covers pixels");
  bool opaque = false;
  for (std::size_t i = 3; i < target.pixels.size(); i += 4) {
    opaque = opaque || target.pixels[i] == 255;
  }
  check(opaque, "drawn pixels are opaque");
}

void culls_hidden_lines() {
  ArcadeMap map;
  ArcadePoint a;
  a.longitude = 180.0f;
  a.polar_angle = 90.0f;
  ArcadePoint b;
  b.longitude = 175.0f;
  b.polar_angle = 90.0f;
  map.points = {a, b};
  map.lines = {line(0, 1)};
  auto target = make_target(32);
  MapRasterStats stats;
  rasterize_map(target, map, make_camera(32), {}, stats);
  check(stats.segments == 0 && stats.pixels == 0, "back lines are culled");
  check(stats.culled == 1, "the culled line is counted");
}

void skips_invisible_and_bad() {
  ArcadeMap map;
  ArcadePoint a;
  ArcadePoint b;
  map.points = {a, b};
  ArcadeLine hidden = line(0, 1);
  hidden.visible = false;
  map.lines = {hidden, line(0, 5), line(-1, 1)};
  auto target = make_target(16);
  MapRasterStats stats;
  rasterize_map(target, map, make_camera(16), {}, stats);
  check(stats.segments == 0, "hidden and out-of-range lines are skipped");
}

void fills_polygons() {
  ArcadeMap map;
  ArcadePoint a;
  a.longitude = -20.0f;
  a.polar_angle = 80.0f;
  ArcadePoint b;
  b.longitude = 20.0f;
  b.polar_angle = 80.0f;
  ArcadePoint c;
  c.longitude = 0.0f;
  c.polar_angle = 100.0f;
  map.points = {a, b, c};
  ArcadePolygon polygon;
  polygon.points = {0, 1, 2};
  polygon.color_offsets = {0, 0, 0};
  map.polygons = {polygon};
  map.color_buffer = {0, 0, 255, 255};

  auto target = make_target(64);
  MapRasterOptions options;
  options.include_polygons = false;
  MapRasterStats stats;
  rasterize_map(target, map, make_camera(64), options, stats);
  check(stats.polygons == 0, "polygons are skipped without the flag");

  target = make_target(64);
  options.include_polygons = true;
  rasterize_map(target, map, make_camera(64), options, stats);
  check(stats.polygons == 1, "the triangle is filled");
  check(stats.polygon_pixels > 10, "the triangle covers pixels");
  check(stats.pixels == 0, "polygon pixels are counted separately");
}

void outlines_polygons() {
  ArcadeMap map;
  ArcadePoint a;
  a.longitude = -20.0f;
  a.polar_angle = 80.0f;
  ArcadePoint b;
  b.longitude = 20.0f;
  b.polar_angle = 80.0f;
  ArcadePoint c;
  c.longitude = 0.0f;
  c.polar_angle = 100.0f;
  map.points = {a, b, c};
  ArcadePolygon polygon;
  polygon.points = {0, 1, 2};
  polygon.color_offsets = {0, 0, 0};
  map.polygons = {polygon};
  map.color_buffer = {0, 0, 200, 255};

  auto target = make_target(64);
  MapRasterOptions options;
  options.include_polygons = true;
  options.include_polygon_outlines = false;
  MapRasterStats stats;
  rasterize_map(target, map, make_camera(64), options, stats);
  check(stats.polygon_outlines == 0, "outlines are skipped without the flag");
  check(stats.outline_pixels == 0, "no outline pixels without the flag");

  target = make_target(64);
  options.include_polygon_outlines = true;
  rasterize_map(target, map, make_camera(64), options, stats);
  check(stats.polygons == 1, "the filled triangle is still counted");
  check(stats.polygon_outlines == 1, "the triangle is outlined");
  check(stats.outline_pixels > 0, "outline pixels are counted");
  check(stats.pixels == 0, "outline pixels are separate from lines");
  bool darkened = false;
  for (std::size_t i = 0; i + 3 < target.pixels.size(); i += 4) {
    if (target.pixels[i] == 120 && target.pixels[i + 3] == 255) {
      darkened = true;
      break;
    }
  }
  check(darkened, "outlines use a darkened colour");
}

void culls_polygons() {
  ArcadeMap map;
  ArcadePoint a;
  a.longitude = 180.0f;
  a.polar_angle = 90.0f;
  ArcadePoint b;
  b.longitude = 175.0f;
  b.polar_angle = 90.0f;
  ArcadePoint c;
  c.longitude = 178.0f;
  c.polar_angle = 95.0f;
  map.points = {a, b, c};
  ArcadePolygon polygon;
  polygon.points = {0, 1, 2};
  map.polygons = {polygon};
  auto target = make_target(32);
  MapRasterOptions options;
  options.include_polygons = true;
  MapRasterStats stats;
  rasterize_map(target, map, make_camera(32), options, stats);
  check(stats.polygons == 0, "a back-facing triangle is not filled");
  check(stats.culled_polygons == 1, "the culled triangle is counted");
}

void uses_colour_buffer() {
  ArcadeMap map;
  ArcadePoint a;
  ArcadePoint b;
  map.points = {a, b};
  ArcadeLine link = line(0, 1);
  link.first_color = 0;
  map.lines = {link};
  map.color_buffer = {10, 20, 30, 255};
  auto target = make_target(16);
  MapRasterStats stats;
  rasterize_map(target, map, make_camera(16), {}, stats);
  bool found = false;
  for (std::size_t i = 0; i + 3 < target.pixels.size(); i += 4) {
    if (target.pixels[i + 3] == 255) {
      found = target.pixels[i] == 30 && target.pixels[i + 1] == 20 &&
              target.pixels[i + 2] == 10;
      break;
    }
  }
  check(found, "the fg/bg colours come from the colour buffer");
}
} // namespace

int main() {
  draws_front_lines();
  culls_hidden_lines();
  skips_invisible_and_bad();
  fills_polygons();
  outlines_polygons();
  culls_polygons();
  uses_colour_buffer();
  if (failures == 0) {
    std::puts("map_raster_tests: all checks passed");
    return 0;
  }
  return 1;
}
