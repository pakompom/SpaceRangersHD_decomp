#pragma once

#include "srhd/game/combat/combat_flags.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace srhd::game::combat {

enum class CombatStatusEffectType : std::uint8_t {
  kShock = 0,
  kAcid = 1,
  kMagnetic = 2,
  kWeaponBlock = 3,
  kDroidBlock = 4,
  kBWBuff = 5,
  kBWRepairDebuff = 6,
};

struct CombatStatusEffect {
  CombatStatusEffectType type = CombatStatusEffectType::kShock;
  float strength = 0.0f;
  std::int32_t source_ship_id = 0;
};

struct StatusHullContext {
  float hull_weight = 0.0f;
  float hull_base_size = 500.0f;
  float equipment_size_factor = 1.5f;
  std::array<float, 7> hull_factors{{1.0f, 1.0f, 1.0f, 0.3f, 0.3f, 0.0f, 0.0f}};
  std::array<float, 7> accumulation_factors{{0.0f, 0.0f, 0.1f, 0.0f, 0.0f, 0.025f, 0.0f}};
};

struct StatusDecayContext {
  int hull_artefact_count = 0;
  float hull_artefact_decay_factor = 1.5f;
  float hull_artefact_boost_decay = 0.5f;
  bool hull_artefact_boosted = false;
  int droid_artefact_count = 0;
  float droid_artefact_decay_factor = 1.5f;
  float droid_artefact_boost_decay = 0.5f;
  bool droid_artefact_boosted = false;
  bool repair_robot_usable = false;
  bool kling_type_zero = false;
};

float status_decay_amount(CombatStatusEffectType type, float strength,
                          const StatusDecayContext& context) noexcept;

class CombatStatusEffects {
public:
  int find(CombatStatusEffectType type) const noexcept;
  float get_strength(CombatStatusEffectType type) const noexcept;
  std::int32_t get_source_id(CombatStatusEffectType type) const noexcept;

  void add_status(CombatStatusEffectType type, float strength,
                  std::int32_t source_ship_id, const StatusHullContext& hull);
  bool reduce_status(CombatStatusEffectType type, float amount) noexcept;
  void decay_status(const StatusDecayContext& context) noexcept;
  void clear() noexcept;

  std::size_t size() const noexcept { return effects_.size(); }
  const CombatStatusEffect& at(std::size_t index) const noexcept {
    return effects_[index];
  }

private:
  std::vector<CombatStatusEffect> effects_;
};

struct DamageStatusInput {
  std::uint32_t damage_flags = 0;
  int adjusted_damage = 0;
  int raw_damage = 0;
  int hull_armor = 0;
  int effective_armor = 0;
  bool scanner_effects = false;
  bool is_kling = false;
  std::int32_t source_ship_id = 0;
};

void apply_statuses_from_damage(CombatStatusEffects& effects,
                                const DamageStatusInput& input,
                                const StatusHullContext& hull);

} // namespace srhd::game::combat
