#include "srhd/game/economy/economy.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {

using srhd::game::economy::EconomyConfig;
using srhd::game::economy::faction_control_percent;
using srhd::game::economy::pirate_budget;
using srhd::game::economy::ranger_budget;
using srhd::game::economy::transport_budget;
using srhd::game::economy::warrior_budget;

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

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

double ref_unit(std::uint32_t& seed) {
  const std::uint32_t old = seed;
  seed = seed * 7981u + 5671u;
  if (seed == old) {
    seed = seed * 5331u + 3417u;
  }
  return static_cast<double>(seed % 10011001u) / 10011001.0;
}

std::uint32_t ref_advance(std::uint32_t seed) {
  const std::uint32_t old = seed;
  seed = seed * 7981u + 567u + seed / 7981u;
  if (seed == old) {
    seed = seed * 7281u + 517u + seed / 7181u;
  }
  return seed;
}

int ref_int(std::uint32_t& seed, int low, int high) {
  seed = ref_advance(seed);
  const int base = low < high ? low : high;
  const std::uint32_t span =
      static_cast<std::uint32_t>(low < high ? high - low + 1 : low - high + 1);
  return static_cast<int>(seed % span) + base;
}

int scale(int budget, int money_percent) {
  return delphi_round(static_cast<double>(budget) * 0.01 * money_percent);
}

void test_defaults() {
  const EconomyConfig config;
  check(config.max_ranger_wealth == 3000, "default max ranger wealth");
  check(config.average_ranger_capital == 3000, "default average capital");
  check(config.war_delta_win[0] == 0 && config.war_delta_win[1] == 0 &&
            config.war_delta_win[2] == 0,
        "default war delta win");
}

void test_hull_cost() {
  using srhd::game::economy::hull_generated_cost;
  using srhd::game::economy::round_and_truncate_to_tens;
  check(round_and_truncate_to_tens(1237.0) == 1230,
        "truncate to tens");
  const std::array<int, 11> slots{1, 1, 1, 1, 1, 1, 1, 5, 4, 1, 0};
  check(hull_generated_cost(500, 1, slots) == 19960, "hull cost level 1");
  check(hull_generated_cost(500, 8, slots) == 159720, "hull cost level 8");
  check(hull_generated_cost(250, 1, slots) == 9970, "hull cost at capacity 250");
  check(hull_generated_cost(1000, 1, slots) >
            hull_generated_cost(500, 1, slots),
        "hull cost grows with capacity");
}

void test_equipment_costs() {
  using srhd::game::economy::engine_generated_cost;
  using srhd::game::economy::fuel_tanks_generated_cost;
  using srhd::game::economy::owner_fuel_price_factor;
  using srhd::game::economy::radar_generated_cost;
  using srhd::game::economy::scanner_generated_cost;
  check(std::fabs(owner_fuel_price_factor(0) - 0.7) < 1e-9,
        "Maloc fuel price factor");
  check(std::fabs(owner_fuel_price_factor(4) - 1.3) < 1e-9,
        "Gaal fuel price factor");
  check(fuel_tanks_generated_cost(40, 1, 40, 0) == 350, "fuel cost");
  check(engine_generated_cost(40, 1, 40, 0) == 460, "engine cost");
  check(radar_generated_cost(40, 1, 40, 0) == 460, "radar cost");
  check(scanner_generated_cost(40, 1, 40, 0) == 460, "scanner cost");
  check(srhd::game::economy::repair_robot_generated_cost(40, 1, 40, 0) == 460,
        "repair robot cost");
  check(srhd::game::economy::cargo_hook_generated_cost(40, 1, 40, 0) == 460,
        "cargo hook cost");
  check(srhd::game::economy::def_generator_generated_cost(40, 1, 40, 0) == 460,
        "def generator cost");
  check(srhd::game::economy::weapon_generated_cost(40, 1, 40, 1.0, 0) == 230,
        "weapon cost");
}

void test_faction_control() {
  check(faction_control_percent(2, 4) == 50, "2 of 4 is 50 percent");
  check(faction_control_percent(3, 4) == 75, "3 of 4 is 75 percent");
  check(faction_control_percent(1, 3) == 33, "1 of 3 rounds to 33");
  check(faction_control_percent(0, 0) == 0, "zero total is zero");
}

void test_ranger() {
  EconomyConfig config;
  // current_turn < 300 uses MaxRangerWealth and draws nothing.
  std::uint32_t seed = 42;
  check(ranger_budget(config, seed, 100) == 3000, "ranger early budget");
  check(seed == 42, "ranger early draw count");

  std::uint32_t cap_seed = 7;
  config.max_ranger_wealth = 2000000;
  check(ranger_budget(config, cap_seed, 100) == 500000, "ranger cap 500000");

  config = EconomyConfig{};
  config.current_turn = 400;
  for (std::uint32_t base = 1; base <= 5; ++base) {
    std::uint32_t seed_budget = base;
    std::uint32_t seed_ref = base;
    const int budget = ranger_budget(config, seed_budget, 100);
    const double roll = ref_unit(seed_ref);
    std::int32_t expected = delphi_round(
        remap_clamped(roll, 0.0, 1.0, 0.4, 0.6) * config.max_ranger_wealth);
    expected = static_cast<std::int32_t>(
        std::min<std::int64_t>(config.average_ranger_capital, expected));
    if (expected > 500000) {
      expected = 500000;
    }
    check(budget == scale(expected, 100), "ranger late budget matches reference");
    check(seed_budget == seed_ref, "ranger late draw count");
  }
}

