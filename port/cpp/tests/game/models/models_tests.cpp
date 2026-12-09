#include "srhd/game/models/hull.hpp"
#include "srhd/game/models/item.hpp"
#include "srhd/game/models/model_error.hpp"
#include "srhd/game/models/planet.hpp"
#include "srhd/game/models/ship.hpp"
#include "srhd/game/save_load.hpp"
#include "srhd/resources/byte_buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace {

using namespace srhd::game::models;
using srhd::resources::ByteBuffer;

constexpr std::int32_t kVersion =
    static_cast<std::int32_t>(srhd::game::kCurrentSaveVersion);

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void expect_throw(const std::function<void()>& action,
                  const std::string& description) {
  try {
    action();
  } catch (const ModelFormatError&) {
    return;
  } catch (const std::exception& error) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (unexpected %s)\n", description.c_str(),
                 error.what());
    return;
  }
  ++failures;
  std::fprintf(stderr, "FAIL: %s (no exception)\n", description.c_str());
}

ByteBuffer truncated(const ByteBuffer& source, std::size_t size) {
  return ByteBuffer(source.bytes().data(), size);
}

Item sample_item(std::uint32_t id, ItemType type) {
  Item item;
  item.id = id;
  item.item_type = type;
  item.position_x = 12.5f;
  item.position_y = -3.25f;
  item.weight = 42;
  item.owner_id = OwnerId::kHuman;
  item.cost = 9876;
  item.destroy_flag = -7;
  item.name_override = u"Named \u0418\u0442\u0435\u043c";
  item.no_drop_flag = 3;
  return item;
}

void check_item_equal(const Item& left, const Item& right,
                      const std::string& label) {
  check(left.id == right.id, label + ": id");
  check(left.item_type == right.item_type, label + ": item_type");
  check(left.position_x == right.position_x, label + ": position_x");
  check(left.position_y == right.position_y, label + ": position_y");
  check(left.weight == right.weight, label + ": weight");
  check(left.owner_id == right.owner_id, label + ": owner_id");
  check(left.cost == right.cost, label + ": cost");
  check(left.destroy_flag == right.destroy_flag, label + ": destroy_flag");
  check(left.name_override == right.name_override, label + ": name_override");
  check(left.no_drop_flag == right.no_drop_flag, label + ": no_drop_flag");
}

Ship sample_ship(std::uint32_t id) {
  Ship ship;
  ship.id = id;
  ship.name = u"Ship";
  ship.type_name_override_key = u"Key";
  ship.type_id = 1;
  ship.owner_id = 2;
  ship.position_x = 1.5f;
  ship.position_y = -2.5f;
  ship.transit_origin_star_id = 11;
  ship.current_planet_id = 12;
  ship.docked_to_id = 13;
  ship.home_planet_id = 14;
  ship.cargo_goods[0] = {10, 100, 4, 40};
  ship.cargo_goods[7] = {7, 70, 2, 20};
  ship.money = 5000;
  ship.seed = 77;
  ship.random_state = 88;
  ship.creation_turn = 99;
  ship.portrait_face_id = -3;
  ship.pilot_race = 4;
  ship.inventory.push_back({ItemType::kHull, sample_item(101, ItemType::kHull)});
  ship.inventory.push_back(
      {ItemType::kWeapon1, sample_item(102, ItemType::kWeapon1)});
  ship.inventory.push_back(
      {ItemType::kFuelTanks, sample_item(103, ItemType::kFuelTanks)});
  ship.artefacts.push_back(
      {ItemType::kArtefact, sample_item(104, ItemType::kArtefact)});
  ship.guaranteed_death_drop_items.push_back(
      {ItemType::kFood, sample_item(105, ItemType::kFood)});
  return ship;
}

