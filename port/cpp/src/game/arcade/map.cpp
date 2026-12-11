#include "srhd/game/arcade/map.hpp"

#include <cstring>

namespace srhd::game::arcade {
namespace {

struct Reader {
  const std::uint8_t* data = nullptr;
  std::size_t size = 0;
  std::size_t offset = 0;

  bool u32(std::uint32_t& value) {
    if (offset + 4 > size) return false;
    value = static_cast<std::uint32_t>(data[offset]) |
            (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
            (static_cast<std::uint32_t>(data[offset + 2]) << 16) |
            (static_cast<std::uint32_t>(data[offset + 3]) << 24);
    offset += 4;
    return true;
  }
  bool i32(std::int32_t& value) {
    std::uint32_t raw = 0;
    if (!u32(raw)) return false;
    std::memcpy(&value, &raw, 4);
    return true;
  }
  bool f32(float& value) {
    std::uint32_t raw = 0;
    if (!u32(raw)) return false;
    std::memcpy(&value, &raw, 4);
    return true;
  }
  bool u8(std::uint8_t& value) {
    if (offset + 1 > size) return false;
    value = data[offset++];
    return true;
  }
  bool u16(std::uint16_t& value) {
    if (offset + 2 > size) return false;
    value = static_cast<std::uint16_t>(data[offset]) |
            (static_cast<std::uint16_t>(data[offset + 1]) << 8);
    offset += 2;
    return true;
  }
  bool wide_string(std::u16string& value) {
    value.clear();
    for (std::size_t i = 0; i < 4096; ++i) {
      std::uint16_t unit = 0;
      if (!u16(unit)) return false;
      if (unit == 0) return true;
      value.push_back(static_cast<char16_t>(unit));
    }
    return false;
  }
  bool skip(std::size_t count) {
    if (offset + count > size) return false;
    offset += count;
    return true;
  }
};

} // namespace

bool parse_arcade_map(const std::vector<std::uint8_t>& bytes, ArcadeMap& out) {
  Reader reader{bytes.data(), bytes.size(), 0};
  out = ArcadeMap{};
  std::uint32_t magic = 0;
  if (!reader.u32(magic) || magic != 0x6D776261u) {
    return false;
  }
  if (!reader.u32(out.version) || !reader.f32(out.sphere_radius)) {
    return false;
  }
  std::int32_t color_size = 0;
  if (!reader.i32(color_size) || color_size < 0) {
    return false;
  }
  if (!reader.skip(static_cast<std::size_t>(color_size))) {
    return false;
  }
  out.color_buffer.assign(bytes.begin() + static_cast<std::ptrdiff_t>(reader.offset - color_size),
                          bytes.begin() + static_cast<std::ptrdiff_t>(reader.offset));

  std::int32_t point_count = 0;
  if (!reader.i32(point_count) || point_count < 0) {
    return false;
  }
  out.points.reserve(static_cast<std::size_t>(point_count));
  for (std::int32_t i = 0; i < point_count; ++i) {
    ArcadePoint point;
    if (!reader.f32(point.longitude) || !reader.f32(point.polar_angle) ||
        !reader.f32(point.radius)) {
      return false;
    }
    out.points.push_back(point);
  }

  std::int32_t line_count = 0;
  if (!reader.i32(line_count) || line_count < 0) {
    return false;
  }
  out.lines.reserve(static_cast<std::size_t>(line_count));
  for (std::int32_t i = 0; i < line_count; ++i) {
    ArcadeLine line;
    std::uint8_t visible = 0;
    std::uint8_t collidable = 0;
    if (!reader.i32(line.first) || !reader.i32(line.last) ||
        !reader.u8(visible) || !reader.u8(collidable)) {
      return false;
    }
    line.visible = visible != 0;
    line.collidable = collidable != 0;
    if (line.visible) {
      if (!reader.i32(line.first_color) || !reader.i32(line.last_color)) {
        return false;
      }
    }
    if (line.first < 0 || line.last < 0 ||
        static_cast<std::size_t>(line.first) >= out.points.size() ||
        static_cast<std::size_t>(line.last) >= out.points.size()) {
      return false;
    }
    out.lines.push_back(line);
  }
  std::int32_t zone_count = 0;
  if (!reader.i32(zone_count) || zone_count < 0) {
    return false;
  }
  out.zones.reserve(static_cast<std::size_t>(zone_count));
  for (std::int32_t i = 0; i < zone_count; ++i) {
    ArcadeZone zone;
    if (!reader.f32(zone.longitude) || !reader.f32(zone.polar_angle) ||
        !reader.f32(zone.radius_degrees) || !reader.i32(zone.kind) ||
        !reader.wide_string(zone.name) || !reader.i32(zone.barrier_health) ||
        !reader.i32(zone.gravity_strength) || !reader.i32(zone.damage_per_tick) ||
        !reader.u32(zone.bonus_flags) || !reader.i32(zone.bonus_respawn_class)) {
      return false;
    }
    out.zones.push_back(std::move(zone));
  }

  std::int32_t link_count = 0;
  if (!reader.i32(link_count) || link_count < 0) {
    return false;
  }
  out.zone_links.reserve(static_cast<std::size_t>(link_count));
  for (std::int32_t i = 0; i < link_count; ++i) {
    ArcadeZoneLink link;
    if (!reader.i32(link.first) || !reader.i32(link.last) ||
        !reader.i32(link.barrier_link_mode)) {
      return false;
    }
    if (link.first < 0 || link.last < 0 ||
        static_cast<std::size_t>(link.first) >= out.zones.size() ||
        static_cast<std::size_t>(link.last) >= out.zones.size()) {
      return false;
    }
    out.zone_links.push_back(link);
  }

  std::int32_t polygon_count = 0;
  if (!reader.i32(polygon_count) || polygon_count < 0) {
    return false;
  }
  out.polygons.reserve(static_cast<std::size_t>(polygon_count));
  for (std::int32_t i = 0; i < polygon_count; ++i) {
    ArcadePolygon polygon;
    if (!reader.i32(polygon.material)) {
      return false;
    }
    for (std::size_t corner = 0; corner < 3; ++corner) {
      if (!reader.i32(polygon.points[corner]) ||
          !reader.i32(polygon.color_offsets[corner])) {
        return false;
      }
      if (polygon.points[corner] < 0 ||
          static_cast<std::size_t>(polygon.points[corner]) >=
              out.points.size()) {
        return false;
      }
    }
    out.polygons.push_back(polygon);
  }
  return true;
}

} // namespace srhd::game::arcade
