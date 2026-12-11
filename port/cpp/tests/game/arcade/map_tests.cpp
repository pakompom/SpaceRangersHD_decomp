#include "srhd/game/arcade/map.hpp"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) { ++failures; std::fprintf(stderr, "FAIL: %s\n", what); }
}
using namespace srhd::game::arcade;

void put_u32(std::vector<std::uint8_t>& b, std::uint32_t v) {
  for (int i = 0; i < 4; ++i) b.push_back((v >> (8 * i)) & 0xFF);
}
void put_f32(std::vector<std::uint8_t>& b, float v) {
  std::uint32_t raw; std::memcpy(&raw, &v, 4); put_u32(b, raw);
}
void put_bytes(std::vector<std::uint8_t>& b, std::initializer_list<std::uint8_t> v) {
  for (auto x : v) b.push_back(x);
}

void run() {
  std::vector<std::uint8_t> bytes;
  put_u32(bytes, 0x6D776261u);
  put_u32(bytes, 3);
  put_f32(bytes, 1000.0f);
  put_u32(bytes, 8);            // color buffer size
  for (int i = 0; i < 8; ++i) bytes.push_back(static_cast<std::uint8_t>(i));
  put_u32(bytes, 2);            // 2 points
  put_f32(bytes, 1.0f); put_f32(bytes, 2.0f); put_f32(bytes, 3.0f);
  put_f32(bytes, 4.0f); put_f32(bytes, 5.0f); put_f32(bytes, 6.0f);
  put_u32(bytes, 1);            // 1 line
  put_u32(bytes, 0); put_u32(bytes, 1);
  put_bytes(bytes, {1, 1});     // visible, collidable
  put_u32(bytes, 0); put_u32(bytes, 4);

  ArcadeMap map;
  check(parse_arcade_map(bytes, map), "the map parses");
  check(map.version == 3, "version");
  check(map.sphere_radius == 1000.0f, "sphere radius");
  check(map.color_buffer.size() == 8, "color buffer");
  check(map.points.size() == 2, "points");
  check(map.lines.size() == 1 && map.lines[0].visible && map.lines[0].collidable,
        "line flags");
  check(map.lines[0].last_color == 4, "line color offset");
  check(map.points[1].polar_angle == 5.0f, "point angles");

  std::vector<std::uint8_t> bad{1, 2, 3};
  ArcadeMap other;
  check(!parse_arcade_map(bad, other), "short input is rejected");
}
} // namespace

int main() { run(); if (failures == 0) std::printf("map_tests: all checks passed\n"); return failures == 0 ? 0 : 1; }