void check_ship_equal(const Ship& left, const Ship& right,
                      const std::string& label) {
  check(left.id == right.id, label + ": id");
  check(left.name == right.name, label + ": name");
  check(left.type_name_override_key == right.type_name_override_key,
        label + ": type_name_override_key");
  check(left.type_id == right.type_id, label + ": type_id");
  check(left.owner_id == right.owner_id, label + ": owner_id");
  check(left.position_x == right.position_x, label + ": position_x");
  check(left.position_y == right.position_y, label + ": position_y");
  check(left.transit_origin_star_id == right.transit_origin_star_id,
        label + ": transit_origin_star_id");
  check(left.current_planet_id == right.current_planet_id,
        label + ": current_planet_id");
  check(left.docked_to_id == right.docked_to_id, label + ": docked_to_id");
  check(left.home_planet_id == right.home_planet_id, label + ": home_planet_id");
  check(left.money == right.money, label + ": money");
  check(left.seed == right.seed, label + ": seed");
  check(left.random_state == right.random_state, label + ": random_state");
  check(left.creation_turn == right.creation_turn, label + ": creation_turn");
  check(left.portrait_face_id == right.portrait_face_id,
        label + ": portrait_face_id");
  check(left.pilot_race == right.pilot_race, label + ": pilot_race");
  for (std::size_t index = 0; index < left.cargo_goods.size(); ++index) {
    check(left.cargo_goods[index].count == right.cargo_goods[index].count,
          label + ": cargo count " + std::to_string(index));
    check(left.cargo_goods[index].total_cost ==
              right.cargo_goods[index].total_cost,
          label + ": cargo cost " + std::to_string(index));
    check(left.cargo_goods[index].purchased_count ==
              right.cargo_goods[index].purchased_count,
          label + ": cargo purchased " + std::to_string(index));
    check(left.cargo_goods[index].purchased_total_cost ==
              right.cargo_goods[index].purchased_total_cost,
          label + ": cargo purchased total " + std::to_string(index));
  }
  check(left.inventory.size() == right.inventory.size(),
        label + ": inventory size");
  check(left.artefacts.size() == right.artefacts.size(),
        label + ": artefacts size");
  check(left.guaranteed_death_drop_items.size() ==
            right.guaranteed_death_drop_items.size(),
        label + ": guaranteed drop size");
  for (std::size_t index = 0; index < left.inventory.size(); ++index) {
    check(left.inventory[index].item_type == right.inventory[index].item_type,
          label + ": inventory type " + std::to_string(index));
    check_item_equal(left.inventory[index].item, right.inventory[index].item,
                     label + ": inventory item " + std::to_string(index));
  }
}

Hull sample_hull() {
  Hull hull;
  hull.base = sample_item(201, ItemType::kHull);
  hull.hull_points = 1200;
  hull.tech_level = 7;
  hull.armor = -4;
  hull.hull_type = static_cast<std::uint8_t>(HullType::kWarrior);
  hull.hull_series = 5;
  hull.hull_series_crc = 0xDEADBEEF;
  hull.pirate_built = true;
  hull.capital_ship = 2;
  hull.impulse_shields_enabled = true;
  hull.interceptors_enabled = true;
  hull.energy = 300;
  hull.energy_max = 450;
  hull.interceptor_target_id = 314;
  hull.interceptor_targeting_strategy = 2;
  hull.interceptor_pass_count_override = 3;
  return hull;
}

void check_hull_equal(const Hull& left, const Hull& right,
                      const std::string& label) {
  check_item_equal(left.base, right.base, label + ": base");
  check(left.hull_points == right.hull_points, label + ": hull_points");
  check(left.tech_level == right.tech_level, label + ": tech_level");
  check(left.armor == right.armor, label + ": armor");
  check(left.hull_type == right.hull_type, label + ": hull_type");
  check(left.hull_series == right.hull_series, label + ": hull_series");
  check(left.hull_series_crc == right.hull_series_crc,
        label + ": hull_series_crc");
  check(left.pirate_built == right.pirate_built, label + ": pirate_built");
  check(left.capital_ship == right.capital_ship, label + ": capital_ship");
  check(left.impulse_shields_enabled == right.impulse_shields_enabled,
        label + ": impulse_shields_enabled");
  check(left.interceptors_enabled == right.interceptors_enabled,
        label + ": interceptors_enabled");
  check(left.energy == right.energy, label + ": energy");
  check(left.energy_max == right.energy_max, label + ": energy_max");
  check(left.interceptor_target_id == right.interceptor_target_id,
        label + ": interceptor_target_id");
  check(left.interceptor_targeting_strategy ==
            right.interceptor_targeting_strategy,
        label + ": interceptor_targeting_strategy");
  check(left.interceptor_pass_count_override ==
            right.interceptor_pass_count_override,
        label + ": interceptor_pass_count_override");
}

