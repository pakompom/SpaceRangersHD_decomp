#include "srhd/game/arcade/journey.hpp"

#include <cstdio>
#include <vector>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) { ++failures; std::fprintf(stderr, "FAIL: %s\n", what); }
}
using namespace srhd::game::arcade;

void run() {
  std::vector<ArcadeZone> zones(3);
  zones[0].kind = 5;
  zones[1].kind = 2;
  zones[2].kind = 9;
  std::vector<ArcadeZoneLink> links(2);
  links[0].first = 0; links[0].last = 1;
  links[1].first = 1; links[1].last = 2;
  ArcadeJourney journey;
  journey.build(zones, links);
  check(journey.zone_count() == 3, "the journey keeps every zone");
  check(journey.danger(1) == 2, "danger follows the zone kind");
  check(journey.next_space(0) == 1, "the lowest-danger neighbour is chosen");
  check(journey.next_space(1) == 0, "the second zone prefers the calmer side");
  check(journey.next_space(2) == 1, "the last zone steps back to 1");
  check(!ArcadeJourney::should_enter_battle(0, 7u), "zero danger is always calm");
  check(ArcadeJourney::should_enter_battle(100, 7u),
        "full danger always fights");
  check(ArcadeJourney::should_enter_battle(40, 7u) ==
            ArcadeJourney::should_enter_battle(40, 7u),
        "the battle roll is deterministic");
}
} // namespace

int main() { run(); if (failures == 0) std::printf("journey_tests: all checks passed\n"); return failures == 0 ? 0 : 1; }
