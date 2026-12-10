#pragma once

#include "srhd/resources/config_tree.hpp"

#include <array>
#include <optional>

namespace srhd::game::config {

// LoadEquipmentConfiguration's sizing half (aConst.pas:2412-2466): the
// Items.<kind>.AverageSize values and the engine/fuel per-level tables, plus the
// compile-time EquipmentSizeFactors and DefaultHullSlotCounts.  Hull series
// definitions and equipment prices are not loaded yet.
struct EquipmentConfig {
  // aConst.pas:1299, EquipmentSizeFactors.
  static constexpr std::array<double, 5> k_size_factors{2.0, 1.5, 1.0, 0.7, 0.5};
  // aConst.pas:1111, DefaultHullSlotCounts (kind 0..10).
  static constexpr std::array<int, 11> k_default_hull_slot_counts{
      1, 1, 1, 1, 1, 1, 1, 5, 4, 1, 0};
  // aConst.pas, MinimumHullSlotCounts.
  static constexpr std::array<int, 11> k_minimum_hull_slot_counts{
      1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0};

  int hull_base_size = 0;         // Items.Hull.AverageSize
  int fuel_tanks_base_size = 0;   // Items.FuelTanks.AverageSize
  int engine_base_size = 0;       // Items.Engine.AverageSize
  int radar_base_size = 0;        // Items.Radar.AverageSize
  int scanner_base_size = 0;      // Items.Scaner.AverageSize
  int cargo_hook_base_size = 0;   // Items.CargoHook.AverageSize
  int repair_robot_base_size = 0;  // Items.RepairRobot.AverageSize
  int def_generator_base_size = 0; // Items.DefGenerator.AverageSize

  std::array<int, 9> fuel_capacity{};   // [1..8] FuelTanks.mCapacity
  std::array<int, 9> engine_speed{};    // [1..8] Engine.mSpeed
  std::array<int, 9> engine_jump{};     // [1..8] Engine.mJump
};

// Reads the sizing table.  A tree without Items.Hull yields nullopt; the other
// blocks default to zero when absent.
std::optional<EquipmentConfig> load_equipment_config(
    const resources::ConfigTree& language);

} // namespace srhd::game::config
