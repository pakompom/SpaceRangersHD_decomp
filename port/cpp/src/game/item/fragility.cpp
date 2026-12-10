#include "srhd/game/item/fragility.hpp"

#include <algorithm>
#include <cmath>

namespace srhd::game::item {
namespace {

// A module index is valid when it is 0 (none) or in 1..size.
bool module_index_valid(std::int32_t index, std::size_t size) noexcept {
  return index >= 0 && static_cast<std::size_t>(index) <= size;
}

// The per-class multiplier of a module, in the sorted MicroModuls order.
float module_class_factor(const std::vector<ModuleFragility>& modules,
                          std::int32_t index_plus_one,
                          std::size_t damage_class) noexcept {
  return modules[static_cast<std::size_t>(index_plus_one - 1)]
      .by_class[damage_class];
}

} // namespace

DamageClass classify_weapon_damage_flags(std::uint32_t flags) noexcept {
  if ((flags & k_damage_flag_missile) != 0) {
    return DamageClass::kMissile;
  }
  if ((flags & k_damage_flag_splinter) != 0) {
    return DamageClass::kSplinter;
  }
  return DamageClass::kEnergy;
}

float hull_fragility_for_class(const HullFragilityFields& hull,
                               DamageClass damage_class,
                               const HullFragilityTables& tables) noexcept {
  if (hull.hull_type < 0 || hull.hull_type >= 11) {
    return 0.0f;
  }
  if (hull.tech_level < 1 || hull.tech_level > 8) {
    return 0.0f;
  }
  if (hull.owner < 0 || hull.owner >= 8) {
    return 0.0f;
  }
  if (hull.hull_series != -1 &&
      (hull.hull_series < 0 ||
       static_cast<std::size_t>(hull.hull_series) >= tables.by_series.size())) {
    return 0.0f;
  }
  if (!module_index_valid(hull.micro_module_index, tables.modules.size()) ||
      !module_index_valid(hull.special_module_index, tables.modules.size())) {
    return 0.0f;
  }

  const std::size_t damage = static_cast<std::size_t>(damage_class);
  float result =
      tables.by_hull_type[static_cast<std::size_t>(hull.hull_type)] *
      tables.by_level[damage][static_cast<std::size_t>(hull.tech_level - 1)] *
      tables.by_owner[damage][static_cast<std::size_t>(hull.owner)];
  if (hull.pirate_built) {
    result = result * tables.by_owner[damage][7];
  }
  if (hull.micro_module_index != 0) {
    result = result *
             module_class_factor(tables.modules, hull.micro_module_index, damage);
  }
  if (hull.special_module_index != 0) {
    result = result *
             module_class_factor(tables.modules, hull.special_module_index, damage);
  }
  for (std::size_t i = 0; i < hull.extra_special_count; ++i) {
    const ExtraSpecialCount& entry = hull.extra_specials[i];
    if (entry.module_index_plus_one <= 0 ||
        static_cast<std::size_t>(entry.module_index_plus_one) >
            tables.modules.size()) {
      return 0.0f;
    }
    const float factor =
        module_class_factor(tables.modules, entry.module_index_plus_one, damage);
    if (std::fabs(factor - 1.0f) > 0.000001f) {
      if (entry.count == 1) {
        result = result * factor;
      } else {
        result = static_cast<float>(std::pow(factor, entry.count)) * result;
      }
    }
  }
  if (hull.hull_series != -1) {
    result =
        result * tables.by_series[static_cast<std::size_t>(hull.hull_series)]
                                  [damage];
  }
  return result;
}

double hull_fragility(const HullFragilityFields& hull,
                      std::uint32_t damage_flags,
                      const HullFragilityTables& tables) noexcept {
  if (damage_flags == 0) {
    float sum = 0.0f;
    for (int damage = 0; damage < 3; ++damage) {
      sum = hull_fragility_for_class(hull, static_cast<DamageClass>(damage),
                                     tables) +
            sum;
    }
    return static_cast<double>(sum / 3.0f);
  }
  return static_cast<double>(hull_fragility_for_class(
      hull, classify_weapon_damage_flags(damage_flags), tables));
}

float equipment_fragility(const EquipmentFragilityFields& item,
                          const std::vector<ModuleFragility>& modules,
                          const std::array<float, 8>& owner_durability) noexcept {
  if (item.owner < 0 || item.owner >= 8) {
    return 0.0f;
  }
  if (!module_index_valid(item.micro_module_index, modules.size()) ||
      !module_index_valid(item.special_module_index, modules.size())) {
    return 0.0f;
  }
  float result =
      1.0f / std::max(0.001f, owner_durability[static_cast<std::size_t>(item.owner)]);
  if (item.micro_module_index != 0) {
    result = result * modules[static_cast<std::size_t>(item.micro_module_index - 1)].factor;
  }
  if (item.special_module_index != 0) {
    result =
        result * modules[static_cast<std::size_t>(item.special_module_index - 1)].factor;
  }
  for (std::size_t i = 0; i < item.extra_special_count; ++i) {
    const ExtraSpecialCount& entry = item.extra_specials[i];
    if (entry.module_index_plus_one <= 0 ||
        static_cast<std::size_t>(entry.module_index_plus_one) > modules.size()) {
      return 0.0f;
    }
    const float factor =
        modules[static_cast<std::size_t>(entry.module_index_plus_one - 1)].factor;
    if (std::fabs(factor - 1.0f) > 0.000001f) {
      if (entry.count == 1) {
        result = result * factor;
      } else {
        result = static_cast<float>(std::pow(factor, entry.count)) * result;
      }
    }
  }
  return result;
}

} // namespace srhd::game::item