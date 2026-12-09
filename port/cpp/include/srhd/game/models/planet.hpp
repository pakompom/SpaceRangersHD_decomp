#pragma once

#include "srhd/game/models/enums.hpp"
#include "srhd/game/models/item.hpp"
#include "srhd/game/models/ship.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace srhd::game::models {

inline constexpr std::size_t kMaxPlanetListCount = 10000;
inline constexpr std::size_t kInventionTrackCount = 20;
inline constexpr std::size_t kPlanetGoodsCount = 8;

struct PlanetGoodsEntry {
  std::int32_t count = 0;
  float price_state = 0.0f;
  std::int32_t purchase_price = 0;
  std::int32_t base_sale_price = 0;
  std::uint8_t scarcity_ticks = 0;
  std::uint8_t surplus_ticks = 0;
};

struct PlanetSatellite {
  std::uint32_t id = 0;
  std::u16string graph_key;
  srhd::resources::ByteBuffer state;
  float orbit_angle = 0.0f;
};

struct PlanetSurfaceLootEntry {
  std::uint8_t grid_x = 0;
  std::uint8_t grid_y = 0;
  PlanetTerrainKind terrain_kind = PlanetTerrainKind::kWater;
  std::int32_t surface_tile_index = 0;
  bool unavailable = false;
  std::uint8_t item_type = static_cast<std::uint8_t>(ItemType::kFood);
  Item item;
};

struct PlanetWarrior {
  std::uint8_t type_id = 0;
  Ship ship;
};

struct Planet {
  std::uint32_t id = 0;
  std::int32_t generation_seed = 0;
  std::uint32_t random_state = 0;
  std::u16string name;
  float orbit_angle_degrees = 0.0f;
  float orbit_radius = 0.0f;
  float orbital_velocity = 0.0f;
  std::int32_t reserved_save_value = 0;
  std::int32_t radius = 0;
  std::int32_t water_tiles = 0;
  std::int32_t water_explored = 0;
  std::int32_t land_tiles = 0;
  std::int32_t land_explored = 0;
  std::int32_t hill_tiles = 0;
  std::int32_t hill_explored = 0;
  std::uint8_t probe_orbit_count = 0;
  bool has_player_landed = false;
  std::array<std::uint8_t, kInventionTrackCount> invention_levels{};
  std::uint8_t current_invention = 0;
  float current_invention_points = 0.0f;
  std::uint8_t research_level_percent = 0;
  std::uint8_t research_level_step = 0;
  std::uint32_t population = 0;
  PlanetEconomy economy = PlanetEconomy::kAgricultural;
  std::uint32_t money = 0;
  std::uint8_t owner_id = 0;
  std::uint8_t race_id = 0;
  PlanetGovernment government = PlanetGovernment::kAnarchy;
  std::array<PlanetGoodsEntry, kPlanetGoodsCount> goods{};
  std::vector<std::uint8_t> ranger_relations;
  std::vector<ShipInventoryItem> equipment_shop;
  std::vector<PlanetWarrior> warriors;
  std::uint16_t home_ranger_count = 0;
  std::uint16_t home_transport_count = 0;
  std::array<std::uint16_t, 3> reserved_words{};
  std::uint16_t legacy_reserved_word = 0;
  std::uint16_t graphic_radius = 0;
  std::u16string graph_name;
  std::uint16_t rotation_timer_interval = 0;
  std::int32_t surface_map_step = 0;
  std::uint8_t ring_kind = 0;
  std::int32_t text_quest_id = -1;
  std::vector<PlanetSatellite> satellites;
  std::vector<PlanetSurfaceLootEntry> surface_loot_entries;
  bool no_landing = false;
  std::uint8_t shop_update_mode = 0;
  bool no_automatic_ship_spawning = false;
  bool no_random_events = false;
  bool is_main_pirate_planet = false;
  std::u16string custom_faction;
};

Planet read_planet(srhd::resources::ByteBuffer& buffer,
                   std::int32_t loaded_save_version);
void write_planet(const Planet& planet, srhd::resources::ByteBuffer& buffer);

} // namespace srhd::game::models
