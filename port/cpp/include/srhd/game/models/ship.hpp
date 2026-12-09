#pragma once

#include "srhd/game/models/item.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace srhd::game::models {

inline constexpr std::size_t kMaxShipItemCount = 10000;
inline constexpr std::size_t kEquipmentSlotCount = 8;

struct CargoGoodsEntry {
  std::uint32_t count = 0;
  std::uint32_t total_cost = 0;
  std::uint32_t purchased_count = 0;
  std::uint32_t purchased_total_cost = 0;
};

struct ShipInventoryItem {
  ItemType item_type = ItemType::kFood;
  Item item;
};

struct Ship {
  std::uint32_t id = 0;
  std::u16string name;
  std::u16string type_name_override_key;
  std::uint8_t type_id = 0;
  std::uint8_t owner_id = 0;
  float position_x = 0.0f;
  float position_y = 0.0f;
  std::uint32_t transit_origin_star_id = 0;
  std::uint32_t current_planet_id = 0;
  std::uint32_t docked_to_id = 0;
  std::uint32_t home_planet_id = 0;
  std::array<CargoGoodsEntry, 8> cargo_goods;
  std::uint32_t money = 0;
  std::uint32_t seed = 0;
  std::uint32_t random_state = 0;
  std::uint32_t creation_turn = 0;
  std::int32_t portrait_face_id = 0;
  std::uint8_t pilot_race = 0;
  std::vector<ShipInventoryItem> inventory;
  std::vector<ShipInventoryItem> artefacts;
  std::vector<ShipInventoryItem> guaranteed_death_drop_items;
};

struct EquipmentCache {
  std::array<std::optional<std::uint32_t>, kEquipmentSlotCount> item_ids;
};

std::optional<std::size_t> equipment_cache_slot(ItemType item_type) noexcept;
EquipmentCache build_equipment_cache(const Ship& ship);

Ship read_ship(srhd::resources::ByteBuffer& buffer,
               std::int32_t loaded_save_version);
void write_ship(const Ship& ship, srhd::resources::ByteBuffer& buffer);

} // namespace srhd::game::models
