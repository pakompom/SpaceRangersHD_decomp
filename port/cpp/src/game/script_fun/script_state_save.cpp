// D8d: the script-facing state of the galaxy travels with the save.
//
// The blob is a private format: a version word, the scalar fields, the
// object handle table, the collections (ships, planets, stars, holes,
// constellations, places, item objects, script items), the queues and the
// small records.  Everything is little-endian; strings are u32-length
// prefixed UTF-8; optional handles keep their zero = nil convention.

#include "srhd/game/script_fun/script_state_save.hpp"

#include "srhd/core/byte_reader.hpp"
#include "srhd/game/save_load.hpp"
#include "srhd/resources/byte_buffer.hpp"
#include "srhd/script/value.hpp"

#include <map>
#include <memory>
#include <stdexcept>

namespace srhd::game::script_fun {
namespace {

using srhd::resources::ByteBuffer;

constexpr std::uint32_t kStateSaveVersion = 1;

[[noreturn]] void corrupt(const char* message) {
  throw srhd::game::SaveFormatError(message);
}

void write_u16str(ByteBuffer& out, const std::u16string& text) {
  out.add_u32(static_cast<std::uint32_t>(text.size()));
  for (const char16_t character : text) {
    out.add_u16(static_cast<std::uint16_t>(character));
  }
}

std::u16string read_u16str(ByteBuffer& in) {
  const std::uint32_t length = in.get_u32();
  if (length > in.size() - in.position()) {
    corrupt("script state: string length is outside the payload");
  }
  std::u16string text;
  text.reserve(length);
  for (std::uint32_t index = 0; index < length; ++index) {
    text.push_back(static_cast<char16_t>(in.get_u16()));
  }
  return text;
}

void write_string_value(ByteBuffer& out, const std::string& text) {
  out.add_u32(static_cast<std::uint32_t>(text.size()));
  for (const char character : text) {
    out.add_byte(static_cast<std::uint8_t>(character));
  }
}

void write_value(ByteBuffer& out, const srhd::script::Value& value) {
  out.add_u32(static_cast<std::uint32_t>(value.kind()));
  switch (value.kind()) {
    case srhd::script::ValueKind::Empty:
      break;
    case srhd::script::ValueKind::Int:
      out.add_i32(value.as_int());
      break;
    case srhd::script::ValueKind::Dword:
      out.add_u32(value.as_dword());
      break;
    case srhd::script::ValueKind::Float:
      out.add_f64(value.as_float());
      break;
    case srhd::script::ValueKind::String:
      write_string_value(out, value.as_string());
      break;
    case srhd::script::ValueKind::Array: {
      const auto array = value.as_array();
      const auto& items = array->items;
      out.add_u32(static_cast<std::uint32_t>(items.size()));
      for (const srhd::script::Value& item : items) {
        write_value(out, item);
      }
      out.add_u32(static_cast<std::uint32_t>(array->named.size()));
      for (const auto& [name, item] : array->named) {
        write_string_value(out, name);
        write_value(out, item);
      }
      break;
    }
  }
}

std::string read_string_value(ByteBuffer& in) {
  const std::uint32_t length = in.get_u32();
  if (length > in.size() - in.position()) {
    corrupt("script state: string length is outside the payload");
  }
  std::string text;
  text.resize(length);
  in.read_bytes(text.data(), text.size());
  return text;
}

srhd::script::Value read_value(ByteBuffer& in) {
  const auto kind = static_cast<srhd::script::ValueKind>(in.get_u32());
  switch (kind) {
    case srhd::script::ValueKind::Empty:
      return srhd::script::Value::empty();
    case srhd::script::ValueKind::Int:
      return srhd::script::Value::from_int(in.get_i32());
    case srhd::script::ValueKind::Dword:
      return srhd::script::Value::from_dword(in.get_u32());
    case srhd::script::ValueKind::Float:
      return srhd::script::Value::from_float(in.get_f64());
    case srhd::script::ValueKind::String:
      return srhd::script::Value::from_string(read_string_value(in));
    case srhd::script::ValueKind::Array: {
      auto array = std::make_shared<srhd::script::ArrayData>();
      const auto item_count = in.get_u32();
      array->items.reserve(item_count);
      for (std::uint32_t index = 0; index < item_count; ++index) {
        array->items.push_back(read_value(in));
      }
      const auto named_count = in.get_u32();
      for (std::uint32_t index = 0; index < named_count; ++index) {
        std::string name = read_string_value(in);
        array->named[std::move(name)] = read_value(in);
      }
      return srhd::script::Value::from_array(std::move(array));
    }
  }
  corrupt("script state: unknown value kind");
}

void write_scope(ByteBuffer& out,
                 const std::map<std::string, srhd::script::Value>& scope) {
  out.add_u32(static_cast<std::uint32_t>(scope.size()));
  for (const auto& [name, value] : scope) {
    write_string_value(out, name);
    write_value(out, value);
  }
}

std::map<std::string, srhd::script::Value> read_scope(ByteBuffer& in) {
  std::map<std::string, srhd::script::Value> scope;
  const auto count = in.get_u32();
  for (std::uint32_t index = 0; index < count; ++index) {
    std::string name = read_string_value(in);
    scope[std::move(name)] = read_value(in);
  }
  return scope;
}

void write_goods_slot(ByteBuffer& out, const PlanetGoodsSlot& slot) {
  out.add_i32(slot.count);
  out.add_f32(slot.price_state);
  out.add_i32(slot.purchase_price);
  out.add_i32(slot.base_sale_price);
  out.add_byte(slot.scarcity_ticks);
  out.add_byte(slot.surplus_ticks);
}

PlanetGoodsSlot read_goods_slot(ByteBuffer& in) {
  PlanetGoodsSlot slot;
  slot.count = in.get_i32();
  slot.price_state = in.get_f32();
  slot.purchase_price = in.get_i32();
  slot.base_sale_price = in.get_i32();
  slot.scarcity_ticks = in.get_byte();
  slot.surplus_ticks = in.get_byte();
  return slot;
}

void write_cargo_slot(ByteBuffer& out, const CargoGoodsSlot& slot) {
  out.add_i32(slot.count);
  out.add_i32(slot.total_cost);
  out.add_i32(slot.purchased_count);
  out.add_i32(slot.purchased_total_cost);
}

CargoGoodsSlot read_cargo_slot(ByteBuffer& in) {
  CargoGoodsSlot slot;
  slot.count = in.get_i32();
  slot.total_cost = in.get_i32();
  slot.purchased_count = in.get_i32();
  slot.purchased_total_cost = in.get_i32();
  return slot;
}

void write_ship(ByteBuffer& out, const ShipInfo& ship) {
  out.add_u32(ship.id);
  write_u16str(out, ship.name);
  out.add_i32(ship.group);
  out.add_i32(ship.money);
  out.add_i32(ship.wealth);
  for (const std::int32_t count : ship.reward_counts) {
    out.add_i32(count);
  }
  out.add_u32(static_cast<std::uint32_t>(ship.award_ids.size()));
  for (const std::int32_t award : ship.award_ids) {
    out.add_i32(award);
  }
  out.add_u32(static_cast<std::uint32_t>(ship.custom_ship_infos.size()));
  for (const ShipInfo::CustomShipInfo& info : ship.custom_ship_infos) {
    out.add_i32(info.type);
    out.add_u32(static_cast<std::uint32_t>(info.data.size()));
    for (const std::int32_t value : info.data) {
      out.add_i32(value);
    }
  }
  out.add_i32(ship.star);
  out.add_i32(ship.planet);
  out.add_byte(ship.in_space ? 1 : 0);
  out.add_byte(ship.destroyed ? 1 : 0);
  write_u16str(out, ship.type_name);
  out.add_u32(static_cast<std::uint32_t>(ship.cargo.size()));
  for (const std::u16string& entry : ship.cargo) {
    write_u16str(out, entry);
  }
  out.add_i32(ship.fuel);
  out.add_i32(ship.fuel_capacity);
  out.add_i32(ship.hull_points);
  out.add_i32(ship.hull_weight);
  for (const int count : ship.slot_counts) {
    out.add_i32(count);
  }
  out.add_i32(ship.landing_target);
  out.add_byte(ship.landing_absolute ? 1 : 0);
  out.add_i32(ship.order);
  out.add_u32(ship.order_target);
  out.add_u32(ship.order_data);
  out.add_f32(ship.order_destination_x);
  out.add_f32(ship.order_destination_y);
  out.add_byte(ship.order_absolute ? 1 : 0);
  for (const CargoGoodsSlot& slot : ship.cargo_goods) {
    write_cargo_slot(out, slot);
  }
  for (const PlanetGoodsSlot& slot : ship.shop_goods) {
    write_goods_slot(out, slot);
  }
  out.add_u32(ship.type_id);
  out.add_u32(ship.docked_to);
  out.add_u32(ship.random_state);
  out.add_i32(ship.targeting_restriction);
  out.add_byte(ship.is_ruins ? 1 : 0);
  out.add_byte(ship.modernization_sponsor ? 1 : 0);
  out.add_u32(static_cast<std::uint32_t>(ship.program_counts.size()));
  for (const std::int32_t count : ship.program_counts) {
    out.add_i32(count);
  }
  out.add_byte(ship.in_hyperspace ? 1 : 0);
  out.add_byte(ship.in_script ? 1 : 0);
  out.add_i32(ship.absolute_script_order);
  out.add_u32(ship.partner);
  out.add_u32(ship.truce_ship);
  out.add_i32(ship.partnership_days);
  out.add_i32(ship.pirate_rank);
  out.add_u32(static_cast<std::uint32_t>(ship.ranger_relations.size()));
  for (const std::int32_t relation : ship.ranger_relations) {
    out.add_i32(relation);
  }
  out.add_i32(ship.rank);
  out.add_i32(ship.rank_points);
  out.add_u32(ship.pirate_rank_points);
  out.add_i32(ship.pirate_type);
  out.add_i32(ship.transport_type);
  out.add_i32(ship.warrior_type);
  out.add_i32(ship.prison_term_remaining);
  for (const std::uint8_t skill : ship.base_skills) {
    out.add_byte(skill);
  }
  for (const std::uint8_t status : ship.career_status) {
    out.add_byte(status);
  }
  out.add_i32(ship.total_ship_kill_count);
  out.add_i32(ship.pirate_kill_count);
  out.add_i32(ship.dominator_kill_count);
  out.add_i32(ship.liberated_system_count);
  out.add_i32(ship.civilian_kill_count);
  out.add_i32(ship.military_kill_count);
  out.add_i32(ship.ranger_kill_count);
  out.add_i32(ship.trade_loss_balance);
  out.add_i32(ship.contraband_profit);
  out.add_i32(ship.creation_turn);
  out.add_u32(ship.home_planet);
  out.add_i32(ship.base_nodes);
  out.add_i32(ship.portrait_face_id);
  out.add_byte(ship.afterburner_active ? 1 : 0);
  out.add_i32(ship.kling_kind);
  out.add_i32(ship.dominator_series);
  for (const std::int32_t kills : ship.current_system_kills) {
    out.add_i32(kills);
  }
  write_u16str(out, ship.script_state_name);
  write_u16str(out, ship.graph_name);
  out.add_byte(ship.script_chameleon ? 1 : 0);
  out.add_u32(ship.enemy_ship);
  out.add_u32(ship.owner);
  out.add_i32(ship.speed);
  out.add_i32(ship.x);
  out.add_i32(ship.y);
  out.add_u32(ship.galaxy_id);
  out.add_byte(ship.destroy_queued ? 1 : 0);
  out.add_i32(ship.jump_range);
  out.add_i32(ship.free_experience);
  out.add_f64(ship.movement_direction);
  out.add_byte(ship.no_landing ? 1 : 0);
  out.add_u32(static_cast<std::uint32_t>(ship.inventory.size()));
  for (const std::uint32_t handle : ship.inventory) {
    out.add_u32(handle);
  }
}

ShipInfo read_ship(ByteBuffer& in) {
  ShipInfo ship;
  ship.id = in.get_u32();
  ship.name = read_u16str(in);
  ship.group = in.get_i32();
  ship.money = in.get_i32();
  ship.wealth = in.get_i32();
  for (std::int32_t& count : ship.reward_counts) {
    count = in.get_i32();
  }
  const auto award_count = in.get_u32();
  ship.award_ids.resize(award_count);
  for (std::int32_t& award : ship.award_ids) {
    award = in.get_i32();
  }
  const auto info_count = in.get_u32();
  ship.custom_ship_infos.resize(info_count);
  for (ShipInfo::CustomShipInfo& info : ship.custom_ship_infos) {
    info.type = in.get_i32();
    const auto data_count = in.get_u32();
    info.data.resize(data_count);
    for (std::int32_t& value : info.data) {
      value = in.get_i32();
    }
  }
  ship.star = in.get_i32();
  ship.planet = in.get_i32();
  ship.in_space = in.get_bool();
  ship.destroyed = in.get_bool();
  ship.type_name = read_u16str(in);
  const auto cargo_count = in.get_u32();
  ship.cargo.resize(cargo_count);
  for (std::u16string& entry : ship.cargo) {
    entry = read_u16str(in);
  }
  ship.fuel = in.get_i32();
  ship.fuel_capacity = in.get_i32();
  ship.hull_points = in.get_i32();
  ship.hull_weight = in.get_i32();
  for (int& count : ship.slot_counts) {
    count = in.get_i32();
  }
  ship.landing_target = in.get_i32();
  ship.landing_absolute = in.get_bool();
  ship.order = in.get_i32();
  ship.order_target = in.get_u32();
  ship.order_data = in.get_u32();
  ship.order_destination_x = in.get_f32();
  ship.order_destination_y = in.get_f32();
  ship.order_absolute = in.get_bool();
  for (CargoGoodsSlot& slot : ship.cargo_goods) {
    slot = read_cargo_slot(in);
  }
  for (PlanetGoodsSlot& slot : ship.shop_goods) {
    slot = read_goods_slot(in);
  }
  ship.type_id = in.get_u32();
  ship.docked_to = in.get_u32();
  ship.random_state = in.get_u32();
  ship.targeting_restriction = in.get_i32();
  ship.is_ruins = in.get_bool();
  ship.modernization_sponsor = in.get_bool();
  const auto program_count = in.get_u32();
  ship.program_counts.resize(program_count);
  for (std::int32_t& count : ship.program_counts) {
    count = in.get_i32();
  }
  ship.in_hyperspace = in.get_bool();
  ship.in_script = in.get_bool();
  ship.absolute_script_order = in.get_i32();
  ship.partner = in.get_u32();
  ship.truce_ship = in.get_u32();
  ship.partnership_days = in.get_i32();
  ship.pirate_rank = in.get_i32();
  const auto relation_count = in.get_u32();
  ship.ranger_relations.resize(relation_count);
  for (std::int32_t& relation : ship.ranger_relations) {
    relation = in.get_i32();
  }
  ship.rank = in.get_i32();
  ship.rank_points = in.get_i32();
  ship.pirate_rank_points = in.get_u32();
  ship.pirate_type = in.get_i32();
  ship.transport_type = in.get_i32();
  ship.warrior_type = in.get_i32();
  ship.prison_term_remaining = in.get_i32();
  for (std::uint8_t& skill : ship.base_skills) {
    skill = in.get_byte();
  }
  for (std::uint8_t& status : ship.career_status) {
    status = in.get_byte();
  }
  ship.total_ship_kill_count = in.get_i32();
  ship.pirate_kill_count = in.get_i32();
  ship.dominator_kill_count = in.get_i32();
  ship.liberated_system_count = in.get_i32();
  ship.civilian_kill_count = in.get_i32();
  ship.military_kill_count = in.get_i32();
  ship.ranger_kill_count = in.get_i32();
  ship.trade_loss_balance = in.get_i32();
  ship.contraband_profit = in.get_i32();
  ship.creation_turn = in.get_i32();
  ship.home_planet = in.get_u32();
  ship.base_nodes = in.get_i32();
  ship.portrait_face_id = in.get_i32();
  ship.afterburner_active = in.get_bool();
  ship.kling_kind = in.get_i32();
  ship.dominator_series = in.get_i32();
  for (std::int32_t& kills : ship.current_system_kills) {
    kills = in.get_i32();
  }
  ship.script_state_name = read_u16str(in);
  ship.graph_name = read_u16str(in);
  ship.script_chameleon = in.get_bool();
  ship.enemy_ship = in.get_u32();
  ship.owner = in.get_u32();
  ship.speed = in.get_i32();
  ship.x = in.get_i32();
  ship.y = in.get_i32();
  ship.galaxy_id = in.get_u32();
  ship.destroy_queued = in.get_bool();
  ship.jump_range = in.get_i32();
  ship.free_experience = in.get_i32();
  ship.movement_direction = in.get_f64();
  ship.no_landing = in.get_bool();
  const auto inventory_count = in.get_u32();
  ship.inventory.resize(inventory_count);
  for (std::uint32_t& handle : ship.inventory) {
    handle = in.get_u32();
  }
  return ship;
}

void write_planet(ByteBuffer& out, const PlanetInfo& planet) {
  write_u16str(out, planet.name);
  for (const PlanetGoodsSlot& slot : planet.goods) {
    write_goods_slot(out, slot);
  }
  out.add_u32(planet.owner);
  out.add_i32(planet.star);
  out.add_u32(planet.galaxy_id);
  out.add_u32(static_cast<std::uint32_t>(planet.ranger_relations.size()));
  for (const std::int32_t relation : planet.ranger_relations) {
    out.add_i32(relation);
  }
  out.add_i32(planet.race);
  out.add_byte(planet.coalition_owned ? 1 : 0);
  out.add_byte(planet.no_landing ? 1 : 0);
  for (const std::int32_t level : planet.invention_levels) {
    out.add_i32(level);
  }
  out.add_i32(planet.economy);
  out.add_i32(planet.home_ranger_count);
  out.add_i32(planet.home_transport_count);
  out.add_byte(planet.is_main_pirate_planet ? 1 : 0);
  out.add_u32(planet.random_state);
  out.add_i32(planet.radius);
  out.add_i32(planet.population);
  out.add_u32(planet.government);
  out.add_i32(planet.current_invention);
  for (const std::int32_t kind : planet.terrain) {
    out.add_i32(kind);
  }
  out.add_byte(planet.no_automatic_ship_spawning ? 1 : 0);
  out.add_byte(planet.no_random_events ? 1 : 0);
  write_u16str(out, planet.graph_name);
  write_u16str(out, planet.custom_faction);
  out.add_f64(planet.orbit_radius);
  out.add_f64(planet.orbit_angle_degrees);
  out.add_f64(planet.orbital_velocity);
  out.add_u32(static_cast<std::uint32_t>(planet.surface_items.size()));
  for (const std::uint32_t handle : planet.surface_items) {
    out.add_u32(handle);
  }
  out.add_u32(static_cast<std::uint32_t>(planet.equipment_shop.size()));
  for (const std::uint32_t handle : planet.equipment_shop) {
    out.add_u32(handle);
  }
}

PlanetInfo read_planet(ByteBuffer& in) {
  PlanetInfo planet;
  planet.name = read_u16str(in);
  for (PlanetGoodsSlot& slot : planet.goods) {
    slot = read_goods_slot(in);
  }
  planet.owner = in.get_u32();
  planet.star = in.get_i32();
  planet.galaxy_id = in.get_u32();
  const auto relation_count = in.get_u32();
  planet.ranger_relations.resize(relation_count);
  for (std::int32_t& relation : planet.ranger_relations) {
    relation = in.get_i32();
  }
  planet.race = in.get_i32();
  planet.coalition_owned = in.get_bool();
  planet.no_landing = in.get_bool();
  for (std::int32_t& level : planet.invention_levels) {
    level = in.get_i32();
  }
  planet.economy = in.get_i32();
  planet.home_ranger_count = in.get_i32();
  planet.home_transport_count = in.get_i32();
  planet.is_main_pirate_planet = in.get_bool();
  planet.random_state = in.get_u32();
  planet.radius = in.get_i32();
  planet.population = in.get_i32();
  planet.government = in.get_u32();
  planet.current_invention = in.get_i32();
  for (std::int32_t& kind : planet.terrain) {
    kind = in.get_i32();
  }
  planet.no_automatic_ship_spawning = in.get_bool();
  planet.no_random_events = in.get_bool();
  planet.graph_name = read_u16str(in);
  planet.custom_faction = read_u16str(in);
  planet.orbit_radius = in.get_f64();
  planet.orbit_angle_degrees = in.get_f64();
  planet.orbital_velocity = in.get_f64();
  const auto surface_count = in.get_u32();
  planet.surface_items.resize(surface_count);
  for (std::uint32_t& handle : planet.surface_items) {
    handle = in.get_u32();
  }
  const auto shop_count = in.get_u32();
  planet.equipment_shop.resize(shop_count);
  for (std::uint32_t& handle : planet.equipment_shop) {
    handle = in.get_u32();
  }
  return planet;
}

void write_star(ByteBuffer& out, const StarInfo& star) {
  write_u16str(out, star.name);
  out.add_u32(static_cast<std::uint32_t>(star.items.size()));
  for (const std::uint32_t handle : star.items) {
    out.add_u32(handle);
  }
  out.add_u32(static_cast<std::uint32_t>(star.asteroids.size()));
  for (const std::uint32_t handle : star.asteroids) {
    out.add_u32(handle);
  }
  out.add_i32(star.dominator_series);
  out.add_u32(static_cast<std::uint32_t>(star.custom_infos.size()));
  for (const std::int32_t info : star.custom_infos) {
    out.add_i32(info);
  }
  out.add_i32(star.x);
  out.add_i32(star.y);
  out.add_i32(star.control_faction);
  out.add_byte(star.no_come_kling ? 1 : 0);
  out.add_i32(star.battle);
  write_u16str(out, star.custom_faction);
  out.add_u32(star.random_state);
  out.add_u32(star.generation_seed);
  out.add_i32(star.map_diameter);
  out.add_u32(star.constellation);
  out.add_u32(static_cast<std::uint32_t>(star.moving_items.size()));
  for (const MovingDropItem& item : star.moving_items) {
    out.add_u32(item.item);
    out.add_f32(item.destination_x);
    out.add_f32(item.destination_y);
  }
}

StarInfo read_star(ByteBuffer& in) {
  StarInfo star;
  star.name = read_u16str(in);
  const auto item_count = in.get_u32();
  star.items.resize(item_count);
  for (std::uint32_t& handle : star.items) {
    handle = in.get_u32();
  }
  const auto asteroid_count = in.get_u32();
  star.asteroids.resize(asteroid_count);
  for (std::uint32_t& handle : star.asteroids) {
    handle = in.get_u32();
  }
  star.dominator_series = in.get_i32();
  const auto info_count = in.get_u32();
  star.custom_infos.resize(info_count);
  for (std::int32_t& info : star.custom_infos) {
    info = in.get_i32();
  }
  star.x = in.get_i32();
  star.y = in.get_i32();
  star.control_faction = in.get_i32();
  star.no_come_kling = in.get_bool();
  star.battle = in.get_i32();
  star.custom_faction = read_u16str(in);
  star.random_state = in.get_u32();
  star.generation_seed = in.get_u32();
  star.map_diameter = in.get_i32();
  star.constellation = in.get_u32();
  const auto moving_count = in.get_u32();
  star.moving_items.resize(moving_count);
  for (MovingDropItem& item : star.moving_items) {
    item.item = in.get_u32();
    item.destination_x = in.get_f32();
    item.destination_y = in.get_f32();
  }
  return star;
}

void write_hole(ByteBuffer& out, const HoleInfo& hole) {
  out.add_u32(hole.id);
  out.add_u32(hole.star1);
  out.add_u32(hole.star2);
  out.add_f32(hole.position1_x);
  out.add_f32(hole.position1_y);
  out.add_f32(hole.position2_x);
  out.add_f32(hole.position2_y);
  out.add_i32(hole.created_turn);
  out.add_i32(hole.hole_type);
  write_u16str(out, hole.arcade_map_name);
}

HoleInfo read_hole(ByteBuffer& in) {
  HoleInfo hole;
  hole.id = in.get_u32();
  hole.star1 = in.get_u32();
  hole.star2 = in.get_u32();
  hole.position1_x = in.get_f32();
  hole.position1_y = in.get_f32();
  hole.position2_x = in.get_f32();
  hole.position2_y = in.get_f32();
  hole.created_turn = in.get_i32();
  hole.hole_type = in.get_i32();
  hole.arcade_map_name = read_u16str(in);
  return hole;
}

void write_constellation(ByteBuffer& out, const ConstellationInfo& info) {
  out.add_u32(info.id);
  write_u16str(out, info.name);
  out.add_byte(info.visible ? 1 : 0);
  out.add_u32(static_cast<std::uint32_t>(info.stars.size()));
  for (const std::uint32_t handle : info.stars) {
    out.add_u32(handle);
  }
  out.add_u32(static_cast<std::uint32_t>(info.adjacent.size()));
  for (const std::uint32_t handle : info.adjacent) {
    out.add_u32(handle);
  }
  out.add_byte(info.home_distance_tier);
}

ConstellationInfo read_constellation(ByteBuffer& in) {
  ConstellationInfo info;
  info.id = in.get_u32();
  info.name = read_u16str(in);
  info.visible = in.get_bool();
  const auto star_count = in.get_u32();
  info.stars.resize(star_count);
  for (std::uint32_t& handle : info.stars) {
    handle = in.get_u32();
  }
  const auto adjacent_count = in.get_u32();
  info.adjacent.resize(adjacent_count);
  for (std::uint32_t& handle : info.adjacent) {
    handle = in.get_u32();
  }
  info.home_distance_tier = in.get_byte();
  return info;
}

void write_place(ByteBuffer& out, const ScriptPlaceInfo& place) {
  out.add_u32(place.id);
  write_u16str(out, place.name);
  out.add_i32(place.star);
  out.add_i32(place.radius);
}

ScriptPlaceInfo read_place(ByteBuffer& in) {
  ScriptPlaceInfo place;
  place.id = in.get_u32();
  place.name = read_u16str(in);
  place.star = in.get_i32();
  place.radius = in.get_i32();
  return place;
}

void write_item_object(ByteBuffer& out, const ScriptItemObject& item) {
  out.add_u32(item.id);
  out.add_u32(item.handle);
  out.add_byte(static_cast<std::uint8_t>(item.cls));
  write_u16str(out, item.config_name);
  write_u16str(out, item.name);
  out.add_u32(item.script_item);
  out.add_u32(item.owner);
  out.add_u32(item.subrace);
  out.add_i32(item.weight);
  out.add_i32(item.cost);
  out.add_i32(item.level);
  out.add_i32(item.quantity);
  out.add_byte(item.natural ? 1 : 0);
  out.add_i32(item.hull_points);
  out.add_i32(item.hull_type);
  out.add_i32(item.hull_series);
  out.add_i32(item.micro_module_index);
  out.add_i32(item.satellite_type);
  out.add_i32(item.destroy_flag);
  out.add_i32(item.durability);
  out.add_i32(item.water_exploration);
  out.add_i32(item.land_exploration);
  out.add_i32(item.hill_exploration);
  out.add_byte(item.pirate_built ? 1 : 0);
  out.add_i32(item.capital_ship);
  out.add_byte(item.interceptors_enabled ? 1 : 0);
  out.add_i32(item.energy);
  out.add_i32(item.energy_max);
  out.add_byte(item.broken ? 1 : 0);
  out.add_i32(item.condition_percent);
  out.add_byte(item.no_drop_flag ? 1 : 0);
  out.add_byte(item.equipped_flag ? 1 : 0);
  out.add_i32(item.assigned_slot);
  out.add_i32(item.special_module_index);
  out.add_i32(item.detail_improvement);
  out.add_i32(item.ammo_capacity);
  out.add_i32(item.ammo);
  out.add_u32(item.weapon_target);
  out.add_u32(static_cast<std::uint32_t>(item.extra_specials.size()));
  for (const ScriptItemObject::ExtraSpecial& special : item.extra_specials) {
    out.add_i32(special.module_index_plus_one);
    out.add_i32(special.count);
  }
  write_string_value(out, item.custom_faction);
}

ScriptItemObject read_item_object(ByteBuffer& in) {
  ScriptItemObject item;
  item.id = in.get_u32();
  item.handle = in.get_u32();
  item.cls = static_cast<ScriptItemClass>(in.get_byte());
  item.config_name = read_u16str(in);
  item.name = read_u16str(in);
  item.script_item = in.get_u32();
  item.owner = in.get_u32();
  item.subrace = in.get_u32();
  item.weight = in.get_i32();
  item.cost = in.get_i32();
  item.level = in.get_i32();
  item.quantity = in.get_i32();
  item.natural = in.get_bool();
  item.hull_points = in.get_i32();
  item.hull_type = in.get_i32();
  item.hull_series = in.get_i32();
  item.micro_module_index = in.get_i32();
  item.satellite_type = in.get_i32();
  item.destroy_flag = in.get_i32();
  item.durability = in.get_i32();
  item.water_exploration = in.get_i32();
  item.land_exploration = in.get_i32();
  item.hill_exploration = in.get_i32();
  item.pirate_built = in.get_bool();
  item.capital_ship = in.get_i32();
  item.interceptors_enabled = in.get_bool();
  item.energy = in.get_i32();
  item.energy_max = in.get_i32();
  item.broken = in.get_bool();
  item.condition_percent = in.get_i32();
  item.no_drop_flag = in.get_bool();
  item.equipped_flag = in.get_bool();
  item.assigned_slot = in.get_i32();
  item.special_module_index = in.get_i32();
  item.detail_improvement = in.get_i32();
  item.ammo_capacity = in.get_i32();
  item.ammo = in.get_i32();
  item.weapon_target = in.get_u32();
  const auto special_count = in.get_u32();
  item.extra_specials.resize(special_count);
  for (ScriptItemObject::ExtraSpecial& special : item.extra_specials) {
    special.module_index_plus_one = in.get_i32();
    special.count = in.get_i32();
  }
  item.custom_faction = read_string_value(in);
  return item;
}

void write_script_item(ByteBuffer& out, const ScriptItemInfo& item) {
  out.add_u32(item.id);
  write_u16str(out, item.name);
  out.add_i32(item.script_item);
  out.add_i32(item.place);
  out.add_u32(item.item);
  out.add_byte(item.can_sell ? 1 : 0);
}

ScriptItemInfo read_script_item(ByteBuffer& in) {
  ScriptItemInfo item;
  item.id = in.get_u32();
  item.name = read_u16str(in);
  item.script_item = in.get_i32();
  item.place = in.get_i32();
  item.item = in.get_u32();
  item.can_sell = in.get_bool();
  return item;
}

void write_object(ByteBuffer& out, const ScriptObject& object) {
  out.add_byte(static_cast<std::uint8_t>(object.kind));
  out.add_u32(object.id);
  write_u16str(out, object.name);
  write_u16str(out, object.short_name);
}

ScriptObject read_object(ByteBuffer& in) {
  ScriptObject object;
  object.kind = static_cast<ScriptObjectKind>(in.get_byte());
  object.id = in.get_u32();
  object.name = read_u16str(in);
  object.short_name = read_u16str(in);
  return object;
}

// Rebuilds the back-references the collections carry: `id` is the 1-based index
// inside its collection and `handle` is the index into the object table plus
// one.  The blob stores neither for stars, planets, ships, holes and
// constellations - it stores the object table itself, and RegisterObject handed
// the handles out in creation order - so a load restores them from the table
// instead of leaving every record at 0.
void rebuild_object_references(ScriptFunState& state) {
  for (std::size_t index = 0; index < state.objects.size(); ++index) {
    const ScriptObject& object = state.objects[index];
    const auto handle = static_cast<std::uint32_t>(index) + 1;
    switch (object.kind) {
    case ScriptObjectKind::kStar:
      if (object.id >= 1 && object.id <= state.stars.size()) {
        state.stars[object.id - 1].id = object.id;
        state.stars[object.id - 1].handle = handle;
      }
      break;
    case ScriptObjectKind::kPlanet:
      if (object.id >= 1 && object.id <= state.planets.size()) {
        state.planets[object.id - 1].id = object.id;
        state.planets[object.id - 1].handle = handle;
      }
      break;
    case ScriptObjectKind::kShip:
      if (object.id >= 1 && object.id <= state.ships.size()) {
        state.ships[object.id - 1].id = object.id;
        state.ships[object.id - 1].handle = handle;
      }
      break;
    case ScriptObjectKind::kHole:
      if (object.id >= 1 && object.id <= state.holes.size()) {
        state.holes[object.id - 1].id = object.id;
        state.holes[object.id - 1].handle = handle;
      }
      break;
    case ScriptObjectKind::kConstellation:
      if (object.id >= 1 && object.id <= state.constellations.size()) {
        state.constellations[object.id - 1].id = object.id;
        state.constellations[object.id - 1].handle = handle;
      }
      break;
    case ScriptObjectKind::kNone:
    case ScriptObjectKind::kItem:
    case ScriptObjectKind::kPhysicalItem:
      // Script items and physical items serialize their own id and handle.
      break;
    }
  }
}

} // namespace

std::vector<std::uint8_t> save_script_fun_state(const ScriptFunState& state) {
  ByteBuffer out;
  out.add_u32(kStateSaveVersion);

  out.add_i32(state.current_turn);
  out.add_u32(state.current_ship);
  out.add_i32(state.random_state);
  out.add_byte(state.chaotic_random ? 1 : 0);
  out.add_u32(state.player_ship);
  out.add_i32(state.debt_amount);
  out.add_i32(state.debt_default_count);
  out.add_i32(state.deposit_amount);
  out.add_i32(state.deposit_day_count);
  out.add_f64(state.deposit_interest_rate);
  out.add_i32(state.disease_immunity);
  out.add_i32(state.planet_battles);
  for (const std::int32_t charge : state.chameleon_charges) {
    out.add_i32(charge);
  }
  for (const std::int32_t value : state.ship_data) {
    out.add_i32(value);
  }
  out.add_i32(state.script_run_count);
  out.add_i32(state.script_run_all_count);
  out.add_i32(state.script_last_turn_run);
  out.add_i32(state.last_planet_battle_turn);
  out.add_i32(state.gab_status);
  out.add_i32(state.gquest_status);
  out.add_i32(state.grobot_status);
  out.add_i32(state.gvideo_status);

  write_scope(out, state.shared_variables);
  

  out.add_u32(static_cast<std::uint32_t>(state.planet_battle_history.size()));
  for (const ScriptFunState::PlanetBattleHistoryEntry& entry : state.planet_battle_history) {
    out.add_i32(entry.map_id);
    out.add_i32(entry.signed_time_ms);
    out.add_i32(entry.robots_built);
    out.add_i32(entry.robots_destroyed);
    out.add_i32(entry.turrets_built);
    out.add_i32(entry.turrets_destroyed);
    out.add_i32(entry.buildings_destroyed);
    out.add_i32(entry.result_code);
    out.add_i32(entry.completion_mode);
    out.add_i32(entry.date_turn);
  }
  out.add_u32(static_cast<std::uint32_t>(state.robot_maps.size()));
  for (const ScriptFunState::RobotMap& map : state.robot_maps) {
    out.add_i32(map.id);
    write_u16str(out, map.name);
    out.add_i32(map.group);
    out.add_i32(map.access);
    out.add_i32(map.side);
    out.add_i32(map.length);
    write_u16str(out, map.map);
    out.add_u32(map.planet_race);
    out.add_u32(map.player_race);
    out.add_u32(map.player_status);
    out.add_i32(map.min_wins);
    out.add_i32(map.max_wins);
    out.add_i32(map.reiteration);
    out.add_byte(map.reinforcements_disabled ? 1 : 0);
    out.add_byte(map.terron ? 1 : 0);
    out.add_byte(map.demo ? 1 : 0);
    out.add_byte(map.after_liberation ? 1 : 0);
    write_u16str(out, map.gov_text_start);
    write_u16str(out, map.gov_text_win);
    write_u16str(out, map.gov_text_loss);
    write_u16str(out, map.robots_start);
    write_u16str(out, map.robots_win);
    write_u16str(out, map.robots_loss);
  }

  out.add_u32(static_cast<std::uint32_t>(state.objects.size()));
  for (const ScriptObject& object : state.objects) {
    write_object(out, object);
  }

  out.add_u32(static_cast<std::uint32_t>(state.ships.size()));
  for (const ShipInfo& ship : state.ships) {
    write_ship(out, ship);
  }
  out.add_u32(static_cast<std::uint32_t>(state.planets.size()));
  for (const PlanetInfo& planet : state.planets) {
    write_planet(out, planet);
  }
  out.add_u32(static_cast<std::uint32_t>(state.stars.size()));
  for (const StarInfo& star : state.stars) {
    write_star(out, star);
  }
  out.add_u32(static_cast<std::uint32_t>(state.holes.size()));
  for (const HoleInfo& hole : state.holes) {
    write_hole(out, hole);
  }
  out.add_u32(static_cast<std::uint32_t>(state.constellations.size()));
  for (const ConstellationInfo& info : state.constellations) {
    write_constellation(out, info);
  }
  out.add_u32(static_cast<std::uint32_t>(state.places.size()));
  for (const ScriptPlaceInfo& place : state.places) {
    write_place(out, place);
  }
  out.add_u32(static_cast<std::uint32_t>(state.item_objects.size()));
  for (const ScriptItemObject& item : state.item_objects) {
    write_item_object(out, item);
  }
  out.add_u32(static_cast<std::uint32_t>(state.items.size()));
  for (const ScriptItemInfo& item : state.items) {
    write_script_item(out, item);
  }

  out.add_u32(static_cast<std::uint32_t>(state.queued_text_quests.size()));
  for (const QueuedTextQuest& quest : state.queued_text_quests) {
    write_u16str(out, quest.name);
    write_u16str(out, quest.success_caption);
    write_u16str(out, quest.failure_caption);
  }
  out.add_u32(static_cast<std::uint32_t>(state.queued_videos.size()));
  for (const QueuedVideo& video : state.queued_videos) {
    write_u16str(out, video.video);
    write_u16str(out, video.soundtrack);
  }
  out.add_u32(
      static_cast<std::uint32_t>(state.staged_arcade_ships.size()));
  for (const StagedArcadeShip& ship : state.staged_arcade_ships) {
    write_u16str(out, ship.spawn_graph_key);
    out.add_i32(ship.team);
    out.add_i32(ship.health_scale_percent);
    out.add_i32(ship.damage_scale_percent);
    write_u16str(out, ship.script_label);
    out.add_byte(ship.random_rewards_disabled ? 1 : 0);
    out.add_u32(ship.reward_object);
    out.add_u32(ship.source_ship);
  }
  out.add_u32(static_cast<std::uint32_t>(state.queued_arcade_battles.size()));
  for (const QueuedArcadeBattle& battle : state.queued_arcade_battles) {
    write_u16str(out, battle.map_name);
    out.add_i32(battle.background_id);
    write_u16str(out, battle.background_map_name);
    out.add_u32(static_cast<std::uint32_t>(battle.ships.size()));
    for (const std::uint32_t handle : battle.ships) {
      out.add_u32(handle);
    }
  }
  out.add_u32(static_cast<std::uint32_t>(state.queued_planetary_battles.size()));
  for (const QueuedPlanetaryBattle& battle : state.queued_planetary_battles) {
    write_u16str(out, battle.map_name);
    write_u16str(out, battle.start_text);
    write_u16str(out, battle.success_text);
    write_u16str(out, battle.failure_text);
    write_u16str(out, battle.place_text);
  }
  out.add_u32(static_cast<std::uint32_t>(state.player_quests.size()));
  for (const PlayerQuest& quest : state.player_quests) {
    out.add_u32(quest.planet);
    out.add_byte(quest.successful ? 1 : 0);
  }

  out.add_u32(static_cast<std::uint32_t>(state.journal_records.size()));
  for (const std::u16string& record : state.journal_records) {
    write_u16str(out, record);
  }
  write_u16str(out, state.dialog_text);

  out.add_u32(static_cast<std::uint32_t>(state.ethers.size()));
  for (const EtherEntry& entry : state.ethers) {
    write_u16str(out, entry.key);
    out.add_i32(entry.kind);
    write_u16str(out, entry.text);
  }
  out.add_u32(static_cast<std::uint32_t>(state.galaxy_events.size()));
  for (const GalaxyEventEntry& event : state.galaxy_events) {
    out.add_i32(event.turn);
    write_u16str(out, event.type);
    out.add_u32(static_cast<std::uint32_t>(event.data.size()));
    for (const std::int32_t value : event.data) {
      out.add_i32(value);
    }
  }
  out.add_u32(static_cast<std::uint32_t>(state.dialog_overrides.size()));
  for (const DialogOverride& override : state.dialog_overrides) {
    write_u16str(out, override.name);
    out.add_i32(override.priority);
    out.add_u32(override.data);
  }
  out.add_u32(static_cast<std::uint32_t>(state.storage.size()));
  for (const StorageEntry& entry : state.storage) {
    out.add_u32(entry.item);
    out.add_u32(entry.location);
  }

  out.add_u32(static_cast<std::uint32_t>(state.planet_news.size()));
  for (const std::u16string& news : state.planet_news) {
    write_u16str(out, news);
  }

  out.add_u32(static_cast<std::uint32_t>(state.group_ships.size()));
  for (const std::int32_t ship : state.group_ships) {
    out.add_i32(ship);
  }
  out.add_u32(static_cast<std::uint32_t>(state.tips.size()));
  for (const std::uint8_t tip : state.tips) {
    out.add_byte(tip);
  }
  out.add_u32(static_cast<std::uint32_t>(state.sounds.size()));
  for (const std::u16string& sound : state.sounds) {
    write_u16str(out, sound);
  }
  out.add_u32(static_cast<std::uint32_t>(state.dialog_log.size()));
  for (const std::u16string& line : state.dialog_log) {
    write_u16str(out, line);
  }
  out.add_u32(state.player_ship);

  return out.bytes();
}

void load_script_fun_state(ScriptFunState& state,
                           const std::vector<std::uint8_t>& bytes) {
  ByteBuffer in(bytes.data(), bytes.size());
  if (in.get_u32() != kStateSaveVersion) {
    corrupt("script state: unknown save version");
  }

  state.current_turn = in.get_i32();
  state.current_ship = in.get_u32();
  state.random_state = in.get_i32();
  state.chaotic_random = in.get_bool();
  state.player_ship = in.get_u32();
  state.debt_amount = in.get_i32();
  state.debt_default_count = in.get_i32();
  state.deposit_amount = in.get_i32();
  state.deposit_day_count = in.get_i32();
  state.deposit_interest_rate = in.get_f64();
  state.disease_immunity = in.get_i32();
  state.planet_battles = in.get_i32();
  for (std::int32_t& charge : state.chameleon_charges) {
    charge = in.get_i32();
  }
  for (std::int32_t& value : state.ship_data) {
    value = in.get_i32();
  }
  state.script_run_count = in.get_i32();
  state.script_run_all_count = in.get_i32();
  state.script_last_turn_run = in.get_i32();
  state.last_planet_battle_turn = in.get_i32();
  state.gab_status = in.get_i32();
  state.gquest_status = in.get_i32();
  state.grobot_status = in.get_i32();
  state.gvideo_status = in.get_i32();
  state.shared_variables = read_scope(in);

  const auto history_count = in.get_u32();
  state.planet_battle_history.resize(history_count);
  for (ScriptFunState::PlanetBattleHistoryEntry& entry : state.planet_battle_history) {
    entry.map_id = in.get_i32();
    entry.signed_time_ms = in.get_i32();
    entry.robots_built = in.get_i32();
    entry.robots_destroyed = in.get_i32();
    entry.turrets_built = in.get_i32();
    entry.turrets_destroyed = in.get_i32();
    entry.buildings_destroyed = in.get_i32();
    entry.result_code = in.get_i32();
    entry.completion_mode = in.get_i32();
    entry.date_turn = in.get_i32();
  }
  const auto map_count = in.get_u32();
  state.robot_maps.resize(map_count);
  for (ScriptFunState::RobotMap& map : state.robot_maps) {
    map.id = in.get_i32();
    map.name = read_u16str(in);
    map.group = in.get_i32();
    map.access = in.get_i32();
    map.side = in.get_i32();
    map.length = in.get_i32();
    map.map = read_u16str(in);
    map.planet_race = in.get_u32();
    map.player_race = in.get_u32();
    map.player_status = in.get_u32();
    map.min_wins = in.get_i32();
    map.max_wins = in.get_i32();
    map.reiteration = in.get_i32();
    map.reinforcements_disabled = in.get_bool();
    map.terron = in.get_bool();
    map.demo = in.get_bool();
    map.after_liberation = in.get_bool();
    map.gov_text_start = read_u16str(in);
    map.gov_text_win = read_u16str(in);
    map.gov_text_loss = read_u16str(in);
    map.robots_start = read_u16str(in);
    map.robots_win = read_u16str(in);
    map.robots_loss = read_u16str(in);
  }
  const auto object_count = in.get_u32();
  state.objects.resize(object_count);
  for (ScriptObject& object : state.objects) {
    object = read_object(in);
  }
  const auto ship_count = in.get_u32();
  state.ships.resize(ship_count);
  for (ShipInfo& ship : state.ships) {
    ship = read_ship(in);
  }
  const auto planet_count = in.get_u32();
  state.planets.resize(planet_count);
  for (PlanetInfo& planet : state.planets) {
    planet = read_planet(in);
  }
    const auto star_count = in.get_u32();
  state.stars.resize(star_count);
  for (StarInfo& star : state.stars) {
    star = read_star(in);
  }
  const auto hole_count = in.get_u32();
  state.holes.resize(hole_count);
  for (HoleInfo& hole : state.holes) {
    hole = read_hole(in);
  }
  const auto constellation_count = in.get_u32();
  state.constellations.resize(constellation_count);
  for (ConstellationInfo& info : state.constellations) {
    info = read_constellation(in);
  }
  const auto place_count = in.get_u32();
  state.places.resize(place_count);
  for (ScriptPlaceInfo& place : state.places) {
    place = read_place(in);
  }
  const auto item_object_count = in.get_u32();
  state.item_objects.resize(item_object_count);
  for (ScriptItemObject& item : state.item_objects) {
    item = read_item_object(in);
  }
  const auto script_item_count = in.get_u32();
  state.items.resize(script_item_count);
  for (ScriptItemInfo& item : state.items) {
    item = read_script_item(in);
  }
  const auto quest_count = in.get_u32();
  state.queued_text_quests.resize(quest_count);
  for (QueuedTextQuest& quest : state.queued_text_quests) {
    quest.name = read_u16str(in);
    quest.success_caption = read_u16str(in);
    quest.failure_caption = read_u16str(in);
  }
  const auto video_count = in.get_u32();
  state.queued_videos.resize(video_count);
  for (QueuedVideo& video : state.queued_videos) {
    video.video = read_u16str(in);
    video.soundtrack = read_u16str(in);
  }
  const auto staged_count = in.get_u32();
  state.staged_arcade_ships.resize(staged_count);
  for (StagedArcadeShip& ship : state.staged_arcade_ships) {
    ship.spawn_graph_key = read_u16str(in);
    ship.team = in.get_i32();
    ship.health_scale_percent = in.get_i32();
    ship.damage_scale_percent = in.get_i32();
    ship.script_label = read_u16str(in);
    ship.random_rewards_disabled = in.get_bool();
    ship.reward_object = in.get_u32();
    ship.source_ship = in.get_u32();
  }
  const auto arcade_count = in.get_u32();
  state.queued_arcade_battles.resize(arcade_count);
  for (QueuedArcadeBattle& battle : state.queued_arcade_battles) {
    battle.map_name = read_u16str(in);
    battle.background_id = in.get_i32();
    battle.background_map_name = read_u16str(in);
      const auto ship_count = in.get_u32();
    battle.ships.resize(ship_count);
    for (std::uint32_t& handle : battle.ships) {
      handle = in.get_u32();
    }
  }
  const auto planetary_count = in.get_u32();
  state.queued_planetary_battles.resize(planetary_count);
  for (QueuedPlanetaryBattle& battle : state.queued_planetary_battles) {
    battle.map_name = read_u16str(in);
    battle.start_text = read_u16str(in);
    battle.success_text = read_u16str(in);
    battle.failure_text = read_u16str(in);
    battle.place_text = read_u16str(in);
  }
  const auto player_quest_count = in.get_u32();
  state.player_quests.resize(player_quest_count);
  for (PlayerQuest& quest : state.player_quests) {
    quest.planet = in.get_u32();
    quest.successful = in.get_bool();
  }
  const auto journal_count = in.get_u32();
  state.journal_records.resize(journal_count);
  for (std::u16string& record : state.journal_records) {
    record = read_u16str(in);
  }
  state.dialog_text = read_u16str(in);
  const auto ether_count = in.get_u32();
  state.ethers.resize(ether_count);
  for (EtherEntry& entry : state.ethers) {
    entry.key = read_u16str(in);
    entry.kind = in.get_i32();
    entry.text = read_u16str(in);
  }
  const auto event_count = in.get_u32();
  state.galaxy_events.resize(event_count);
  for (GalaxyEventEntry& event : state.galaxy_events) {
    event.turn = in.get_i32();
    event.type = read_u16str(in);
    const auto data_count = in.get_u32();
    event.data.resize(data_count);
    for (std::int32_t& value : event.data) {
      value = in.get_i32();
    }
  }
  const auto override_count = in.get_u32();
  state.dialog_overrides.resize(override_count);
  for (DialogOverride& override : state.dialog_overrides) {
    override.name = read_u16str(in);
    override.priority = in.get_i32();
    override.data = in.get_u32();
  }
  const auto storage_count = in.get_u32();
  state.storage.resize(storage_count);
  for (StorageEntry& entry : state.storage) {
    entry.item = in.get_u32();
    entry.location = in.get_u32();
  }
  const auto news_count = in.get_u32();
  state.planet_news.resize(news_count);
  for (std::u16string& news : state.planet_news) {
    news = read_u16str(in);
  }
  const auto group_count = in.get_u32();
  state.group_ships.resize(group_count);
  for (std::int32_t& ship : state.group_ships) {
    ship = in.get_i32();
  }
  const auto tip_count = in.get_u32();
  state.tips.resize(tip_count);
  for (std::uint8_t& tip : state.tips) {
    tip = in.get_byte();
  }
  const auto sound_count = in.get_u32();
  state.sounds.resize(sound_count);
  for (std::u16string& sound : state.sounds) {
    sound = read_u16str(in);
  }
  const auto log_count = in.get_u32();
  state.dialog_log.resize(log_count);
  for (std::u16string& line : state.dialog_log) {
    line = read_u16str(in);
  }
  state.player_ship = in.get_u32();
  // The collections are read before the object table would be needed again;
  // the back-references they carry are restored from the table now.
  rebuild_object_references(state);
}
} // namespace srhd::game::script_fun