Planet sample_planet() {
  Planet planet;
  planet.id = 301;
  planet.generation_seed = -12345;
  planet.random_state = 67890;
  planet.name = u"Planet \u041F\u043B\u0430\u043D\u0435\u0442\u0430";
  planet.orbit_angle_degrees = 45.5f;
  planet.orbit_radius = 120.25f;
  planet.orbital_velocity = 0.75f;
  planet.reserved_save_value = -9;
  planet.radius = 80;
  planet.water_tiles = 100;
  planet.water_explored = 20;
  planet.land_tiles = 90;
  planet.land_explored = 30;
  planet.hill_tiles = 50;
  planet.hill_explored = 10;
  planet.probe_orbit_count = 4;
  planet.has_player_landed = true;
  planet.invention_levels[0] = 3;
  planet.invention_levels[7] = 5;
  planet.invention_levels[19] = 8;
  planet.current_invention = 7;
  planet.current_invention_points = 42.5f;
  planet.research_level_percent = 75;
  planet.research_level_step = 2;
  planet.population = 1234567;
  planet.economy = PlanetEconomy::kIndustrial;
  planet.money = 555555;
  planet.owner_id = 6;
  planet.race_id = 2;
  planet.government = PlanetGovernment::kDemocracy;
  planet.goods[0] = {100, 1.5f, 20, 18, 2, 3};
  planet.goods[7] = {7, -2.25f, 40, 35, 1, 0};
  planet.ranger_relations = {1, 2, 3, 99};
  planet.equipment_shop.push_back(
      {ItemType::kHull, sample_item(401, ItemType::kHull)});
  planet.equipment_shop.push_back(
      {ItemType::kWeapon3, sample_item(402, ItemType::kWeapon3)});
  PlanetWarrior warrior;
  warrior.type_id = 1;
  warrior.ship = sample_ship(403);
  planet.warriors.push_back(warrior);
  planet.home_ranger_count = 6;
  planet.home_transport_count = 7;
  planet.reserved_words = {0, 11, 0};
  planet.graphic_radius = 64;
  planet.graph_name = u"PlanetGraph";
  planet.rotation_timer_interval = 1234;
  planet.surface_map_step = 56;
  planet.ring_kind = 2;
  planet.text_quest_id = -1;
  PlanetSatellite satellite;
  satellite.id = 501;
  satellite.graph_key = u"SatelliteGraph";
  satellite.state.add_u32(0x11223344);
  satellite.state.add_byte(0x99);
  satellite.orbit_angle = 33.5f;
  planet.satellites.push_back(satellite);
  PlanetSurfaceLootEntry loot;
  loot.grid_x = 13;
  loot.grid_y = 6;
  loot.terrain_kind = PlanetTerrainKind::kHill;
  loot.surface_tile_index = 17;
  loot.unavailable = true;
  loot.item_type = static_cast<std::uint8_t>(ItemType::kArtefact);
  loot.item = sample_item(601, ItemType::kArtefact);
  planet.surface_loot_entries.push_back(loot);
  planet.no_landing = true;
  planet.shop_update_mode = 2;
  planet.no_automatic_ship_spawning = true;
  planet.no_random_events = false;
  planet.is_main_pirate_planet = true;
  planet.custom_faction = u"CustomFaction";
  return planet;
}

