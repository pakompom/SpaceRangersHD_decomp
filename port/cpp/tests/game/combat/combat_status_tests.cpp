#include "srhd/game/combat/combat_status.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

using namespace srhd::game::combat;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void check_close(float actual, float expected, const std::string& description) {
  check(std::fabs(actual - expected) < 1e-6f, description);
}

StatusHullContext nominal_hull() {
  StatusHullContext hull;
  hull.hull_weight = 750.0f;
  hull.hull_base_size = 500.0f;
  hull.equipment_size_factor = 1.5f;
  return hull;
}

void test_find_and_source() {
  CombatStatusEffects effects;
  check(effects.find(CombatStatusEffectType::kShock) == -1, "find on empty");
  check(effects.get_strength(CombatStatusEffectType::kShock) == 0.0f,
        "strength on empty");
  check(effects.get_source_id(CombatStatusEffectType::kShock) == 0,
        "source on empty");

  effects.add_status(CombatStatusEffectType::kShock, 2.0f, 42, nominal_hull());
  check(effects.find(CombatStatusEffectType::kShock) == 0, "find shock");
  check(effects.get_strength(CombatStatusEffectType::kShock) == 2.0f,
        "shock strength");
  check(effects.get_source_id(CombatStatusEffectType::kShock) == 42,
        "shock source id");
  check(effects.find(CombatStatusEffectType::kAcid) == -1, "find missing acid");

  effects.add_status(CombatStatusEffectType::kShock, 1.0f, 0, nominal_hull());
  check(effects.size() == 1, "duplicate type replaces no entry");
  check(effects.get_strength(CombatStatusEffectType::kShock) == 3.0f,
        "repeated add accumulates");
  check(effects.get_source_id(CombatStatusEffectType::kShock) == 0,
        "zero source id clears reference");
}

void test_add_hull_factor() {
  StatusHullContext hull;
  hull.hull_weight = 1500.0f;
  hull.hull_base_size = 500.0f;
  hull.equipment_size_factor = 1.5f;

  CombatStatusEffects effects;
  effects.add_status(CombatStatusEffectType::kWeaponBlock, 1.0f, 7, hull);
  check_close(effects.get_strength(CombatStatusEffectType::kWeaponBlock),
              0.869565f, "weapon block hull factor 1/1.15");
}

void test_magnetic_accumulation() {
  CombatStatusEffects effects;
  effects.add_status(CombatStatusEffectType::kMagnetic, 1.0f, 0, nominal_hull());
  effects.add_status(CombatStatusEffectType::kMagnetic, 0.1f, 0, nominal_hull());
  check_close(effects.get_strength(CombatStatusEffectType::kMagnetic) - 1.0f,
              0.090909f, "magnetic accumulation 0.1 / (1 + 0.1 * 1)");
  check_close(effects.get_strength(CombatStatusEffectType::kMagnetic),
              1.090909f, "magnetic resulting strength");
}

void test_reduce_and_zero_strength() {
  CombatStatusEffects effects;
  effects.add_status(CombatStatusEffectType::kWeaponBlock, 0.0f, 0,
                     nominal_hull());
  check(effects.size() == 1, "zero-strength add creates entry");
  check(!effects.reduce_status(CombatStatusEffectType::kWeaponBlock, 0.0f),
        "reduce by zero does not remove");
  check(effects.size() == 1, "zero-strength entry preserved");
  check(effects.get_strength(CombatStatusEffectType::kWeaponBlock) == 0.0f,
        "zero strength retained");
  check(!effects.reduce_status(CombatStatusEffectType::kDroidBlock, 1.0f),
        "reduce missing type is a no-op");
  check(effects.reduce_status(CombatStatusEffectType::kWeaponBlock, 0.5f),
        "negative strength removes entry");
  check(effects.size() == 0, "removed after strength < 0");
}

