#include "srhd/game/arcade/ship_assets.hpp"

namespace srhd::game::arcade {

ShipAssetKey select_ship_asset(ShipAssetRole role) {
  switch (role) {
    case ShipAssetRole::kPlayerFront:
      return {"arcade.pkg", "DATA/AB/W01_F.GAI", false};
    case ShipAssetRole::kPlayerBack:
      return {"arcade.pkg", "DATA/AB/W01_S.GAI", false};
    case ShipAssetRole::kEnemy:
      return {"ships.pkg", "DATA/Ship/FighterSwarm.gai", false};
    case ShipAssetRole::kRuins:
      return {"ships.pkg", "DATA/Ship/FighterSwarm.gai", false};
    case ShipAssetRole::kDead:
      return {"arcade.pkg", "DATA/AB/EXPL0_F.GAI", false};
    case ShipAssetRole::kHit:
      return {"arcade.pkg", "DATA/AB/HIT00_F.GAI", false};
  }
  return {"arcade.pkg", "DATA/AB/W01_F.GAI", false};
}

ShipAssetKey select_ship_hsai(ShipAssetRole role) {
  switch (role) {
    case ShipAssetRole::kPlayerFront:
    case ShipAssetRole::kPlayerBack:
    case ShipAssetRole::kDead:
    case ShipAssetRole::kHit:
      return {"ships.pkg", "DATA/Ship/x0.hai", false};
    case ShipAssetRole::kEnemy:
      return {"ships.pkg", "DATA/Ship/x1.hai", false};
    case ShipAssetRole::kRuins:
      return {"ships.pkg", "DATA/Ship/x2.hai", false};
  }
  return {"ships.pkg", "DATA/Ship/x0.hai", false};
}

} // namespace srhd::game::arcade
