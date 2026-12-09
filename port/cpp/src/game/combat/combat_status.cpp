#include "srhd/game/combat/combat_status.hpp"

#include <algorithm>

namespace srhd::game::combat {
namespace {

std::size_t type_index(CombatStatusEffectType type) noexcept {
  return static_cast<std::size_t>(type);
}

float hull_denominator(CombatStatusEffectType type,
                       const StatusHullContext& hull) noexcept {
  const std::size_t index = type_index(type);
  return 1.0f + (hull.hull_weight /
                     (hull.hull_base_size * hull.equipment_size_factor) -
                 1.0f) *
                    (hull.hull_factors[index] * 0.5f);
}

} // namespace

float status_decay_amount(CombatStatusEffectType type, float strength,
                          const StatusDecayContext& context) noexcept {
  float amount = 0.0f;
  switch (type) {
  case CombatStatusEffectType::kShock:
    amount = 0.1f * strength + 5.0f;
    for (int i = 0; i < context.hull_artefact_count; ++i) {
      amount *= context.hull_artefact_decay_factor +
                (context.hull_artefact_boosted
                     ? context.hull_artefact_boost_decay
                     : 0.0f);
    }
    if (context.kling_type_zero) amount *= 2.0f;
    break;
  case CombatStatusEffectType::kAcid:
    amount = 0.2f;
    if (context.repair_robot_usable) amount += 0.2f;
    for (int i = 0; i < context.droid_artefact_count; ++i) {
      amount *= context.droid_artefact_decay_factor +
                (context.droid_artefact_boosted
                     ? context.droid_artefact_boost_decay
                     : 0.0f);
    }
    if (context.kling_type_zero) amount *= 2.0f;
    break;
  case CombatStatusEffectType::kMagnetic:
    amount = 0.1f * strength + 5.0f;
    if (context.kling_type_zero) amount *= 2.0f;
    break;
  case CombatStatusEffectType::kWeaponBlock:
  case CombatStatusEffectType::kDroidBlock:
    amount = strength + 1.0f;
    break;
  case CombatStatusEffectType::kBWBuff:
    amount = 0.05f * strength + 0.5f;
    break;
  case CombatStatusEffectType::kBWRepairDebuff:
    amount = 0.01f * strength + 25.0f;
    break;
  }
  return amount;
}

int CombatStatusEffects::find(CombatStatusEffectType type) const noexcept {
  for (std::size_t i = 0; i < effects_.size(); ++i) {
    if (effects_[i].type == type) return static_cast<int>(i);
  }
  return -1;
}

float CombatStatusEffects::get_strength(
    CombatStatusEffectType type) const noexcept {
  const int index = find(type);
  return index >= 0 ? effects_[static_cast<std::size_t>(index)].strength : 0.0f;
}

std::int32_t CombatStatusEffects::get_source_id(
    CombatStatusEffectType type) const noexcept {
  const int index = find(type);
  return index >= 0
             ? effects_[static_cast<std::size_t>(index)].source_ship_id
             : 0;
}

void CombatStatusEffects::add_status(CombatStatusEffectType type,
                                     float strength,
                                     std::int32_t source_ship_id,
                                     const StatusHullContext& hull) {
  const float denominator = hull_denominator(type, hull);
  const int index = find(type);
  if (index >= 0) {
    CombatStatusEffect& entry = effects_[static_cast<std::size_t>(index)];
    const float accumulation =
        1.0f + hull.accumulation_factors[type_index(type)] * entry.strength;
    entry.strength += strength / denominator / accumulation;
    entry.source_ship_id = source_ship_id;
  } else {
    CombatStatusEffect entry;
    entry.type = type;
    entry.strength = strength / denominator;
    entry.source_ship_id = source_ship_id;
    effects_.push_back(entry);
  }
}

bool CombatStatusEffects::reduce_status(CombatStatusEffectType type,
                                        float amount) noexcept {
  const int index = find(type);
  if (index < 0) return false;
  CombatStatusEffect& entry = effects_[static_cast<std::size_t>(index)];
  entry.strength -= amount;
  if (entry.strength < 0.0f) {
    effects_.erase(effects_.begin() + index);
    return true;
  }
  return false;
}

void CombatStatusEffects::decay_status(
    const StatusDecayContext& context) noexcept {
  for (std::size_t i = effects_.size(); i > 0; --i) {
    const std::size_t index = i - 1;
    CombatStatusEffect& entry = effects_[index];
    entry.strength -=
        status_decay_amount(entry.type, entry.strength, context);
    if (entry.strength < 0.0f) {
      effects_.erase(effects_.begin() + static_cast<std::ptrdiff_t>(index));
    }
  }
}

void CombatStatusEffects::clear() noexcept { effects_.clear(); }

void apply_statuses_from_damage(CombatStatusEffects& effects,
                                const DamageStatusInput& input,
                                const StatusHullContext& hull) {
  const std::uint32_t flags = input.damage_flags;
  if (input.scanner_effects &&
      has_damage_flag(flags, DamageFlag::kBlockWeapon)) {
    effects.add_status(CombatStatusEffectType::kWeaponBlock, 0.1f,
                       input.source_ship_id, hull);
  }
  if (input.scanner_effects &&
      has_damage_flag(flags, DamageFlag::kDroidBlock)) {
    effects.add_status(CombatStatusEffectType::kDroidBlock, 0.1f,
                       input.source_ship_id, hull);
  }
  if (has_damage_flag(flags, DamageFlag::kShock)) {
    effects.add_status(CombatStatusEffectType::kShock,
                       input.adjusted_damage * (input.is_kling ? 0.12f : 0.2f),
                       input.source_ship_id, hull);
  }
  if (has_damage_flag(flags, DamageFlag::kAcid) &&
      input.hull_armor > effects.get_strength(CombatStatusEffectType::kAcid)) {
    effects.add_status(CombatStatusEffectType::kAcid,
                       input.is_kling ? 0.66f : 1.0f, input.source_ship_id,
                       hull);
  }
  if (has_damage_flag(flags, DamageFlag::kMagnetic)) {
    const int damage_and_armor =
        std::max(0, input.raw_damage + input.effective_armor);
    effects.add_status(CombatStatusEffectType::kMagnetic,
                       (input.is_kling ? 0.07f : 0.1f) +
                           damage_and_armor *
                               (input.is_kling ? 0.075f : 0.05f),
                       input.source_ship_id, hull);
  }
}

} // namespace srhd::game::combat