void test_decay() {
  CombatStatusEffects effects;
  effects.add_status(CombatStatusEffectType::kShock, 2.0f, 0, nominal_hull());
  check_close(status_decay_amount(CombatStatusEffectType::kShock, 2.0f,
                                  StatusDecayContext{}),
              5.2f, "shock decay 0.1 * strength + 5");
  effects.decay_status(StatusDecayContext{});
  check(effects.size() == 0, "shock S=2 removed by decay");

  effects.add_status(CombatStatusEffectType::kBWBuff, 10.0f, 0, nominal_hull());
  check_close(status_decay_amount(CombatStatusEffectType::kBWBuff, 10.0f,
                                  StatusDecayContext{}),
              1.0f, "BW buff decay 0.05 * strength + 0.5");
  effects.decay_status(StatusDecayContext{});
  check_close(effects.get_strength(CombatStatusEffectType::kBWBuff), 9.0f,
              "BW buff strength after decay");

  StatusDecayContext context;
  context.hull_artefact_count = 1;
  context.hull_artefact_boosted = true;
  context.kling_type_zero = true;
  check_close(status_decay_amount(CombatStatusEffectType::kShock, 1.0f,
                                  context),
              (0.1f + 5.0f) * 2.0f * 2.0f,
              "shock decay artefact and kling modifiers");
  check_close(status_decay_amount(CombatStatusEffectType::kAcid, 0.0f,
                                  StatusDecayContext{}),
              0.2f, "acid decay base");
  check_close(status_decay_amount(CombatStatusEffectType::kMagnetic, 1.0f,
                                  StatusDecayContext{}),
              5.1f, "magnetic decay base");
  check_close(status_decay_amount(CombatStatusEffectType::kWeaponBlock, 1.0f,
                                  StatusDecayContext{}),
              2.0f, "weapon block decay");
  check_close(status_decay_amount(CombatStatusEffectType::kBWRepairDebuff,
                                  1.0f, StatusDecayContext{}),
              25.01f, "BW repair debuff decay");
}

void test_apply_statuses_from_damage() {
  CombatStatusEffects effects;
  DamageStatusInput input;
  input.damage_flags = damage_flag_bit(DamageFlag::kShock) |
                       damage_flag_bit(DamageFlag::kAcid) |
                       damage_flag_bit(DamageFlag::kMagnetic) |
                       damage_flag_bit(DamageFlag::kBlockWeapon) |
                       damage_flag_bit(DamageFlag::kDroidBlock);
  input.adjusted_damage = 10;
  input.raw_damage = 5;
  input.hull_armor = 3;
  input.effective_armor = 2;
  input.scanner_effects = false;
  input.source_ship_id = 99;

  apply_statuses_from_damage(effects, input, nominal_hull());
  check(effects.size() == 3, "scanner effects gate block statuses");
  check_close(effects.get_strength(CombatStatusEffectType::kShock), 2.0f,
              "shock strength from adjusted damage");
  check_close(effects.get_strength(CombatStatusEffectType::kAcid), 1.0f,
              "acid strength");
  check_close(effects.get_strength(CombatStatusEffectType::kMagnetic), 0.45f,
              "magnetic strength 0.1 + (damage + armor) * 0.05");
  check(effects.get_source_id(CombatStatusEffectType::kShock) == 99,
        "damage status source id");

  input.scanner_effects = true;
  input.is_kling = true;
  apply_statuses_from_damage(effects, input, nominal_hull());
  check_close(effects.get_strength(CombatStatusEffectType::kWeaponBlock), 0.1f,
              "scanner weapon block");
  check_close(effects.get_strength(CombatStatusEffectType::kDroidBlock), 0.1f,
              "scanner droid block");
  check_close(effects.get_strength(CombatStatusEffectType::kShock), 3.2f,
              "kling shock uses 0.12");
  check_close(effects.get_strength(CombatStatusEffectType::kAcid), 1.66f,
              "kling acid uses 0.66");
  check_close(effects.get_strength(CombatStatusEffectType::kMagnetic),
              1.019377f,
              "kling magnetic 0.07 + (damage + armor) * 0.075 with accumulation");

  input.damage_flags = damage_flag_bit(DamageFlag::kAcid);
  input.hull_armor = 1;
  effects.add_status(CombatStatusEffectType::kAcid, 5.0f, 0, nominal_hull());
  apply_statuses_from_damage(effects, input, nominal_hull());
  check_close(effects.get_strength(CombatStatusEffectType::kAcid), 6.66f,
              "acid not re-added when hull armor <= current strength");
}

} // namespace

int main() {
  test_find_and_source();
  test_add_hull_factor();
  test_magnetic_accumulation();
  test_reduce_and_zero_strength();
  test_decay();
  test_apply_statuses_from_damage();
  if (failures == 0) std::printf("combat_status_tests: OK\n");
  return failures == 0 ? 0 : 1;
}
