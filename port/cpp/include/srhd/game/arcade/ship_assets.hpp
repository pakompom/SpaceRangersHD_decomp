#pragma once

#include <string>

namespace srhd::game::arcade {

enum class ShipAssetRole {
  kPlayerFront,
  kPlayerBack,
  kEnemy,
  kRuins,
  kDead,
  kHit,
};

struct ShipAssetKey {
  std::string package;  // package file name, e.g. "arcade.pkg"
  std::string path;     // entry path inside the package
  bool compose = false;  // GAI requires a base + delta compose
};

// Deterministic asset selection with the W01/EXPL/HIT/arcade fallbacks.
ShipAssetKey select_ship_asset(ShipAssetRole role);

// HSAI sheet (8bpp palette frames) for a role: ships.pkg DATA/Ship/x0/x1/x2.
ShipAssetKey select_ship_hsai(ShipAssetRole role);

} // namespace srhd::game::arcade