void check_planet_equal(const Planet& left, const Planet& right,
                        const std::string& label) {
  check(left.id == right.id, label + ": id");
  check(left.generation_seed == right.generation_seed,
        label + ": generation_seed");
  check(left.random_state == right.random_state, label + ": random_state");
  check(left.name == right.name, label + ": name");
  check(left.orbit_angle_degrees == right.orbit_angle_degrees,
        label + ": orbit_angle_degrees");
  check(left.orbit_radius == right.orbit_radius, label + ": orbit_radius");
  check(left.orbital_velocity == right.orbital_velocity,
        label + ": orbital_velocity");
  check(left.reserved_save_value == right.reserved_save_value,
        label + ": reserved_save_value");
  check(left.radius == right.radius, label + ": radius");
  check(left.water_tiles == right.water_tiles, label + ": water_tiles");
  check(left.water_explored == right.water_explored,
        label + ": water_explored");
  check(left.land_tiles == right.land_tiles, label + ": land_tiles");
  check(left.land_explored == right.land_explored, label + ": land_explored");
  check(left.hill_tiles == right.hill_tiles, label + ": hill_tiles");
  check(left.hill_explored == right.hill_explored, label + ": hill_explored");
  check(left.probe_orbit_count == right.probe_orbit_count,
        label + ": probe_orbit_count");
  check(left.has_player_landed == right.has_player_landed,
        label + ": has_player_landed");
  check(left.invention_levels == right.invention_levels,
        label + ": invention_levels");
  check(left.current_invention == right.current_invention,
        label + ": current_invention");
  check(left.current_invention_points == right.current_invention_points,
        label + ": current_invention_points");
  check(left.research_level_percent == right.research_level_percent,
        label + ": research_level_percent");
  check(left.research_level_step == right.research_level_step,
        label + ": research_level_step");
  check(left.population == right.population, label + ": population");
  check(left.economy == right.economy, label + ": economy");
  check(left.money == right.money, label + ": money");
  check(left.owner_id == right.owner_id, label + ": owner_id");
  check(left.race_id == right.race_id, label + ": race_id");
  check(left.government == right.government, label + ": government");
  for (std::size_t index = 0; index < left.goods.size(); ++index) {
    check(left.goods[index].count == right.goods[index].count,
          label + ": goods count " + std::to_string(index));
    check(left.goods[index].price_state == right.goods[index].price_state,
          label + ": goods price " + std::to_string(index));
    check(left.goods[index].purchase_price == right.goods[index].purchase_price,
          label + ": goods purchase " + std::to_string(index));
    check(left.goods[index].base_sale_price ==
              right.goods[index].base_sale_price,
          label + ": goods base " + std::to_string(index));
    check(left.goods[index].scarcity_ticks == right.goods[index].scarcity_ticks,
          label + ": goods scarcity " + std::to_string(index));
    check(left.goods[index].surplus_ticks == right.goods[index].surplus_ticks,
          label + ": goods surplus " + std::to_string(index));
  }
  check(left.ranger_relations == right.ranger_relations,
        label + ": ranger_relations");
  check(left.equipment_shop.size() == right.equipment_shop.size(),
        label + ": equipment_shop size");
  for (std::size_t index = 0; index < left.equipment_shop.size(); ++index) {
    check(left.equipment_shop[index].item_type ==
              right.equipment_shop[index].item_type,
          label + ": shop type " + std::to_string(index));
    check_item_equal(left.equipment_shop[index].item,
                     right.equipment_shop[index].item,
                     label + ": shop item " + std::to_string(index));
  }
  check(left.warriors.size() == right.warriors.size(), label + ": warriors");
  for (std::size_t index = 0; index < left.warriors.size(); ++index) {
    check(left.warriors[index].type_id == right.warriors[index].type_id,
          label + ": warrior type " + std::to_string(index));
    check_ship_equal(left.warriors[index].ship, right.warriors[index].ship,
                     label + ": warrior " + std::to_string(index));
  }
  check(left.home_ranger_count == right.home_ranger_count,
        label + ": home_ranger_count");
  check(left.home_transport_count == right.home_transport_count,
        label + ": home_transport_count");
  check(left.reserved_words == right.reserved_words,
        label + ": reserved_words");
  check(left.graphic_radius == right.graphic_radius,
        label + ": graphic_radius");
  check(left.graph_name == right.graph_name, label + ": graph_name");
  check(left.rotation_timer_interval == right.rotation_timer_interval,
        label + ": rotation_timer_interval");
  check(left.surface_map_step == right.surface_map_step,
        label + ": surface_map_step");
  check(left.ring_kind == right.ring_kind, label + ": ring_kind");
  check(left.text_quest_id == right.text_quest_id, label + ": text_quest_id");
  check(left.satellites.size() == right.satellites.size(),
        label + ": satellites size");
  for (std::size_t index = 0; index < left.satellites.size(); ++index) {
    check(left.satellites[index].id == right.satellites[index].id,
          label + ": satellite id " + std::to_string(index));
    check(left.satellites[index].graph_key == right.satellites[index].graph_key,
          label + ": satellite key " + std::to_string(index));
    check(left.satellites[index].state.bytes() ==
              right.satellites[index].state.bytes(),
          label + ": satellite state " + std::to_string(index));
    check(left.satellites[index].orbit_angle ==
              right.satellites[index].orbit_angle,
          label + ": satellite angle " + std::to_string(index));
  }
  check(left.surface_loot_entries.size() == right.surface_loot_entries.size(),
        label + ": surface loot size");
  for (std::size_t index = 0; index < left.surface_loot_entries.size();
       ++index) {
    const auto& a = left.surface_loot_entries[index];
    const auto& b = right.surface_loot_entries[index];
    check(a.grid_x == b.grid_x && a.grid_y == b.grid_y &&
              a.terrain_kind == b.terrain_kind &&
              a.surface_tile_index == b.surface_tile_index &&
              a.unavailable == b.unavailable && a.item_type == b.item_type,
          label + ": loot metadata " + std::to_string(index));
    check_item_equal(a.item, b.item,
                     label + ": loot item " + std::to_string(index));
  }
  check(left.no_landing == right.no_landing, label + ": no_landing");
  check(left.shop_update_mode == right.shop_update_mode,
        label + ": shop_update_mode");
  check(left.no_automatic_ship_spawning == right.no_automatic_ship_spawning,
        label + ": no_automatic_ship_spawning");
  check(left.no_random_events == right.no_random_events,
        label + ": no_random_events");
  check(left.is_main_pirate_planet == right.is_main_pirate_planet,
        label + ": is_main_pirate_planet");
  check(left.custom_faction == right.custom_faction,
        label + ": custom_faction");
}

