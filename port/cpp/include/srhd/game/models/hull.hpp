#pragma once

#include "srhd/game/models/item.hpp"

#include <cstdint>

namespace srhd::game::models {

struct Hull {
  Item base;
  std::int32_t hull_points = 0;
  std::uint8_t tech_level = 0;
  std::int8_t armor = 0;
  std::uint8_t hull_type = static_cast<std::uint8_t>(HullType::kRanger);
  std::int32_t hull_series = -1;
  std::uint32_t hull_series_crc = 0;
  bool pirate_built = false;
  std::uint8_t capital_ship = 0;
  bool impulse_shields_enabled = false;
  bool interceptors_enabled = false;
  std::int32_t energy = 0;
  std::int32_t energy_max = 0;
  std::uint32_t interceptor_target_id = 0;
  std::uint8_t interceptor_targeting_strategy = 0;
  std::uint8_t interceptor_pass_count_override = 0;
};

Hull read_hull(srhd::resources::ByteBuffer& buffer,
               std::int32_t loaded_save_version);
void write_hull(const Hull& hull, srhd::resources::ByteBuffer& buffer);

} // namespace srhd::game::models
