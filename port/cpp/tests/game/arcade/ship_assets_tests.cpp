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

void maps_hsai_sheets() {
  check(select_ship_hsai(ShipAssetRole::kPlayerFront).path ==
            "DATA/Ship/x0.hai",
        "the player uses x0");
  check(select_ship_hsai(ShipAssetRole::kEnemy).path == "DATA/Ship/x1.hai",
        "the enemy uses x1");
  check(select_ship_hsai(ShipAssetRole::kRuins).path == "DATA/Ship/x2.hai",
        "ruins use x2");
  check(select_ship_hsai(ShipAssetRole::kDead).path == "DATA/Ship/x0.hai",
        "death falls back to x0");
  check(select_ship_hsai(ShipAssetRole::kHit).package == "ships.pkg",
        "sheets live in ships.pkg");
}

void is_deterministic() {
  const ShipAssetKey a = select_ship_asset(ShipAssetRole::kRuins);
  const ShipAssetKey b = select_ship_asset(ShipAssetRole::kRuins);
  check(a.path == b.path && a.package == b.package, "selection is stable");
}
} // namespace

int main() {
  maps_roles();
  maps_hsai_sheets();
  is_deterministic();
  if (failures == 0) {
    std::puts("ship_assets_tests: all checks passed");
    return 0;
  }
  return 1;
}
