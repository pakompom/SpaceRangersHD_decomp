#pragma once

#include <cstdint>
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

struct ArcadeMap {
  std::uint32_t version = 0;
  float sphere_radius = 0.0f;
  std::vector<std::uint8_t> color_buffer;
  std::vector<ArcadePoint> points;
  std::vector<ArcadeLine> lines;
};

// Parses the start of an ABMap .map file (TfAB.LoadMap + ab_StopLine_Load).  The
// zone and polygon sections are not parsed yet.  Returns false on a bad magic or
// truncated input.
bool parse_arcade_map(const std::vector<std::uint8_t>& bytes, ArcadeMap& out);

} // namespace srhd::game::arcade
