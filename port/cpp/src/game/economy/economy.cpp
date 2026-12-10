#include "srhd/game/economy/economy.hpp"

#include <algorithm>
#include <cmath>

namespace srhd::game::economy {
namespace {

int delphi_round(double value) {
  return static_cast<int>(std::nearbyint(value));
}

double remap_clamped(double value, double in_min, double in_max, double out_min,
                     double out_max) {
  if (!(value > in_min)) {
    return out_min;
  }
  if (!(value < in_max)) {
    return out_max;
  }
  return ((value - in_min) / (in_max - in_min)) * (out_max - out_min) + out_min;
}

// NextRandomUnitFloat on the non-chaotic branch (aMyFunction.pas:234).
double next_random_unit_float(std::uint32_t& seed) {
  const std::uint32_t old = seed;
  seed = seed * 7981u + 5671u;
  if (seed == old) {
    seed = seed * 5331u + 3417u;
  }
  return static_cast<double>(seed % 10011001u) / 10011001.0;
}

std::uint32_t advance_integer_seed(std::uint32_t seed) {
  const std::uint32_t old = seed;
  seed = seed * 7981u + 567u + seed / 7981u;
  if (seed == old) {
    seed = seed * 7281u + 517u + seed / 7181u;
  }
  return seed;
}

int seeded_int_range(int low, int high, std::uint32_t seed) {
  const int base = low < high ? low : high;
  const std::uint32_t span =
      static_cast<std::uint32_t>(low < high ? high - low + 1 : low - high + 1);
  return static_cast<int>(seed % span) + base;
}

// NextRandomIntRange: the seed advances first (aMyFunction.pas:201).
int next_random_int_range(int low, int high, std::uint32_t& seed) {
  seed = advance_integer_seed(seed);
  return seeded_int_range(low, high, seed);
}

std::int32_t scale_money(std::int32_t budget, std::int32_t money_percent) {
  return delphi_round(static_cast<double>(budget) * 0.01 *
                      static_cast<double>(money_percent));
}

} // namespace

std::int32_t round_and_truncate_to_tens(double value) {
  return (delphi_round(value) / 10) * 10;
}

std::int32_t hull_generated_cost(int capacity, int level,
                                 const std::array<int, 11>& slot_counts) {
  double factor = 1.0;
  auto at = [&slot_counts](std::size_t index) {
    return index < slot_counts.size() ? slot_counts[index] : 0;
  };
  if (at(2) == 0) factor *= 0.7;   // radar
  if (at(3) == 0) factor *= 0.9;   // scanner
  if (at(4) == 0) factor *= 0.7;   // repair
  if (at(5) == 0) factor *= 0.6;   // cargo hook
  if (at(6) == 0) factor *= 0.7;   // def generator
  factor *= remap_clamped(static_cast<double>(at(7)), 2.0, 5.0, 0.5, 1.0);
  factor *= remap_clamped(static_cast<double>(at(8)), 0.0, 4.0, 0.7, 1.0);
  if (at(9) == 0) factor *= 0.85;  // afterburner
  if (factor < 0.2) factor = 0.2;
  const double value =
      remap_clamped(level, 1.0, 8.0, 1.0, 8.0) * 2000.0 * factor *
      (std::max(capacity, 250) * 0.01 - 0.006) *
      (std::max(capacity, 1000) * 0.002 - 0.001) *
      (std::max(capacity, 2000) * 0.0005);
  return round_and_truncate_to_tens(value);
}

double owner_fuel_price_factor(int owner) {
  static constexpr double k_factors[8] = {0.7, 0.9, 1.0, 1.15,
                                          1.3, 1.0, 1.0, 0.8};
  return owner >= 0 && owner < 8 ? k_factors[owner] : 1.0;
}

namespace {

std::int32_t level_squared_cost(double shape, int level, int owner) {
  if (level < 1) {
    level = 1;
  }
  return round_and_truncate_to_tens(shape * static_cast<double>(level * level) *
                                    500.0 * owner_fuel_price_factor(owner));
}

} // namespace

std::int32_t fuel_tanks_generated_cost(int weight, int level, int base_size,
                                       int owner) {
  if (base_size <= 0) {
    return 0;
  }
  return level_squared_cost(static_cast<double>(weight) / base_size, level,
                            owner);
}

std::int32_t engine_generated_cost(int weight, int level, int base_size,
                                   int owner) {
  if (weight <= 0 || base_size <= 0) {
    return 0;
  }
  return level_squared_cost(
      remap_clamped(static_cast<double>(base_size) / weight, 0.5, 2.0, 1.0, 2.0),
      level, owner);
}

std::int32_t radar_generated_cost(int weight, int level, int base_size,
                                  int owner) {
  return engine_generated_cost(weight, level, base_size, owner);
}

std::int32_t scanner_generated_cost(int weight, int level, int base_size,
                                    int owner) {
  return engine_generated_cost(weight, level, base_size, owner);
}

std::int32_t repair_robot_generated_cost(int weight, int level, int base_size,
                                         int owner) {
  return engine_generated_cost(weight, level, base_size, owner);
}

std::int32_t cargo_hook_generated_cost(int weight, int level, int base_size,
                                       int owner) {
  return engine_generated_cost(weight, level, base_size, owner);
}

std::int32_t def_generator_generated_cost(int weight, int level, int base_size,
                                          int owner) {
  return engine_generated_cost(weight, level, base_size, owner);
}

std::int32_t weapon_generated_cost(int weight, int level, int average_size,
                                   double cost_factor, int owner) {
  if (weight <= 0 || average_size <= 0) {
    return 0;
  }
  const double level_cost =
      remap_clamped(level, 1.0, 8.0, 1.0, 4.0) * cost_factor;
  return round_and_truncate_to_tens(
      remap_clamped(static_cast<double>(average_size) / weight, 0.5, 2.0, 1.0,
                    2.0) *
      level_cost * 250.0 * owner_fuel_price_factor(owner));
}

std::int32_t faction_control_percent(int held, int total) {
  if (total <= 0) {
    return 0;
  }
  return delphi_round(static_cast<double>(held) / static_cast<double>(total) *
                      100.0);
}

std::int32_t ranger_budget(const EconomyConfig& config, std::uint32_t& seed,
                           std::int32_t money_percent) {
  std::int32_t budget = config.max_ranger_wealth;
  if (config.current_turn >= 300) {
    const double roll = next_random_unit_float(seed);
    const std::int64_t capped =
        delphi_round(remap_clamped(roll, 0.0, 1.0, 0.4, 0.6) *
                     static_cast<double>(config.max_ranger_wealth));
    budget = static_cast<std::int32_t>(
        std::min<std::int64_t>(config.average_ranger_capital, capped));
  }
  if (budget > 500000) {
    budget = 500000;
  }
  return scale_money(budget, money_percent);
}

std::int32_t transport_budget(const EconomyConfig& config, std::uint32_t& seed,
                              std::int32_t money_percent) {
  const double roll = next_random_unit_float(seed);
  std::int32_t budget =
      delphi_round(remap_clamped(roll, 0.0, 1.0, 0.2, 0.4) *
                   static_cast<double>(config.max_ranger_wealth));
  if (budget > 600000) {
    budget = 600000;
  }
  return scale_money(budget, money_percent);
}

std::int32_t pirate_budget(const EconomyConfig& config, std::uint32_t& seed,
                           std::int32_t money_percent) {
  const double roll = next_random_unit_float(seed);
  std::int32_t budget =
      delphi_round(remap_clamped(roll, 0.0, 1.0, 0.3, 0.5) *
                   static_cast<double>(config.max_ranger_wealth));
  if (budget > 800000) {
    budget = 800000;
  }
  return scale_money(budget, money_percent);
}

WarriorBudget warrior_budget(const EconomyConfig& config,
                             bool planet_is_pirate,
                             std::int32_t coalition_percent,
                             std::int32_t dominators_percent,
                             std::uint32_t& seed,
                             std::int32_t money_percent) {
  WarriorBudget result;
  result.pirate = planet_is_pirate;
  const double roll = next_random_unit_float(seed);
  std::int32_t budget =
      delphi_round(remap_clamped(roll, 0.0, 1.0, 0.3, 0.5) *
                   static_cast<double>(config.max_ranger_wealth));

  if (planet_is_pirate) {
    if (budget > 800000) {
      budget = 800000;
    }
    const int combined = dominators_percent + coalition_percent;
    budget = delphi_round(remap_clamped(static_cast<double>(combined), 0.0, 100.0,
                                        static_cast<double>(budget) * 0.7,
                                        static_cast<double>(budget) * 1.2));
    if (next_random_unit_float(seed) > 0.2) {
      budget = delphi_round(
          remap_clamped(static_cast<double>(config.war_delta_win[2]), -5.0, 5.0,
                        static_cast<double>(budget) * 2.0,
                        static_cast<double>(budget) * 0.5));
    }
    budget = scale_money(budget, money_percent);
    const int kind = next_random_int_range(0, 9, seed);
    result.pirate_kind = kind <= 3 ? 1 : (kind <= 7 ? 2 : 3);
  } else {
    if (budget > 900000) {
      budget = 900000;
    }
    budget = delphi_round(remap_clamped(static_cast<double>(coalition_percent), 0.0,
                                        100.0,
                                        static_cast<double>(budget) * 1.2,
                                        static_cast<double>(budget) * 0.7));
    if (next_random_unit_float(seed) > 0.2) {
      budget = delphi_round(
          remap_clamped(static_cast<double>(config.war_delta_win[0]), -5.0, 5.0,
                        static_cast<double>(budget) * 2.0,
                        static_cast<double>(budget) * 0.5));
    }
    budget = scale_money(budget, money_percent);
  }

  result.budget = budget;
  return result;
}

} // namespace srhd::game::economy
