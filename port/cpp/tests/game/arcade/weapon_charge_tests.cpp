#include "srhd/game/arcade/world.hpp"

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

void computes_charge() {
  check(weapon_charge(800, 800) == 1.0, "full ammo is a full charge");
  check(weapon_charge(400, 800) == 0.5, "half ammo is half charge");
  check(weapon_charge(0, 800) == 0.0, "empty ammo is an empty charge");
  check(weapon_charge(-5, 800) == 0.0, "negative ammo is empty");
  check(weapon_charge(900, 800) == 1.0, "overfull ammo is clamped");
  check(weapon_charge(10, 0) == 0.0, "a zero capacity is empty");
  check(weapon_charge(1, 3) > 0.33 && weapon_charge(1, 3) < 0.34,
        "the charge is a ratio");
}
} // namespace

int main() {
  computes_charge();
  if (failures == 0) {
    std::puts("weapon_charge_tests: all checks passed");
    return 0;
  }
  return 1;
}
