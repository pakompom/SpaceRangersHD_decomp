#pragma once

#include "srhd/game/arcade/reward.hpp"
#include "srhd/game/script_fun/script_fun.hpp"

#include <cstdint>

namespace srhd::game::arcade {

struct RewardDelivery {
  bool delivered = false;
  std::uint32_t item_handle = 0;  // 0 for money
  int money = 0;                  // the ship's money after delivery
};

// Applies a reward to the ship: money is added, items become inventory entries.
RewardDelivery deliver_reward(script_fun::ScriptFunState& state,
                              std::uint32_t ship_handle,
                              const RewardItem& item);

} // namespace srhd::game::arcade
