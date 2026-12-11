#include "srhd/game/arcade/ship_assets.hpp"

#include <cstdio>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}
using namespace srhd::game::arcade;

void maps_roles() {
  const ShipAssetKey front = select_ship_asset(ShipAssetRole::kPlayerFront);
  check(front.package == "arcade.pkg" && front.path == "DATA/AB/W01_F.GAI",
        "the player uses W01_F");
  check(!front.compose, "W01_F is a single-frame GAI");
  const ShipAssetKey back = select_ship_asset(ShipAssetRole::kPlayerBack);
  check(back.path == "DATA/AB/W01_S.GAI", "the back view uses W01_S");
  const ShipAssetKey enemy = select_ship_asset(ShipAssetRole::kEnemy);
  check(enemy.package == "ships.pkg" &&
            enemy.path == "DATA/Ship/FighterSwarm.gai",
        "the enemy uses FighterSwarm");
  check(select_ship_asset(ShipAssetRole::kDead).path ==
            "DATA/AB/EXPL0_F.GAI",
        "death uses the explosion");
  check(select_ship_asset(ShipAssetRole::kHit).path == "DATA/AB/HIT00_F.GAI",
        "hits use HIT00");
}

void is_deterministic() {
  const ShipAssetKey a = select_ship_asset(ShipAssetRole::kRuins);
  const ShipAssetKey b = select_ship_asset(ShipAssetRole::kRuins);
  check(a.path == b.path && a.package == b.package, "selection is stable");
}
} // namespace

int main() {
  maps_roles();
  is_deterministic();
  if (failures == 0) {
    std::puts("ship_assets_tests: all checks passed");
    return 0;
  }
  return 1;
}
