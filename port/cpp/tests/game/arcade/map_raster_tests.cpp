#include "srhd/game/arcade/map_raster.hpp"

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

void sorts_polygons_by_depth() {
  ArcadeMap map;
  auto point = [](float lon, float polar, float radius) {
    ArcadePoint p;
    p.longitude = lon;
    p.polar_angle = polar;
    p.radius = radius;
    return p;
  };
  map.points = {point(-30.0f, 90.0f, 500.0f), point(30.0f, 90.0f, 500.0f),
                point(0.0f, 70.0f, 500.0f), point(-10.0f, 90.0f, 900.0f),
                point(10.0f, 90.0f, 900.0f), point(0.0f, 82.0f, 900.0f)};
  ArcadePolygon far;
  far.points = {0, 1, 2};
  far.color_offsets = {0, 0, 0};
  ArcadePolygon near;
  near.points = {3, 4, 5};
  near.color_offsets = {4, 4, 4};
  map.polygons = {near, far};
  map.color_buffer = {255, 0, 0, 255, 0, 0, 255, 255};

  auto target = make_target(64);
  MapRasterOptions options;
  options.include_polygons = true;
  MapRasterStats stats;
  rasterize_map(target, map, make_camera(64), options, stats);
  check(stats.polygons == 2, "both triangles are filled");
  const std::size_t center =
      (static_cast<std::size_t>(32) * target.stride_bytes) + 32 * 4;
  check(target.pixels[center] == 255 && target.pixels[center + 2] == 0,
        "the nearer triangle is drawn over the farther one");
}

void depth_tests_polygons() {
  ArcadeMap map;
  auto point = [](float lon, float polar, float radius) {
    ArcadePoint p;
    p.longitude = lon;
    p.polar_angle = polar;
    p.radius = radius;
    return p;
  };
  map.points = {point(-10.0f, 90.0f, 900.0f), point(10.0f, 90.0f, 900.0f),
                point(0.0f, 82.0f, 900.0f)};
  ArcadePolygon first;
  first.points = {0, 1, 2};
  first.color_offsets = {4, 4, 4};
  ArcadePolygon second = first;
  second.color_offsets = {0, 0, 0};
  map.polygons = {first, second};
  map.color_buffer = {255, 0, 0, 255, 0, 0, 255, 255};
  MapRasterOptions options;
  options.include_polygons = true;
  options.depth_test = true;
  auto target = make_target(64);
  std::vector<float> depth(64 * 64, 0.0f);
  MapRasterStats stats;
  rasterize_map(target, map, make_camera(64), options, stats, depth);
  check(stats.polygons == 2, "both triangles are processed");
  check(stats.depth_tests > 0, "pixels are depth tested");
  check(stats.depth_rejected > 0, "the coplanar second triangle is rejected");
  const std::size_t center =
      (static_cast<std::size_t>(32) * target.stride_bytes) + 32 * 4;
  check(target.pixels[center] == 255 && target.pixels[center + 2] == 0,
        "the first triangle keeps the equal-depth pixels");

  target = make_target(64);
  options.depth_test = false;
  depth.clear();
  rasterize_map(target, map, make_camera(64), options, stats, depth);
  check(stats.depth_tests == 0, "without the option nothing is depth tested");
  check(target.pixels[center + 2] == 255, "painter order still wins without depth");
}

void depth_tests_lines() {
  ArcadeMap map;
  auto point = [](float lon, float polar, float radius) {
    ArcadePoint p;
    p.longitude = lon;
    p.polar_angle = polar;
    p.radius = radius;
    return p;
  };
  map.points = {point(-20.0f, 90.0f, 900.0f), point(20.0f, 90.0f, 900.0f),
                point(0.0f, 70.0f, 900.0f), point(-30.0f, 90.0f, 500.0f),
                point(30.0f, 90.0f, 500.0f)};
  ArcadePolygon near;
  near.points = {0, 1, 2};
  near.color_offsets = {0, 0, 0};
  map.polygons = {near};
  ArcadeLine behind;
  behind.first = 3;
  behind.last = 4;
  behind.visible = true;
  map.lines = {behind};
  map.color_buffer = {255, 0, 0, 255};

  MapRasterOptions options;
  options.include_polygons = true;
  options.depth_test = true;
  auto target = make_target(64);
  std::vector<float> depth(64 * 64, 0.0f);
  MapRasterStats stats;
  rasterize_map(target, map, make_camera(64), options, stats, depth);
  check(stats.segments == 1, "the line is processed");
  check(stats.line_depth_rejected == 0, "lines skip the depth test by default");
  const int plain_pixels = stats.pixels;

  target = make_target(64);
  depth.assign(64 * 64, 0.0f);
  options.depth_test_lines = true;
  rasterize_map(target, map, make_camera(64), options, stats, depth);
  check(stats.line_depth_rejected > 0,
        "pixels behind the triangle are rejected");
  check(stats.pixels < plain_pixels, "fewer line pixels survive the depth test");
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
  sorts_polygons_by_depth();
  depth_tests_polygons();
  depth_tests_lines();
  culls_polygons();
  uses_colour_buffer();
  if (failures == 0) {
    std::puts("map_raster_tests: all checks passed");
    return 0;
  }
  return 1;
}
