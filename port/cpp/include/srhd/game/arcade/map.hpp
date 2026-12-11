#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace srhd::game::arcade {

// A stop point on the arcade sphere: longitude/polar angle and radius.
struct ArcadePoint {
  float longitude = 0.0f;
  float polar_angle = 0.0f;
  float radius = 0.0f;
};

// A stop line connecting two points, with optional colours into the map's colour
// buffer.
struct ArcadeLine {
  std::int32_t first = 0;
  std::int32_t last = 0;
  bool visible = false;
  bool collidable = false;
  std::int32_t first_color = 0;
  std::int32_t last_color = 0;
};

struct ArcadeZone {
  float longitude = 0.0f;
  float polar_angle = 0.0f;
  float radius_degrees = 0.0f;
  std::int32_t kind = 0;
  std::u16string name;
  std::int32_t barrier_health = 0;
  std::int32_t gravity_strength = 0;
  std::int32_t damage_per_tick = 0;
  std::uint32_t bonus_flags = 0;
  std::int32_t bonus_respawn_class = 0;
};

struct ArcadeZoneLink {
  std::int32_t first = 0;
  std::int32_t last = 0;
  std::int32_t barrier_link_mode = 0;
};

struct ArcadePolygon {
  std::int32_t material = 0;
  std::array<std::int32_t, 3> points{};
  std::array<std::int32_t, 3> color_offsets{};
};

struct ArcadeMap {
  std::uint32_t version = 0;
  float sphere_radius = 0.0f;
  std::vector<std::uint8_t> color_buffer;
  std::vector<ArcadePoint> points;
  std::vector<ArcadeLine> lines;
  std::vector<ArcadeZone> zones;
  std::vector<ArcadeZoneLink> zone_links;
  std::vector<ArcadePolygon> polygons;
};

// Parses the start of an ABMap .map file (TfAB.LoadMap + ab_StopLine_Load).  The
// zone and polygon sections are not parsed yet.  Returns false on a bad magic or
// truncated input.
bool parse_arcade_map(const std::vector<std::uint8_t>& bytes, ArcadeMap& out);

} // namespace srhd::game::arcade