void test_item() {
  const Item item = sample_item(1, ItemType::kArtefact);
  ByteBuffer buffer;
  write_item(item, buffer);
  check(buffer.size() ==
            4 + 1 + 4 + 4 + 4 + 1 + 4 + 4 + 1 +
                2 * (item.name_override.size() + 1) + 1,
        "item serialized size");
  buffer.set_position(0);
  check_item_equal(item, read_item(buffer, kVersion), "item round-trip");

  ByteBuffer rewritten;
  buffer.set_position(0);
  write_item(read_item(buffer, kVersion), rewritten);
  buffer.set_position(0);
  check(buffer.bytes() == rewritten.bytes(), "item byte-identical rewrite");

  Item unnamed = item;
  unnamed.name_override.clear();
  ByteBuffer unnamed_buffer;
  write_item(unnamed, unnamed_buffer);
  unnamed_buffer.set_position(0);
  check(read_item(unnamed_buffer, kVersion).name_override.empty(),
        "item without name override");

  ByteBuffer legacy;
  legacy.add_u32(7);
  legacy.add_byte(static_cast<std::uint8_t>(ItemType::kArtefactHull) - 1);
  legacy.add_f32(0.0f);
  legacy.add_f32(0.0f);
  legacy.add_i32(0);
  legacy.add_byte(0);
  legacy.add_u32(0);
  legacy.add_i32(0);
  legacy.add_bool(false);
  legacy.add_byte(0);
  legacy.set_position(0);
  check(read_item(legacy, 163).item_type == ItemType::kArtefactHull,
        "item type migration before version 164");
  legacy.set_position(0);
  check(read_item(legacy, kVersion).item_type == ItemType::kArtefact2,
        "item type is unchanged for current version");

  expect_throw(
      [&] {
        ByteBuffer bad = truncated(buffer, 5);
        read_item(bad, kVersion);
      },
      "item rejects truncated id/type");

  ByteBuffer dangling_name;
  write_item(unnamed, dangling_name);
  dangling_name.set_size(27);
  dangling_name.mutable_data()[26] = 1;
  expect_throw([&] { read_item(dangling_name, kVersion); },
               "item rejects missing name override");
  expect_throw([&] { read_item(buffer, 43); },
               "item rejects unsupported old version");
  expect_throw([&] { read_item(buffer, 168); },
               "item rejects unsupported future version");
}

