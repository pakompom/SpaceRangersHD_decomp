#include "srhd/game/arcade/reward.hpp"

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

void deterministic_and_bounded() {
  SimpleRewardFactory factory;
  RewardInput input;
  input.danger = 100;
  input.max_size = 5;
  input.max_level = 7;
  RewardItem a;
  RewardItem b;
  check(factory.make(input, 42u, a), "full danger always drops");
  check(factory.make(input, 42u, b), "second call drops too");
  check(a.item_class == b.item_class && a.amount == b.amount &&
            a.size == b.size && a.level == b.level && a.cost == b.cost,
        "the reward roll is deterministic");
  check(a.size >= 1 && a.size <= 5, "size stays within the profile");
  check(a.level >= 1 && a.level <= 7, "level stays within the profile");
  check(a.cost == a.size * a.level * 250, "cost follows size and level");
}

void kinds_match_class() {
  SimpleRewardFactory factory;
  RewardInput input;
  input.danger = 100;
  bool saw_money = false;
  bool saw_other = false;
  for (unsigned int seed = 1; seed < 200; ++seed) {
    RewardItem item;
    if (!factory.make(input, seed, item)) {
      continue;
    }
    const bool money = item.item_class == RewardItemClass::kMoney;
    check(!money || item.kind == RewardKind::kMoney, "money kind agrees");
    check(money || item.kind != RewardKind::kMoney, "non-money agrees");
    saw_money = saw_money || money;
    saw_other = saw_other || !money;
  }
  check(saw_money && saw_other, "the roll produces several classes");
}

void calm_still_rolls_on_danger() {
  SimpleRewardFactory factory;
  RewardInput input;
  input.danger = 1;
  int drops = 0;
  for (unsigned int seed = 1; seed < 200; ++seed) {
    RewardItem item;
    if (factory.make(input, seed, item)) {
      ++drops;
    }
  }
  check(drops < 20, "low danger rarely drops");
}
} // namespace

int main() {
  deterministic_and_bounded();
  kinds_match_class();
  calm_still_rolls_on_danger();
  if (failures == 0) {
    std::puts("reward_tests: all checks passed");
    return 0;
  }
  return 1;
}
