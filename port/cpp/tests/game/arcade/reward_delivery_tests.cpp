#include "srhd/game/arcade/reward_delivery.hpp"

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
namespace script_fun = srhd::game::script_fun;

void delivers_money() {
  script_fun::ScriptFunState state;
  const std::uint32_t ship = state.AddShip(u"Player");
  RewardItem item;
  item.kind = RewardKind::kMoney;
  item.item_class = RewardItemClass::kMoney;
  item.amount = 300;
  const RewardDelivery result = deliver_reward(state, ship, item);
  check(result.delivered, "money is delivered");
  check(result.item_handle == 0, "money has no item handle");
  check(state.ShipFor(ship)->money == 300, "money is added to the ship");
  check(state.ShipFor(ship)->inventory.empty(), "money adds no item");
}

void delivers_item_and_weapon() {
  script_fun::ScriptFunState state;
  const std::uint32_t ship = state.AddShip(u"Player");
  RewardItem item;
  item.kind = RewardKind::kItem;
  item.item_class = RewardItemClass::kItem;
  item.item_type = 45;
  item.size = 3;
  item.level = 2;
  item.cost = 1500;
  const RewardDelivery result = deliver_reward(state, ship, item);
  check(result.delivered && result.item_handle != 0, "item is delivered");
  check(state.ShipFor(ship)->inventory.size() == 1, "item enters the inventory");
  check(state.ShipFor(ship)->inventory.front() == result.item_handle,
        "the inventory stores the handle");
  const auto* object = state.ItemObjectFor(result.item_handle);
  check(object != nullptr, "the item object resolves");
  check(object->weight == 3 && object->level == 2 && object->cost == 1500,
        "weight, level and cost are copied");

  RewardItem weapon;
  weapon.kind = RewardKind::kWeapon;
  weapon.item_class = RewardItemClass::kWeapon;
  weapon.item_type = 52;
  const RewardDelivery shot = deliver_reward(state, ship, weapon);
  check(shot.delivered, "weapon is delivered");
  check(state.ItemObjectFor(shot.item_handle)->cls ==
            script_fun::ScriptItemClass::kWeapon,
        "weapon class is kept");
  check(state.ShipFor(ship)->inventory.size() == 2, "both items are kept");
}

void unknown_ship_is_refused() {
  script_fun::ScriptFunState state;
  RewardItem item;
  item.kind = RewardKind::kMoney;
  item.amount = 10;
  const RewardDelivery result = deliver_reward(state, 999u, item);
  check(!result.delivered, "an unknown ship refuses the reward");
}
} // namespace

int main() {
  delivers_money();
  delivers_item_and_weapon();
  unknown_ship_is_refused();
  if (failures == 0) {
    std::puts("reward_delivery_tests: all checks passed");
    return 0;
  }
  return 1;
}