void test_caps_and_money() {
  EconomyConfig config;
  config.max_ranger_wealth = 2000000;

  bool transport_cap = false;
  bool pirate_cap = false;
  for (std::uint32_t base = 1; base <= 5000 && !(transport_cap && pirate_cap);
       ++base) {
    std::uint32_t s1 = base;
    if (transport_budget(config, s1, 100) == 600000) {
      transport_cap = true;
    }
    std::uint32_t s2 = base;
    if (pirate_budget(config, s2, 100) == 800000) {
      pirate_cap = true;
    }
  }
  check(transport_cap, "transport cap 600000");
  check(pirate_cap, "pirate cap 800000");

  config = EconomyConfig{};
  std::uint32_t s0 = 11;
  check(transport_budget(config, s0, 0) == 0, "money percent 0 gives 0");

  std::uint32_t s100 = 11;
  const int base100 = transport_budget(config, s100, 100);
  std::uint32_t s200 = 11;
  const int base200 = transport_budget(config, s200, 200);
  check(base200 == base100 * 2, "money percent 200 doubles");
}

void test_transport_pirate_reference() {
  EconomyConfig config;
  config.max_ranger_wealth = 250000;
  for (std::uint32_t base = 1; base <= 5; ++base) {
    {
      std::uint32_t sb = base;
      std::uint32_t sr = base;
      const int budget = transport_budget(config, sb, 100);
      const double roll = ref_unit(sr);
      int expected =
          delphi_round(remap_clamped(roll, 0.0, 1.0, 0.2, 0.4) *
                       config.max_ranger_wealth);
      if (expected > 600000) {
        expected = 600000;
      }
      check(budget == scale(expected, 100), "transport budget matches reference");
      check(sb == sr, "transport draw count");
    }
    {
      std::uint32_t sb = base;
      std::uint32_t sr = base;
      const int budget = pirate_budget(config, sb, 100);
      const double roll = ref_unit(sr);
      int expected =
          delphi_round(remap_clamped(roll, 0.0, 1.0, 0.3, 0.5) *
                       config.max_ranger_wealth);
      if (expected > 800000) {
        expected = 800000;
      }
      check(budget == scale(expected, 100), "pirate budget matches reference");
      check(sb == sr, "pirate draw count");
    }
  }
}

void test_warrior() {
  EconomyConfig config;
  config.max_ranger_wealth = 400000;
  config.war_delta_win = {1, 0, -2};

  for (std::uint32_t base = 1; base <= 5; ++base) {
    {
      std::uint32_t sb = base;
      std::uint32_t sr = base;
      const auto result = warrior_budget(config, true, 60, 30, sb, 100);
      const double roll = ref_unit(sr);
      int expected =
          delphi_round(remap_clamped(roll, 0.0, 1.0, 0.3, 0.5) *
                       config.max_ranger_wealth);
      if (expected > 800000) {
        expected = 800000;
      }
      expected = delphi_round(remap_clamped(90.0, 0.0, 100.0,
                                             expected * 0.7, expected * 1.2));
      if (ref_unit(sr) > 0.2) {
        expected = delphi_round(remap_clamped(config.war_delta_win[2], -5.0, 5.0,
                                              expected * 2.0, expected * 0.5));
      }
      const int kind = ref_int(sr, 0, 9);
      const int expected_kind = kind <= 3 ? 1 : (kind <= 7 ? 2 : 3);
      check(result.pirate && result.pirate_kind == expected_kind,
            "warrior pirate kind");
      check(result.budget == scale(expected, 100),
            "warrior pirate budget matches reference");
      check(sb == sr, "warrior pirate draw count");
    }
    {
      std::uint32_t sb = base;
      std::uint32_t sr = base;
      const auto result = warrior_budget(config, false, 70, 0, sb, 100);
      const double roll = ref_unit(sr);
      int expected =
          delphi_round(remap_clamped(roll, 0.0, 1.0, 0.3, 0.5) *
                       config.max_ranger_wealth);
      if (expected > 900000) {
        expected = 900000;
      }
      expected = delphi_round(remap_clamped(70.0, 0.0, 100.0, expected * 1.2,
                                            expected * 0.7));
      if (ref_unit(sr) > 0.2) {
        expected = delphi_round(remap_clamped(config.war_delta_win[0], -5.0, 5.0,
                                              expected * 2.0, expected * 0.5));
      }
      check(!result.pirate && result.pirate_kind == 0, "warrior coalition kind");
      check(result.budget == scale(expected, 100),
            "warrior coalition budget matches reference");
      check(sb == sr, "warrior coalition draw count");
    }
  }
}

} // namespace

int main() {
  test_defaults();
  test_faction_control();
  test_hull_cost();
  test_equipment_costs();
  test_ranger();
  test_caps_and_money();
  test_transport_pirate_reference();
  test_warrior();
  if (failures == 0) {
    std::printf("economy_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
