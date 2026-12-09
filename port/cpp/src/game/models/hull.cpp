#include "srhd/game/models/hull.hpp"

#include "detail/cursor.hpp"
#include "detail/version.hpp"

#include <exception>
#include <string>

namespace srhd::game::models {
namespace {

constexpr std::int32_t kHullPointsVersion = 51;
constexpr std::int32_t kPirateBuiltVersion = 50;
constexpr std::int32_t kHullFullStatsVersion = 51;
constexpr std::int32_t kInterceptorBlockVersion = 52;
constexpr std::int32_t kLegacyInterceptorVersion = 51;
constexpr std::int32_t kHullTypeDirectVersion = 88;
constexpr std::int32_t kLegacyHullTypeVersion = 67;
constexpr std::int32_t kHullSeriesCrcVersion = 163;

std::uint8_t convert_hull_type(std::uint8_t saved,
                               std::int32_t loaded_save_version) {
  if (loaded_save_version >= kHullTypeDirectVersion) {
    return saved;
  }
  if (saved > 26 && loaded_save_version < kLegacyHullTypeVersion) {
    return static_cast<std::uint8_t>(HullType::kSpecial);
  }
  if (saved > 6 && saved < 24) {
    return 6;
  }
  if (saved >= 24) {
    return static_cast<std::uint8_t>(saved - 17u);
  }
  return saved;
}

} // namespace

Hull read_hull(srhd::resources::ByteBuffer& buffer,
               std::int32_t loaded_save_version) {
  detail::validate_version(loaded_save_version);
  Hull hull;
  hull.base = read_item(buffer, loaded_save_version);
  detail::Stream stream(buffer);
  try {
    hull.hull_points = loaded_save_version >= kHullPointsVersion
                           ? stream.i32()
                           : static_cast<std::int32_t>(stream.u16());
    hull.tech_level = stream.byte();
    hull.armor = static_cast<std::int8_t>(stream.byte());
    hull.hull_type = convert_hull_type(stream.byte(), loaded_save_version);
    if (loaded_save_version >= kHullSeriesCrcVersion) {
      hull.hull_series = stream.i32();
      hull.hull_series_crc =
          hull.hull_series == -1 ? 0u : stream.u32();
    } else {
      const std::uint8_t saved_series = stream.byte();
      hull.hull_series = saved_series == 0xFF ? -1 : saved_series;
      hull.hull_series_crc = 0;
    }
    hull.pirate_built = loaded_save_version >= kPirateBuiltVersion &&
                        stream.byte() != 0;
    hull.capital_ship = 0;
    hull.impulse_shields_enabled = false;
    hull.interceptors_enabled = false;
    hull.energy = 0;
    hull.energy_max = 0;
    if (loaded_save_version >= kHullFullStatsVersion) {
      hull.capital_ship = stream.byte();
      hull.impulse_shields_enabled = stream.byte() != 0;
      hull.interceptors_enabled = stream.byte() != 0;
      hull.energy = stream.i32();
      hull.energy_max = stream.i32();
    }
    if (loaded_save_version >= kInterceptorBlockVersion &&
        hull.interceptors_enabled) {
      hull.interceptor_target_id = stream.u32();
      hull.interceptor_targeting_strategy = stream.byte();
      hull.interceptor_pass_count_override = stream.byte();
    } else if (loaded_save_version == kLegacyInterceptorVersion) {
      hull.interceptor_target_id = stream.u32();
    }
    return hull;
  } catch (const ModelFormatError&) {
    throw;
  } catch (const std::exception& error) {
    throw ModelFormatError(std::string("corrupted hull: ") + error.what());
  }
}

void write_hull(const Hull& hull, srhd::resources::ByteBuffer& buffer) {
  write_item(hull.base, buffer);
  buffer.add_i32(hull.hull_points);
  buffer.add_byte(hull.tech_level);
  buffer.add_byte(static_cast<std::uint8_t>(hull.armor));
  buffer.add_byte(hull.hull_type);
  buffer.add_i32(hull.hull_series);
  if (hull.hull_series != -1) {
    buffer.add_u32(hull.hull_series_crc);
  }
  buffer.add_bool(hull.pirate_built);
  buffer.add_byte(hull.capital_ship);
  buffer.add_bool(hull.impulse_shields_enabled);
  buffer.add_bool(hull.interceptors_enabled);
  buffer.add_i32(hull.energy);
  buffer.add_i32(hull.energy_max);
  if (hull.interceptors_enabled) {
    buffer.add_u32(hull.interceptor_target_id);
    buffer.add_byte(hull.interceptor_targeting_strategy);
    buffer.add_byte(hull.interceptor_pass_count_override);
  }
}

} // namespace srhd::game::models
