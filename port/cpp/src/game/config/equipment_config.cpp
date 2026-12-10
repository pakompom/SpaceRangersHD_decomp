#include "srhd/game/config/equipment_config.hpp"

#include "srhd/core/text.hpp"

#include <cstdlib>
#include <string>
#include <string_view>

namespace srhd::game::config {
namespace {

int int_at(const std::string& csv, int index) {
  const std::string part = core::extract_delimited_part(csv, index, ",");
  return std::atoi(part.c_str());
}

int average_size(const resources::ConfigTree& language, const char* path) {
  const resources::ConfigTree* block = language.find_block_by_path(path);
  if (block == nullptr) {
    return 0;
  }
  return std::atoi(block->get_param_or("AverageSize", "0").c_str());
}

void load_levels(const resources::ConfigTree& language, const char* path,
                 const char* param, std::array<int, 9>& out) {
  const resources::ConfigTree* block = language.find_block_by_path(path);
  if (block == nullptr) {
    return;
  }
  const std::string values = block->get_param_or(param, "");
  for (int level = 1; level <= 8; ++level) {
    out[static_cast<std::size_t>(level)] = int_at(values, level - 1);
  }
}

} // namespace

std::optional<EquipmentConfig> load_equipment_config(
    const resources::ConfigTree& language) {
  if (language.find_block_by_path("Items.Hull") == nullptr) {
    return std::nullopt;
  }
  EquipmentConfig config;
  config.hull_base_size = average_size(language, "Items.Hull");
  config.fuel_tanks_base_size = average_size(language, "Items.FuelTanks");
  config.engine_base_size = average_size(language, "Items.Engine");
  config.radar_base_size = average_size(language, "Items.Radar");
  config.scanner_base_size = average_size(language, "Items.Scaner");
  config.cargo_hook_base_size = average_size(language, "Items.CargoHook");
  config.repair_robot_base_size = average_size(language, "Items.RepairRobot");
  config.def_generator_base_size = average_size(language, "Items.DefGenerator");
  load_levels(language, "Items.FuelTanks", "mCapacity", config.fuel_capacity);
  load_levels(language, "Items.Engine", "mSpeed", config.engine_speed);
  load_levels(language, "Items.Engine", "mJump", config.engine_jump);
  return config;
}

} // namespace srhd::game::config
