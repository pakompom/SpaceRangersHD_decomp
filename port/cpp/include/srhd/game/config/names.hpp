#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace srhd::game::config {

// ItemTypeNames of source/game/aConst.pas:647, the 76 TItemType identifiers.
// LoadMicroModuleConfiguration matches them as '<Name>' tokens inside the
// Equipments parameter of a MicroModuls block, and
// TEquipment.GetBitmapResourceName (aItem.pas $735E24) builds an item file name
// out of them.
inline constexpr std::size_t k_item_type_name_count = 76;

extern const std::array<std::string_view, k_item_type_name_count>
    k_item_type_names;

// ShipTypeNames of source/game/aConst.pas:396, the 14 ship types the Ruins
// parameter of a MicroModuls block names.  TStationType numbers the last eight
// of them rstRangerCenter..rstDominion, which is the range
// LoadMicroModuleConfiguration scans.
inline constexpr std::size_t k_ship_type_name_count = 14;

extern const std::array<std::string_view, k_ship_type_name_count>
    k_ship_type_names;

} // namespace srhd::game::config