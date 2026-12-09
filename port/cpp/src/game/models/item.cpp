#include "srhd/game/models/item.hpp"

#include "detail/cursor.hpp"
#include "detail/version.hpp"

#include <exception>
#include <string>

namespace srhd::game::models {
namespace {

constexpr std::int32_t kInsertAfterArtefactVersion = 164;
constexpr std::int32_t kInsertAfterArtBioVersion = 78;
constexpr std::int32_t kInsertAfterArtPDTurretVersion = 131;
constexpr std::int32_t kInsertThreeAfterWeapon15Version = 78;
constexpr std::int32_t kInsertAfterWeapon18Version = 127;

} // namespace

std::uint8_t migrate_saved_item_type(std::uint8_t item_type,
                                     std::int32_t loaded_save_version) noexcept {
  if (loaded_save_version < kInsertAfterArtefactVersion &&
      item_type > static_cast<std::uint8_t>(ItemType::kArtefact)) {
    ++item_type;
  }
  if (loaded_save_version < kInsertAfterArtBioVersion &&
      item_type > static_cast<std::uint8_t>(ItemType::kArtBio)) {
    ++item_type;
  }
  if (loaded_save_version < kInsertAfterArtPDTurretVersion &&
      item_type > static_cast<std::uint8_t>(ItemType::kArtPDTurret)) {
    ++item_type;
  }
  if (loaded_save_version < kInsertThreeAfterWeapon15Version &&
      item_type > static_cast<std::uint8_t>(ItemType::kWeapon15)) {
    item_type = static_cast<std::uint8_t>(item_type + 3u);
  }
  if (loaded_save_version < kInsertAfterWeapon18Version &&
      item_type > static_cast<std::uint8_t>(ItemType::kWeapon18)) {
    ++item_type;
  }
  return item_type;
}

Item read_item(srhd::resources::ByteBuffer& buffer,
               std::int32_t loaded_save_version) {
  detail::validate_version(loaded_save_version);
  detail::Stream stream(buffer);
  try {
    Item item;
    item.id = stream.u32();
    item.item_type = static_cast<ItemType>(
        migrate_saved_item_type(stream.byte(), loaded_save_version));
    item.position_x = stream.f32();
    item.position_y = stream.f32();
    item.weight = stream.i32();
    item.owner_id = static_cast<OwnerId>(stream.byte());
    item.cost = stream.u32();
    item.destroy_flag = stream.i32();
    if (stream.byte() != 0) {
      item.name_override = stream.wide_string();
    }
    item.no_drop_flag = stream.byte();
    return item;
  } catch (const ModelFormatError&) {
    throw;
  } catch (const std::exception& error) {
    throw ModelFormatError(std::string("corrupted item: ") + error.what());
  }
}

void write_item(const Item& item, srhd::resources::ByteBuffer& buffer) {
  buffer.add_u32(item.id);
  buffer.add_byte(static_cast<std::uint8_t>(item.item_type));
  buffer.add_f32(item.position_x);
  buffer.add_f32(item.position_y);
  buffer.add_i32(item.weight);
  buffer.add_byte(static_cast<std::uint8_t>(item.owner_id));
  buffer.add_u32(item.cost);
  buffer.add_i32(item.destroy_flag);
  if (item.name_override.empty()) {
    buffer.add_bool(false);
  } else {
    buffer.add_bool(true);
    buffer.add_wide_string_z(item.name_override);
  }
  buffer.add_byte(item.no_drop_flag);
}

} // namespace srhd::game::models
