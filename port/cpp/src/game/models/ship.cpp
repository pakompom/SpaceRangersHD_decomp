#include "srhd/game/models/ship.hpp"

#include "detail/cursor.hpp"
#include "detail/version.hpp"

#include <exception>
#include <string>
#include <utility>

namespace srhd::game::models {
namespace {

constexpr std::int32_t kTypeNameKeyVersion = 97;
constexpr std::int32_t kPilotRaceVersion = 125;
constexpr std::int32_t kLegacyStationOwnerVersion = 102;
constexpr std::uint8_t kPirateOwnerId = 7;
constexpr std::uint8_t kGaalOwnerId = 4;
constexpr std::uint8_t kHumanOwnerId = 2;
constexpr std::uint8_t kMedicalBaseTypeId =
    static_cast<std::uint8_t>(StationType::kMedicalBase);
constexpr std::uint8_t kBusinessCenterTypeId =
    static_cast<std::uint8_t>(StationType::kBusinessCenter);

std::vector<ShipInventoryItem> read_item_list(
    detail::Stream& stream, srhd::resources::ByteBuffer& buffer,
    std::int32_t loaded_save_version, const char* label) {
  const std::uint16_t count = stream.u16();
  if (count > kMaxShipItemCount) {
    throw ModelFormatError(std::string(label) + " count > 10000");
  }
  std::vector<ShipInventoryItem> items;
  items.reserve(count);
  for (std::uint16_t index = 0; index < count; ++index) {
    ShipInventoryItem entry;
    entry.item_type = static_cast<ItemType>(
        migrate_saved_item_type(stream.byte(), loaded_save_version));
    entry.item = read_item(buffer, loaded_save_version);
    entry.item.item_type = entry.item_type;
    items.push_back(std::move(entry));
  }
  return items;
}

void write_item_list(srhd::resources::ByteBuffer& buffer,
                     const std::vector<ShipInventoryItem>& items,
                     const char* label) {
  if (items.size() > kMaxShipItemCount) {
    throw ModelFormatError(std::string(label) + " count > 10000");
  }
  buffer.add_u16(static_cast<std::uint16_t>(items.size()));
  for (const ShipInventoryItem& entry : items) {
    Item item = entry.item;
    item.item_type = entry.item_type;
    buffer.add_byte(static_cast<std::uint8_t>(entry.item_type));
    write_item(item, buffer);
  }
}

} // namespace

std::optional<std::size_t> equipment_cache_slot(ItemType item_type) noexcept {
  const auto value = static_cast<std::uint8_t>(item_type);
  if (value < static_cast<std::uint8_t>(ItemType::kHull) ||
      value > static_cast<std::uint8_t>(ItemType::kDefGenerator)) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(value -
                                  static_cast<std::uint8_t>(ItemType::kHull));
}

EquipmentCache build_equipment_cache(const Ship& ship) {
  EquipmentCache cache;
  for (const ShipInventoryItem& entry : ship.inventory) {
    const auto slot = equipment_cache_slot(entry.item_type);
    if (slot.has_value() && !cache.item_ids[*slot].has_value()) {
      cache.item_ids[*slot] = entry.item.id;
    }
  }
  return cache;
}

Ship read_ship(srhd::resources::ByteBuffer& buffer,
               std::int32_t loaded_save_version) {
  detail::validate_version(loaded_save_version);
  detail::Stream stream(buffer);
  try {
    Ship ship;
    ship.id = stream.u32();
    ship.name = stream.wide_string();
    if (loaded_save_version >= kTypeNameKeyVersion) {
      ship.type_name_override_key = stream.wide_string();
    }
    ship.type_id = stream.byte();
    ship.owner_id = stream.byte();
    ship.position_x = stream.f32();
    ship.position_y = stream.f32();
    ship.transit_origin_star_id = stream.u32();
    ship.current_planet_id = stream.u32();
    ship.docked_to_id = stream.u32();
    ship.home_planet_id = stream.u32();
    for (CargoGoodsEntry& goods : ship.cargo_goods) {
      goods.count = stream.u32();
      goods.total_cost = stream.u32();
      goods.purchased_count = stream.u32();
      goods.purchased_total_cost = stream.u32();
    }
    ship.money = stream.u32();
    ship.seed = stream.u32();
    ship.random_state = stream.u32();
    ship.creation_turn = stream.u32();
    ship.portrait_face_id = stream.i32();
    if (loaded_save_version >= kPilotRaceVersion ||
        ship.owner_id == kPirateOwnerId) {
      ship.pilot_race = stream.byte();
    } else if (ship.owner_id <= kGaalOwnerId) {
      ship.pilot_race = ship.owner_id;
    }
    if (loaded_save_version < kLegacyStationOwnerVersion) {
      if (ship.type_id == kMedicalBaseTypeId) {
        ship.owner_id = kGaalOwnerId;
        ship.pilot_race = kGaalOwnerId;
        if (ship.portrait_face_id > 14) {
          ship.portrait_face_id = -1;
        }
      } else if (ship.type_id == kBusinessCenterTypeId) {
        ship.owner_id = kHumanOwnerId;
        ship.pilot_race = kHumanOwnerId;
      }
    }
    ship.inventory =
        read_item_list(stream, buffer, loaded_save_version,
                       "Item count in equipment");
    ship.artefacts = read_item_list(stream, buffer, loaded_save_version,
                                    "Artefacts count");
    ship.guaranteed_death_drop_items =
        read_item_list(stream, buffer, loaded_save_version,
                       "guaranteed death drop count");
    return ship;
  } catch (const ModelFormatError&) {
    throw;
  } catch (const std::exception& error) {
    throw ModelFormatError(std::string("corrupted ship: ") + error.what());
  }
}

void write_ship(const Ship& ship, srhd::resources::ByteBuffer& buffer) {
  buffer.add_u32(ship.id);
  buffer.add_wide_string_z(ship.name);
  buffer.add_wide_string_z(ship.type_name_override_key);
  buffer.add_byte(ship.type_id);
  buffer.add_byte(ship.owner_id);
  buffer.add_f32(ship.position_x);
  buffer.add_f32(ship.position_y);
  buffer.add_u32(ship.transit_origin_star_id);
  buffer.add_u32(ship.current_planet_id);
  buffer.add_u32(ship.docked_to_id);
  buffer.add_u32(ship.home_planet_id);
  for (const CargoGoodsEntry& goods : ship.cargo_goods) {
    buffer.add_u32(goods.count);
    buffer.add_u32(goods.total_cost);
    buffer.add_u32(goods.purchased_count);
    buffer.add_u32(goods.purchased_total_cost);
  }
  buffer.add_u32(ship.money);
  buffer.add_u32(ship.seed);
  buffer.add_u32(ship.random_state);
  buffer.add_u32(ship.creation_turn);
  buffer.add_i32(ship.portrait_face_id);
  buffer.add_byte(ship.pilot_race);
  write_item_list(buffer, ship.inventory, "item count in equipment");
  write_item_list(buffer, ship.artefacts, "artefacts count");
  write_item_list(buffer, ship.guaranteed_death_drop_items,
                  "guaranteed death drop count");
}

} // namespace srhd::game::models
