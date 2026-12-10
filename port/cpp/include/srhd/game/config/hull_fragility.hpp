#pragma once

#include "srhd/game/item/fragility.hpp"
#include "srhd/resources/config_tree.hpp"

#include <optional>
#include <vector>

namespace srhd::game::config {

// LoadEquipmentConfiguration's fragile-hull half (aConst.pas:2421-2438): reads
// Items.Hull's mFragilityByLevel<Class>, mFragilityByOwner<Class> and
// mFragilityByShipType into HullFragilityTables.  `modules` fills the fragility
// module list in the same sorted order as MicroModuleTemplates.  Hull series
// fragility (HullSeriesDefinitions) is not loaded yet, so the table stays empty.
// A tree without Items.Hull yields nullopt.
std::optional<item::HullFragilityTables> load_hull_fragility(
    const resources::ConfigTree& language,
    const std::vector<item::ModuleFragility>& modules);

} // namespace srhd::game::config