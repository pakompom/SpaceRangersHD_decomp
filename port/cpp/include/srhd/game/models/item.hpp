#pragma once

#include "srhd/game/models/enums.hpp"
#include "srhd/resources/byte_buffer.hpp"

#include <cstdint>
#include <string>

namespace srhd::game::models {

struct Item {
  std::uint32_t id = 0;
  ItemType item_type = ItemType::kFood;
  float position_x = 0.0f;
  float position_y = 0.0f;
  std::int32_t weight = 0;
  OwnerId owner_id = OwnerId::kUninhabited;
  std::uint32_t cost = 0;
  std::int32_t destroy_flag = 0;
  std::u16string name_override;
  std::uint8_t no_drop_flag = 0;
};

std::uint8_t migrate_saved_item_type(std::uint8_t item_type,
                                     std::int32_t loaded_save_version) noexcept;

Item read_item(srhd::resources::ByteBuffer& buffer,
               std::int32_t loaded_save_version);
void write_item(const Item& item, srhd::resources::ByteBuffer& buffer);

} // namespace srhd::game::models
