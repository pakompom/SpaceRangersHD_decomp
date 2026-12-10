#include "srhd/game/config/hull_fragility.hpp"
#include "srhd/game/config/micro_module.hpp"
#include "srhd/resources/config_tree.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void check_near(double actual, double expected, double tolerance,
                const std::string& description) {
  if (std::fabs(actual - expected) > tolerance) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (got %g, expected %g)\n",
                 description.c_str(), actual, expected);
  }
}

using srhd::game::config::load_hull_fragility;
using srhd::game::config::load_micro_module_templates;
using srhd::resources::ConfigTree;

ConfigTree make_tree() {
  ConfigTree tree;
  tree.parse_text(
      "Items {\n"
      "  Hull {\n"
      "    mFragilityByLevelEnergy = 0.5,0.5,0.5,0.5,0.5,0.5,0.5,0.5\n"
      "    mFragilityByOwnerEnergy = 1.5,1,1,1,1,1,1,1\n"
      "    mFragilityByLevelSplinter = 0.2,0.2,0.2,0.2,0.2,0.2,0.2,0.2\n"
      "    mFragilityByOwnerSplinter = 1,1,1,1,1,1,1,1\n"
      "    mFragilityByLevelMissile = 0.4,0.4,0.4,0.4,0.4,0.4,0.4,0.4\n"
      "    mFragilityByOwnerMissile = 1,1,1,1,1,1,1,1\n"
      "    mFragilityByShipType = 1,1,1,2,1,1,1,1,1,1,1\n"
      "  }\n"
      "}\n"
      "MicroModuls {\n"
      "  1~ {\n"
      "    Name = Glass\n"
      "    Fragility = 50\n"
      "    FragilityEnergy = 120\n"
      "  }\n"
      "}\n");
  return tree;
}

void test_hull_tables() {
  const ConfigTree tree = make_tree();
  const auto tables = load_hull_fragility(tree, {});
  if (!tables.has_value()) {
    check(false, "Items.Hull yields a table");
    return;
  }
  check_near(tables->by_hull_type[3], 2.0, 1e-6, "ship type 3 factor is 2");
  check_near(tables->by_level[0][2], 0.5, 1e-6, "energy tech level 3 is 0.5");
  check_near(tables->by_level[1][2], 0.2, 1e-6, "splinter tech level 3 is 0.2");
  check_near(tables->by_level[2][2], 0.4, 1e-6, "missile tech level 3 is 0.4");
  check_near(tables->by_owner[0][0], 1.5, 1e-6, "energy owner 0 is 1.5");
  check_near(tables->by_owner[1][1], 1.0, 1e-6, "splinter owner 1 is 1.0");
}

void test_missing_block() {
  ConfigTree empty;
  check(!load_hull_fragility(empty, {}).has_value(),
        "a tree without Items.Hull yields nullopt");
}

void test_micro_module_fragility() {
  const ConfigTree tree = make_tree();
  const auto templates = load_micro_module_templates(tree);
  if (templates.size() != 1) {
    check(false, "the MicroModuls fixture has one block");
    return;
  }
  check_near(templates[0].fragility_factor, 0.5, 1e-6,
             "Fragility 50 is 0.5");
  check_near(templates[0].fragility_by_damage_class[0], 1.2, 1e-6,
             "FragilityEnergy 120 overrides to 1.2");
  check_near(templates[0].fragility_by_damage_class[1], 0.5, 1e-6,
             "FragilitySplinter falls back to Fragility");
}

} // namespace

int main() {
  test_hull_tables();
  test_missing_block();
  test_micro_module_fragility();
  if (failures == 0) {
    std::printf("hull_fragility_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}