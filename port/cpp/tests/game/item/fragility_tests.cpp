#include "srhd/game/item/fragility.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

int failures = 0;

void check_near(double actual, double expected, double tolerance,
                const std::string& description) {
  if (std::fabs(actual - expected) > tolerance) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (got %g, expected %g)\n",
                 description.c_str(), actual, expected);
  }
}

using srhd::game::item::classify_weapon_damage_flags;
using srhd::game::item::DamageClass;
using srhd::game::item::EquipmentFragilityFields;
using srhd::game::item::equipment_fragility;
using srhd::game::item::ExtraSpecialCount;
using srhd::game::item::hull_fragility;
using srhd::game::item::HullFragilityFields;
using srhd::game::item::HullFragilityTables;
using srhd::game::item::k_damage_flag_energy;
using srhd::game::item::k_damage_flag_missile;
using srhd::game::item::k_damage_flag_splinter;
using srhd::game::item::ModuleFragility;

HullFragilityTables make_tables() {
  HullFragilityTables tables;
  for (float& value : tables.by_hull_type) {
    value = 1.0f;
  }
  tables.by_hull_type[3] = 2.0f;
  tables.by_level[0][2] = 0.5f;  // energy, tech level 3
  tables.by_level[1][2] = 0.2f;  // splinter
  tables.by_level[2][2] = 0.4f;  // missile
  tables.by_owner[0][1] = 1.5f;
  tables.by_owner[1][1] = 1.0f;
  tables.by_owner[2][1] = 1.0f;
  tables.by_owner[0][7] = 2.0f;  // pirate row
  tables.by_series.push_back({0.5f, 0.6f, 0.7f});
  ModuleFragility micro;
  micro.factor = 0.5f;
  micro.by_class = {0.5f, 0.5f, 0.5f};
  tables.modules.push_back(micro);
  ModuleFragility extra;
  extra.factor = 1.0f;
  extra.by_class = {2.0f, 2.0f, 2.0f};
  tables.modules.push_back(extra);
  return tables;
}

HullFragilityFields base_hull() {
  HullFragilityFields hull;
  hull.hull_type = 3;
  hull.tech_level = 3;
  hull.owner = 1;
  return hull;
}

void test_classify() {
  check_near(static_cast<int>(classify_weapon_damage_flags(k_damage_flag_energy)),
             static_cast<int>(DamageClass::kEnergy), 0, "energy flag");
  check_near(static_cast<int>(classify_weapon_damage_flags(k_damage_flag_splinter)),
             static_cast<int>(DamageClass::kSplinter), 0, "splinter flag");
  check_near(static_cast<int>(classify_weapon_damage_flags(k_damage_flag_missile)),
             static_cast<int>(DamageClass::kMissile), 0, "missile flag");
  check_near(static_cast<int>(classify_weapon_damage_flags(
                 k_damage_flag_splinter | k_damage_flag_missile)),
             static_cast<int>(DamageClass::kMissile), 0,
             "missile takes precedence");
}

void test_single_class() {
  const HullFragilityTables tables = make_tables();
  HullFragilityFields hull = base_hull();
  check_near(hull_fragility(hull, k_damage_flag_energy, tables), 1.5, 1e-4,
             "energy factor is 2 * 0.5 * 1.5");

  hull.pirate_built = true;
  check_near(hull_fragility(hull, k_damage_flag_energy, tables), 3.0, 1e-4,
             "pirate-built multiplies by the pirate owner row");
  hull.pirate_built = false;

  hull.micro_module_index = 1;
  check_near(hull_fragility(hull, k_damage_flag_energy, tables), 0.75, 1e-4,
             "the micro-module class factor multiplies in");
  hull.micro_module_index = 0;

  const ExtraSpecialCount extra{2, 2}; // module 2, count 2
  hull.extra_specials = &extra;
  hull.extra_special_count = 1;
  check_near(hull_fragility(hull, k_damage_flag_energy, tables), 6.0, 1e-4,
             "an extra special count raises the factor to a power");
}

void test_empty_average() {
  const HullFragilityTables tables = make_tables();
  const HullFragilityFields hull = base_hull();
  // energy 1.5, splinter 2*0.2*1 = 0.4, missile 2*0.4*1 = 0.8 -> 0.9
  check_near(hull_fragility(hull, 0, tables), 0.9, 1e-4,
             "empty flags average the three class factors");
}

void test_invalid() {
  const HullFragilityTables tables = make_tables();
  HullFragilityFields hull = base_hull();
  hull.tech_level = 0;
  check_near(hull_fragility(hull, k_damage_flag_energy, tables), 0.0, 0,
             "an out-of-range tech level answers 0");
  hull = base_hull();
  hull.micro_module_index = 5;
  check_near(hull_fragility(hull, k_damage_flag_energy, tables), 0.0, 0,
             "an out-of-range module index answers 0");
}

void test_equipment() {
  EquipmentFragilityFields item;
  item.owner = 0; // durability 0.7
  std::vector<ModuleFragility> modules;
  check_near(equipment_fragility(item, modules), 1.0 / 0.7, 1e-4,
             "equipment fragility is 1 / durability");

  ModuleFragility micro;
  micro.factor = 0.5f;
  modules.push_back(micro);
  item.micro_module_index = 1;
  check_near(equipment_fragility(item, modules), (1.0 / 0.7) * 0.5, 1e-4,
             "the module scalar factor multiplies in");
}

} // namespace

int main() {
  test_classify();
  test_single_class();
  test_empty_average();
  test_invalid();
  test_equipment();
  if (failures == 0) {
    std::printf("fragility_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}