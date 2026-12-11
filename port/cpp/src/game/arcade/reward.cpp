#include "srhd/game/arcade/reward.hpp"

namespace srhd::game::arcade {

namespace {
unsigned int next(unsigned int& state) {
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}
} // namespace

bool SimpleRewardFactory::make(const RewardInput& input, unsigned int seed,
                               RewardItem& out) const {
  unsigned int state = seed * 2654435761u + 1u;
  const int danger = input.danger > 0 ? input.danger : 60;
  if (static_cast<int>(next(state) % 100u) + 1 > danger) {
    out = RewardItem{};
    return false;
  }

  const int roll = static_cast<int>(next(state) % 100u);
  RewardItem item;
  item.item_class = roll < 45   ? RewardItemClass::kMoney
                    : roll < 75 ? RewardItemClass::kItem
                                : RewardItemClass::kWeapon;
  item.kind = item.item_class == RewardItemClass::kMoney  ? RewardKind::kMoney
              : item.item_class == RewardItemClass::kWeapon
                  ? RewardKind::kWeapon
                  : RewardKind::kItem;
  item.item_type = item.item_class == RewardItemClass::kMoney
                       ? 0
                       : item.item_class == RewardItemClass::kWeapon
                           ? 50 + static_cast<int>(next(state) % 18u)
                           : 43 + static_cast<int>(next(state) % 7u);
  item.amount = (1 + static_cast<int>(next(state) % 3u)) * 100;
  item.size = 1 + static_cast<int>(next(state) %
                                   static_cast<unsigned int>(input.max_size));
  item.level = 1 + static_cast<int>(
                       next(state) % static_cast<unsigned int>(input.max_level));
  item.cost = item.size * item.level * 250;
  out = item;
  return true;
}

} // namespace srhd::game::arcade
