#pragma once

#include <array>
#include <cstdint>

namespace srhd::game::economy {

// The TGalaxy economy fields the Buy* routines read (aGalaxy.pas:842-845,1069).
// The original refreshes them from the ranger roster; until the roster exists the
// constructor defaults hold.
struct EconomyConfig {
  std::int32_t max_ranger_wealth = 3000;       // aGalaxy.pas:843
  std::int32_t average_ranger_capital = 3000;  // aGalaxy.pas:842
  float average_ranger_strength = 1.0f;        // aGalaxy.pas:844
  float best_ranger_strength = 1.0f;           // aGalaxy.pas:845
  std::int32_t current_turn = 0;               // TGalaxy.CurrentTurn
  std::array<std::int32_t, 3> war_delta_win{0, 0, 0};  // aGalaxy.pas:1069
};

// BuyWarrior's result: the budget and, for a pirate planet, the PirateType it
// rolls (1/2/3); 0 for the coalition branch.
struct WarriorBudget {
  bool pirate = false;
  std::int32_t budget = 0;
  std::int32_t pirate_kind = 0;
};

// GetFactionControlPercent (aGalaxy.pas:8068): Round(held / total * 100).  A zero
// total returns 0 instead of the original's division by zero.
std::int32_t faction_control_percent(int held, int total);

// RoundAndTruncateToTens of aMyFunction.pas:264: Round, divide by ten, multiply.
std::int32_t round_and_truncate_to_tens(double value);

// CalculateGeneratedHullCost (aItem.pas:2110): the capacity/level/slot cost
// polynomial.  The slot factor uses the ship's final slot counts as a proxy for
// GetBaseHullSlotCount; the flagship 0.05 case is not applied here.
std::int32_t hull_generated_cost(int capacity, int level,
                                 const std::array<int, 11>& slot_counts);

// OwnerInfo[*].FuelPriceFactor (aConst.pas:801), owners 0..7.
double owner_fuel_price_factor(int owner);

// CalculateGenerated{FuelTanks,Engine,Radar,Scaner}Cost (aItem.pas:2517-3014).
std::int32_t fuel_tanks_generated_cost(int weight, int level, int base_size,
                                       int owner);
std::int32_t engine_generated_cost(int weight, int level, int base_size,
                                   int owner);
std::int32_t radar_generated_cost(int weight, int level, int base_size,
                                  int owner);
std::int32_t scanner_generated_cost(int weight, int level, int base_size,
                                    int owner);
std::int32_t repair_robot_generated_cost(int weight, int level, int base_size,
                                         int owner);
std::int32_t cargo_hook_generated_cost(int weight, int level, int base_size,
                                       int owner);
std::int32_t def_generator_generated_cost(int weight, int level, int base_size,
                                          int owner);
std::int32_t weapon_generated_cost(int weight, int level, int average_size,
                                   double cost_factor, int owner);

// The four Buy* budgets (aPlanet.pas:3742-3852).  Each advances `seed` exactly as
// the original's NextRandomUnitFloat/NextRandomIntRange calls do, in order.
std::int32_t ranger_budget(const EconomyConfig& config, std::uint32_t& seed,
                           std::int32_t money_percent);
std::int32_t transport_budget(const EconomyConfig& config, std::uint32_t& seed,
                              std::int32_t money_percent);
std::int32_t pirate_budget(const EconomyConfig& config, std::uint32_t& seed,
                           std::int32_t money_percent);
WarriorBudget warrior_budget(const EconomyConfig& config,
                             bool planet_is_pirate,
                             std::int32_t coalition_percent,
                             std::int32_t dominators_percent,
                             std::uint32_t& seed, std::int32_t money_percent);

} // namespace srhd::game::economy