void test_hull() {
  const Hull hull = sample_hull();
  ByteBuffer buffer;
  write_hull(hull, buffer);
  buffer.set_position(0);
  check_hull_equal(hull, read_hull(buffer, kVersion), "hull round-trip");
  ByteBuffer rewritten;
  buffer.set_position(0);
  write_hull(read_hull(buffer, kVersion), rewritten);
  buffer.set_position(0);
  check(buffer.bytes() == rewritten.bytes(), "hull byte-identical rewrite");

  Hull no_interceptors = hull;
  no_interceptors.interceptors_enabled = false;
  ByteBuffer no_interceptor_buffer;
  write_hull(no_interceptors, no_interceptor_buffer);
  no_interceptor_buffer.set_position(0);
  const Hull no_interceptors_read = read_hull(no_interceptor_buffer, kVersion);
  check(no_interceptors_read.interceptor_target_id == 0,
        "hull omits interceptor block when disabled");

  Hull no_series = hull;
  no_series.hull_series = -1;
  ByteBuffer no_series_buffer;
  write_hull(no_series, no_series_buffer);
  no_series_buffer.set_position(0);
  check(read_hull(no_series_buffer, kVersion).hull_series == -1,
        "hull series -1 omits crc");

  ByteBuffer legacy;
  write_item(hull.base, legacy);
  legacy.add_i32(hull.hull_points);
  legacy.add_byte(hull.tech_level);
  legacy.add_byte(static_cast<std::uint8_t>(hull.armor));
  legacy.add_byte(6);
  legacy.add_byte(7);
  legacy.add_byte(1);
  legacy.add_byte(hull.capital_ship);
  legacy.add_bool(false);
  legacy.add_byte(1);
  legacy.add_i32(10);
  legacy.add_i32(20);
  legacy.add_u32(999);
  legacy.add_byte(hull.interceptor_targeting_strategy);
  legacy.add_byte(hull.interceptor_pass_count_override);
  legacy.set_position(0);
  const Hull legacy_hull = read_hull(legacy, 89);
  check(legacy_hull.hull_points == hull.hull_points, "legacy hull points");
  check(legacy_hull.hull_series == 7, "legacy hull series");
  check(legacy_hull.hull_type == static_cast<std::uint8_t>(HullType::kKling),
        "legacy hull type conversion");
  check(legacy_hull.hull_series_crc == 0, "legacy hull has no series crc");

  expect_throw(
      [&] {
        ByteBuffer bad = truncated(buffer, 10);
        read_hull(bad, kVersion);
      },
      "hull rejects truncated base item");
  expect_throw([&] { read_hull(buffer, 43); },
               "hull rejects unsupported version");
}

