#pragma once

#include "srhd/game/arcade/world.hpp"

namespace srhd::game::arcade {

enum class RewardItemClass { kMoney, kItem, kWeapon, kHull };

struct RewardItem {
  RewardKind kind = RewardKind::kNone;
  int amount = 0;
  RewardItemClass item_class = RewardItemClass::kMoney;
  int item_type = 0;
  int size = 1;
  int level = 1;
  int cost = 0;
};

struct RewardInput {
  int living_enemies = 0;
  int danger = 0;
  int max_size = 5;
  int max_level = 5;
};

// Turns a completed-battle roll into a concrete reward item.
class RewardFactory {
 public:
  virtual ~RewardFactory() = default;
  virtual bool make(const RewardInput& input, unsigned int seed,
                    RewardItem& out) const = 0;
};

// Deterministic stand-in until the full script item generators are ported.
class SimpleRewardFactory : public RewardFactory {
 public:
  bool make(const RewardInput& input, unsigned int seed,
            RewardItem& out) const override;
};

} // namespace srhd::game::arcade
