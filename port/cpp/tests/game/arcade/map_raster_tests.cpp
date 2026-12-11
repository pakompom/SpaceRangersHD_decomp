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
  uses_colour_buffer();
  if (failures == 0) {
    std::puts("map_raster_tests: all checks passed");
    return 0;
  }
  return 1;
}
