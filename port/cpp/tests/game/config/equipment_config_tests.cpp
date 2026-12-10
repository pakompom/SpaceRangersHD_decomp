#include "srhd/game/config/equipment_config.hpp"
#include "srhd/resources/config_tree.hpp"

#include <cstdio>

namespace {

int failures = 0;

void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}

using srhd::game::config::EquipmentConfig;
using srhd::game::config::load_equipment_config;
using srhd::resources::ConfigTree;

void run() {
  ConfigTree tree;
  tree.parse_text(
      "Items {\n"
      "  Hull {\n"
      "    AverageSize = 500\n"
      "  }\n"
      "  FuelTanks {\n"
      "    AverageSize = 300\n"
      "    mCapacity = 100,200,300,400,500,600,700,800\n"
      "  }\n"
      "  Engine {\n"
      "    AverageSize = 250\n"
      "    mSpeed = 10,20,30,40,50,60,70,80\n"
      "    mJump = 1,2,3,4,5,6,7,8\n"
      "  }\n"
      "  Radar {\n"
      "    AverageSize = 120\n"
      "  }\n"
      "  Scaner {\n"
      "    AverageSize = 90\n"
      "  }\n"
      "  CargoHook {\n"
      "    AverageSize = 80\n"
      "  }\n"
      "}\n");
  const auto config = load_equipment_config(tree);
  check(config.has_value(), "Items.Hull yields a config");
  if (!config.has_value()) {
    return;
  }
  check(config->hull_base_size == 500, "hull AverageSize");
  check(config->fuel_tanks_base_size == 300, "fuel tanks AverageSize");
  check(config->engine_base_size == 250, "engine AverageSize");
  check(config->radar_base_size == 120, "radar AverageSize");
  check(config->scanner_base_size == 90, "scanner AverageSize");
  check(config->cargo_hook_base_size == 80, "cargo hook AverageSize");
  check(config->fuel_capacity[1] == 100 && config->fuel_capacity[8] == 800,
        "fuel capacity per level");
  check(config->engine_speed[1] == 10 && config->engine_speed[8] == 80,
        "engine speed per level");
  check(config->engine_jump[1] == 1 && config->engine_jump[8] == 8,
        "engine jump per level");
  check(EquipmentConfig::k_size_factors[0] == 2.0 &&
            EquipmentConfig::k_size_factors[4] == 0.5,
        "size factors");
  check(EquipmentConfig::k_default_hull_slot_counts[7] == 5,
        "default hull slot counts");

  ConfigTree empty;
  empty.parse_text(
      "Items {\n"
      "  Radar {\n"
      "    AverageSize = 1\n"
      "  }\n"
      "}\n");
  check(!load_equipment_config(empty).has_value(),
        "a tree without Items.Hull yields nullopt");
}

} // namespace

int main() {
  run();
  if (failures == 0) {
    std::printf("equipment_config_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
