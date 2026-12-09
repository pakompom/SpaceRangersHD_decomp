#include "srhd/game/models/planet.hpp"

#include "detail/cursor.hpp"
#include "detail/version.hpp"

#include <algorithm>
#include <exception>
#include <string>
#include <utility>

namespace srhd::game::models {
namespace {

constexpr std::int32_t kHasPlayerLandedVersion = 99;
constexpr std::int32_t kLegacyInventionVersion = 90;
constexpr std::int32_t kPreGoodsFlagVersion = 96;
constexpr std::int32_t kLegacyReservedWordsVersion = 144;
constexpr std::int32_t kShopFlagsVersion = 83;
constexpr std::int32_t kCustomFactionVersion = 166;

std::uint16_t read_checked_count(detail::Stream& stream, const char* label) {
  const std::uint16_t count = stream.u16();
  if (count > kMaxPlanetListCount) {
    throw ModelFormatError(std::string(label) + " count > 10000");
  }
  return count;
}

void write_count(srhd::resources::ByteBuffer& buffer, std::size_t count,
                 const char* label) {
  if (count > kMaxPlanetListCount) {
    throw ModelFormatError(std::string(label) + " count > 10000");
  }
  buffer.add_u16(static_cast<std::uint16_t>(count));
}

} // namespace

Planet read_planet(srhd::resources::ByteBuffer& buffer,
                   std::int32_t loaded_save_version) {
  detail::validate_version(loaded_save_version);
  detail::Stream stream(buffer);
  try {
    Planet planet;
    planet.id = stream.u32();
    planet.generation_seed = stream.i32();
    planet.random_state = stream.u32();
    planet.name = stream.wide_string();
    planet.orbit_angle_degrees = stream.f32();
    planet.orbit_radius = stream.f32();
    planet.orbital_velocity = stream.f32();
    planet.reserved_save_value = stream.i32();
    planet.radius = stream.i32();
    planet.water_tiles = stream.i32();
    planet.water_explored = stream.i32();
    planet.land_tiles = stream.i32();
    planet.land_explored = stream.i32();
    planet.hill_tiles = stream.i32();
    planet.hill_explored = stream.i32();
    planet.probe_orbit_count = stream.byte();
    if (loaded_save_version >= kHasPlayerLandedVersion) {
      planet.has_player_landed = stream.byte() != 0;
    }
    for (std::size_t track = 0; track < kInventionTrackCount; ++track) {
      if (loaded_save_version <= kLegacyInventionVersion) {
        stream.byte();
        const auto raw = stream.byte();
        planet.invention_levels[track] =
            track < 8 ? raw
                      : static_cast<std::uint8_t>(
                            std::min(8, static_cast<int>(raw) * 2 - 1));
      } else {
        planet.invention_levels[track] = stream.byte();
      }
    }
    planet.current_invention =
        loaded_save_version <= kLegacyInventionVersion
            ? static_cast<std::uint8_t>(stream.byte() >> 1)
            : stream.byte();
    planet.current_invention_points = stream.f32();
    planet.research_level_percent = stream.byte();
    planet.research_level_step = stream.byte();
    planet.population = stream.u32();
    planet.economy = static_cast<PlanetEconomy>(stream.byte());
    planet.money = stream.u32();
    planet.owner_id = stream.byte();
    planet.race_id = stream.byte();
    planet.government = static_cast<PlanetGovernment>(stream.byte());
    if (loaded_save_version < kPreGoodsFlagVersion) {
      stream.byte();
    }
    for (PlanetGoodsEntry& goods : planet.goods) {
      goods.count = stream.i32();
      goods.price_state = stream.f32();
      goods.purchase_price = stream.i32();
      goods.base_sale_price = stream.i32();
      goods.scarcity_ticks = stream.byte();
      goods.surplus_ticks = stream.byte();
    }
    const std::uint16_t ranger_count =
        read_checked_count(stream, "ranger relations");
    planet.ranger_relations.reserve(ranger_count);
    for (std::uint16_t index = 0; index < ranger_count; ++index) {
      planet.ranger_relations.push_back(stream.byte());
    }
    const std::uint16_t shop_count =
        read_checked_count(stream, "equipment shop");
    planet.equipment_shop.reserve(shop_count);
    for (std::uint16_t index = 0; index < shop_count; ++index) {
      ShipInventoryItem entry;
      entry.item_type = static_cast<ItemType>(
          migrate_saved_item_type(stream.byte(), loaded_save_version));
      entry.item = read_item(buffer, loaded_save_version);
      entry.item.item_type = entry.item_type;
      planet.equipment_shop.push_back(std::move(entry));
    }
    const std::uint16_t warrior_count =
        read_checked_count(stream, "warriors");
    planet.warriors.reserve(warrior_count);
    for (std::uint16_t index = 0; index < warrior_count; ++index) {
      PlanetWarrior warrior;
      warrior.type_id = stream.byte();
      warrior.ship = read_ship(buffer, loaded_save_version);
      planet.warriors.push_back(std::move(warrior));
    }
    planet.home_ranger_count = stream.u16();
    planet.home_transport_count = stream.u16();
    for (std::uint16_t& word : planet.reserved_words) {
      word = stream.u16();
    }
    if (loaded_save_version < kLegacyReservedWordsVersion) {
      planet.legacy_reserved_word = stream.u16();
    }
    planet.graphic_radius = stream.u16();
    planet.graph_name = stream.wide_string();
    planet.rotation_timer_interval = stream.u16();
    planet.surface_map_step = stream.i32();
    planet.ring_kind = stream.byte();
    planet.text_quest_id = stream.i32();
    const std::uint16_t satellite_count =
        read_checked_count(stream, "satellites");
    planet.satellites.reserve(satellite_count);
    for (std::uint16_t index = 0; index < satellite_count; ++index) {
      PlanetSatellite satellite;
      satellite.id = stream.u32();
      satellite.graph_key = stream.wide_string();
      satellite.state = buffer.read_length_prefixed_buffer();
      satellite.orbit_angle = stream.f32();
      planet.satellites.push_back(std::move(satellite));
    }
    const std::uint16_t loot_count =
        read_checked_count(stream, "surface loot");
    planet.surface_loot_entries.reserve(loot_count);
    for (std::uint16_t index = 0; index < loot_count; ++index) {
      PlanetSurfaceLootEntry entry;
      entry.grid_x = stream.byte();
      entry.grid_y = stream.byte();
      entry.terrain_kind = static_cast<PlanetTerrainKind>(stream.byte());
      entry.surface_tile_index = stream.i32();
      entry.unavailable = stream.byte() != 0;
      entry.item_type =
          migrate_saved_item_type(stream.byte(), loaded_save_version);
      entry.item = read_item(buffer, loaded_save_version);
      entry.item.item_type = static_cast<ItemType>(entry.item_type);
      planet.surface_loot_entries.push_back(std::move(entry));
    }
    planet.no_landing = stream.byte() != 0;
    if (loaded_save_version >= kShopFlagsVersion) {
      const std::uint8_t flags = stream.byte();
      planet.shop_update_mode = static_cast<std::uint8_t>(flags & 3u);
      planet.no_automatic_ship_spawning = (flags & 4u) != 0;
      planet.no_random_events = (flags & 8u) != 0;
    }
    planet.is_main_pirate_planet = stream.byte() != 0;
    if (loaded_save_version >= kCustomFactionVersion) {
      planet.custom_faction = stream.wide_string();
    }
    return planet;
  } catch (const ModelFormatError&) {
    throw;
  } catch (const std::exception& error) {
    throw ModelFormatError(std::string("corrupted planet: ") + error.what());
  }
}

void write_planet(const Planet& planet,
                  srhd::resources::ByteBuffer& buffer) {
  buffer.add_u32(planet.id);
  buffer.add_i32(planet.generation_seed);
  buffer.add_u32(planet.random_state);
  buffer.add_wide_string_z(planet.name);
  buffer.add_f32(planet.orbit_angle_degrees);
  buffer.add_f32(planet.orbit_radius);
  buffer.add_f32(planet.orbital_velocity);
  buffer.add_i32(planet.reserved_save_value);
  buffer.add_i32(planet.radius);
  buffer.add_i32(planet.water_tiles);
  buffer.add_i32(planet.water_explored);
  buffer.add_i32(planet.land_tiles);
  buffer.add_i32(planet.land_explored);
  buffer.add_i32(planet.hill_tiles);
  buffer.add_i32(planet.hill_explored);
  buffer.add_byte(planet.probe_orbit_count);
  buffer.add_bool(planet.has_player_landed);
  for (const std::uint8_t level : planet.invention_levels) {
    buffer.add_byte(level);
  }
  buffer.add_byte(planet.current_invention);
  buffer.add_f32(planet.current_invention_points);
  buffer.add_byte(planet.research_level_percent);
  buffer.add_byte(planet.research_level_step);
  buffer.add_u32(planet.population);
  buffer.add_byte(static_cast<std::uint8_t>(planet.economy));
  buffer.add_u32(planet.money);
  buffer.add_byte(planet.owner_id);
  buffer.add_byte(planet.race_id);
  buffer.add_byte(static_cast<std::uint8_t>(planet.government));
  for (const PlanetGoodsEntry& goods : planet.goods) {
    buffer.add_i32(goods.count);
    buffer.add_f32(goods.price_state);
    buffer.add_i32(goods.purchase_price);
    buffer.add_i32(goods.base_sale_price);
    buffer.add_byte(goods.scarcity_ticks);
    buffer.add_byte(goods.surplus_ticks);
  }
  write_count(buffer, planet.ranger_relations.size(), "ranger relations");
  for (const std::uint8_t relation : planet.ranger_relations) {
    buffer.add_byte(relation);
  }
  write_count(buffer, planet.equipment_shop.size(), "equipment shop");
  for (const ShipInventoryItem& entry : planet.equipment_shop) {
    Item item = entry.item;
    item.item_type = entry.item_type;
    buffer.add_byte(static_cast<std::uint8_t>(entry.item_type));
    write_item(item, buffer);
  }
  write_count(buffer, planet.warriors.size(), "warriors");
  for (const PlanetWarrior& warrior : planet.warriors) {
    buffer.add_byte(warrior.type_id);
    write_ship(warrior.ship, buffer);
  }
  buffer.add_u16(planet.home_ranger_count);
  buffer.add_u16(planet.home_transport_count);
  for (const std::uint16_t word : planet.reserved_words) {
    buffer.add_u16(word);
  }
  buffer.add_u16(planet.graphic_radius);
  buffer.add_wide_string_z(planet.graph_name);
  buffer.add_u16(planet.rotation_timer_interval);
  buffer.add_i32(planet.surface_map_step);
  buffer.add_byte(planet.ring_kind);
  buffer.add_i32(planet.text_quest_id);
  write_count(buffer, planet.satellites.size(), "satellites");
  for (const PlanetSatellite& satellite : planet.satellites) {
    buffer.add_u32(satellite.id);
    buffer.add_wide_string_z(satellite.graph_key);
    buffer.add_buffer(satellite.state);
    buffer.add_f32(satellite.orbit_angle);
  }
  write_count(buffer, planet.surface_loot_entries.size(), "surface loot");
  for (const PlanetSurfaceLootEntry& entry : planet.surface_loot_entries) {
    buffer.add_byte(entry.grid_x);
    buffer.add_byte(entry.grid_y);
    buffer.add_byte(static_cast<std::uint8_t>(entry.terrain_kind));
    buffer.add_i32(entry.surface_tile_index);
    buffer.add_bool(entry.unavailable);
    Item item = entry.item;
    item.item_type = static_cast<ItemType>(entry.item_type);
    buffer.add_byte(entry.item_type);
    write_item(item, buffer);
  }
  buffer.add_bool(planet.no_landing);
  buffer.add_byte(static_cast<std::uint8_t>(
      (planet.no_automatic_ship_spawning ? 4u : 0u) +
      (planet.shop_update_mode & 3u) + (planet.no_random_events ? 8u : 0u)));
  buffer.add_bool(planet.is_main_pirate_planet);
  buffer.add_wide_string_z(planet.custom_faction);
}

} // namespace srhd::game::models
