#include "srhd/game/arcade/reward_delivery.hpp"

namespace srhd::game::arcade {

namespace {
script_fun::ScriptItemClass item_class_for(RewardItemClass cls) {
  switch (cls) {
    case RewardItemClass::kWeapon:
      return script_fun::ScriptItemClass::kWeapon;
    case RewardItemClass::kHull:
      return script_fun::ScriptItemClass::kHull;
    case RewardItemClass::kItem:
    case RewardItemClass::kMoney:
      break;
  }
  return script_fun::ScriptItemClass::kGoods;
}
} // namespace

RewardDelivery deliver_reward(script_fun::ScriptFunState& state,
                              std::uint32_t ship_handle,
                              const RewardItem& item) {
  script_fun::ShipInfo* ship = state.ShipFor(ship_handle);
  if (ship == nullptr) {
    return {};
  }
  if (item.kind == RewardKind::kMoney ||
      item.item_class == RewardItemClass::kMoney) {
    ship->money += item.amount;
    return RewardDelivery{true, 0, ship->money};
  }

  const std::uint32_t handle = state.AddItemObject(
      item_class_for(item.item_class), static_cast<std::uint32_t>(item.item_type));
  if (script_fun::ScriptItemObject* object = state.ItemObjectFor(handle)) {
    object->weight = item.size;
    object->level = item.level;
    object->cost = item.cost;
  }
  ship->inventory.push_back(handle);
  return RewardDelivery{true, handle, ship->money};
}

} // namespace srhd::game::arcade