void test_ship() {
  const Ship ship = sample_ship(501);
  ByteBuffer buffer;
  write_ship(ship, buffer);
  buffer.set_position(0);
  check_ship_equal(ship, read_ship(buffer, kVersion), "ship round-trip");
  ByteBuffer rewritten;
  buffer.set_position(0);
  write_ship(read_ship(buffer, kVersion), rewritten);
  buffer.set_position(0);
  check(buffer.bytes() == rewritten.bytes(), "ship byte-identical rewrite");

  check(!equipment_cache_slot(ItemType::kFood).has_value(),
        "equipment cache skips goods");
  check(equipment_cache_slot(ItemType::kHull) == 0,
        "equipment cache maps hull to slot 0");
  check(equipment_cache_slot(ItemType::kDefGenerator) == 7,
        "equipment cache maps defgenerator to slot 7");
  const EquipmentCache cache = build_equipment_cache(ship);
  check(cache.item_ids[0].has_value() && *cache.item_ids[0] == 101,
        "equipment cache captures hull id");
  check(cache.item_ids[1].has_value() && *cache.item_ids[1] == 103,
        "equipment cache captures fuel tanks id");
  check(!cache.item_ids[7].has_value(), "equipment cache leaves empty slots");

  ByteBuffer legacy;
  legacy.add_u32(701);
  legacy.add_wide_string_z(u"OldShip");
  legacy.add_byte(1);
  legacy.add_byte(2);
  legacy.add_f32(0.0f);
  legacy.add_f32(0.0f);
  for (int index = 0; index < 4; ++index) {
    legacy.add_u32(0);
  }
  for (int index = 0; index < 8; ++index) {
    legacy.add_u32(0);
    legacy.add_u32(0);
    legacy.add_u32(0);
    legacy.add_u32(0);
  }
  legacy.add_u32(100);
  legacy.add_u32(200);
  legacy.add_u32(300);
  legacy.add_u32(400);
  legacy.add_i32(3);
  for (int index = 0; index < 3; ++index) {
    legacy.add_u16(0);
  }
  legacy.set_position(0);
  const Ship legacy_read = read_ship(legacy, 96);
  check(legacy_read.type_name_override_key.empty(),
        "ship omits type name key before version 97");
  check(legacy_read.pilot_race == 2,
        "ship derives pilot race from owner before version 125");

  expect_throw(
      [&] {
        ByteBuffer bad = truncated(buffer, 8);
        read_ship(bad, kVersion);
      },
      "ship rejects truncated header");
  expect_throw([&] { read_ship(buffer, 43); },
               "ship rejects unsupported version");
  ByteBuffer huge_count;
  write_ship(ship, huge_count);
  huge_count.mutable_data()[huge_count.size() - 6 + 1] = 0x27;
  expect_throw([&] { read_ship(huge_count, kVersion); },
               "ship rejects item count above 10000");
}

