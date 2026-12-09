#pragma once

#include <cstdint>

namespace srhd::game::combat {

enum class DamageFlag : std::uint8_t {
  kEnergy = 0,
  kSplinter = 1,
  kMissile = 2,
  kDecelerate = 3,
  kDestruct = 4,
  kDrain = 5,
  kShock = 6,
  kAcid = 7,
  kMagnetic = 8,
  kDecelerateA = 9,
  kDecelerateAEx = 10,
  kUndefendable = 11,
  kNonLethal = 12,
  kScanBonus = 13,
  kBonusToDamaged = 14,
  kMoreDrop = 15,
  kDropCargo = 16,
  kReduceEngine = 17,
  kBlockWeapon = 18,
  kDroidBlock = 19,
};

constexpr std::uint32_t damage_flag_bit(DamageFlag flag) noexcept {
  return 1u << static_cast<unsigned>(flag);
}

constexpr bool has_damage_flag(std::uint32_t flags, DamageFlag flag) noexcept {
  return (flags & damage_flag_bit(flag)) != 0;
}

constexpr void set_damage_flag(std::uint32_t& flags, DamageFlag flag) noexcept {
  flags |= damage_flag_bit(flag);
}

constexpr std::uint32_t shock_damage_flags() noexcept {
  return damage_flag_bit(DamageFlag::kEnergy) |
         damage_flag_bit(DamageFlag::kNonLethal);
}

} // namespace srhd::game::combat