void test_planet() {
  const Planet planet = sample_planet();
  ByteBuffer buffer;
  write_planet(planet, buffer);
  buffer.set_position(0);
  check_planet_equal(planet, read_planet(buffer, kVersion),
                     "planet round-trip");
  ByteBuffer rewritten;
  buffer.set_position(0);
  write_planet(read_planet(buffer, kVersion), rewritten);
  buffer.set_position(0);
  check(buffer.bytes() == rewritten.bytes(), "planet byte-identical rewrite");

  Planet empty;
  empty.name = u"Empty";
  ByteBuffer empty_buffer;
  write_planet(empty, empty_buffer);
  empty_buffer.set_position(0);
  const Planet empty_read = read_planet(empty_buffer, kVersion);
  check(empty_read.satellites.empty() && empty_read.warriors.empty() &&
            empty_read.equipment_shop.empty() &&
            empty_read.surface_loot_entries.empty(),
        "planet with empty lists");

  ByteBuffer legacy;
  legacy.add_u32(42);
  legacy.add_i32(-1);
  legacy.add_u32(9);
  legacy.add_wide_string_z(u"Legacy");
  legacy.add_f32(0.0f);
  legacy.add_f32(1.0f);
  legacy.add_f32(0.5f);
  for (int index = 0; index < 8; ++index) {
    legacy.add_i32(index);
  }
  legacy.add_byte(1);
  for (std::size_t track = 0; track < kInventionTrackCount; ++track) {
    legacy.add_byte(0);
    legacy.add_byte(track < 8 ? static_cast<std::uint8_t>(track + 4) : 3);
  }
  legacy.add_byte(15);
  legacy.add_f32(1.0f);
  legacy.add_byte(50);
  legacy.add_byte(1);
  legacy.add_u32(1000);
  legacy.add_byte(1);
  legacy.add_u32(2000);
  legacy.add_byte(6);
  legacy.add_byte(1);
  legacy.add_byte(3);
  legacy.add_byte(0);
  for (std::size_t good = 0; good < kPlanetGoodsCount; ++good) {
    legacy.add_i32(static_cast<std::int32_t>(good));
    legacy.add_f32(1.0f);
    legacy.add_i32(2);
    legacy.add_i32(3);
    legacy.add_byte(1);
    legacy.add_byte(2);
  }
  legacy.add_u16(0);
  legacy.add_u16(0);
  legacy.add_u16(0);
  legacy.add_u16(1);
  legacy.add_u16(2);
  for (int index = 0; index < 4; ++index) {
    legacy.add_u16(0);
  }
  legacy.add_u16(60);
  legacy.add_wide_string_z(u"LegacyGraph");
  legacy.add_u16(7);
  legacy.add_i32(2);
  legacy.add_byte(1);
  legacy.add_i32(-1);
  legacy.add_u16(0);
  legacy.add_u16(0);
  legacy.add_byte(0);
  legacy.add_byte(0);
  legacy.add_byte(0);
  legacy.set_position(0);
  const Planet legacy_planet = read_planet(legacy, 90);
  check(!legacy_planet.has_player_landed,
        "planet omits has_player_landed before version 99");
  check(legacy_planet.invention_levels[8] == 5,
        "planet doubles invention levels after track 7 before version 91");
  check(legacy_planet.invention_levels[0] == 4,
        "planet keeps main invention level before version 91");
  check(legacy_planet.current_invention == 7,
        "planet halves current invention before version 91");
  check(legacy_planet.legacy_reserved_word == 0,
        "planet reads extra reserved word before version 144");
  check(legacy_planet.shop_update_mode == 0 && legacy_planet.custom_faction.empty(),
        "planet omits shop flags and custom faction in old versions");

  expect_throw(
      [&] {
        ByteBuffer bad = truncated(buffer, 12);
        read_planet(bad, kVersion);
      },
      "planet rejects truncated header");
  expect_throw([&] { read_planet(buffer, 43); },
               "planet rejects unsupported version");
  ByteBuffer huge_count;
  write_planet(empty, huge_count);
  huge_count.mutable_data()[huge_count.size() - 8] = 0x27;
  expect_throw([&] { read_planet(huge_count, kVersion); },
               "planet rejects satellite count above 10000");
  ByteBuffer bad_state;
  write_planet(planet, bad_state);
  bad_state.mutable_data()[bad_state.size() - 1] ^= 0xFF;
  expect_throw([&] { read_planet(bad_state, kVersion); },
               "planet rejects damaged trailing data");
  ByteBuffer dangling_name;
  write_planet(empty, dangling_name);
  dangling_name.set_size(dangling_name.size() - 1);
  expect_throw([&] { read_planet(dangling_name, kVersion); },
               "planet rejects missing custom faction terminator");
}

} // namespace

int main() {
  test_item();
  test_hull();
  test_ship();
  test_planet();
  if (failures != 0) {
    std::fprintf(stderr, "%d model test(s) failed\n", failures);
    return 1;
  }
  std::printf("all model tests passed\n");
  return 0;
}
