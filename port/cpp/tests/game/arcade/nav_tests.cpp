#include "srhd/game/arcade/nav.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) { ++failures; std::fprintf(stderr, "FAIL: %s\n", what); }
}
using namespace srhd::game::arcade;

void run() {
  std::vector<ArcadeZone> zones(4);
  zones[0].longitude = 0; zones[0].polar_angle = 90;
  zones[1].longitude = 10; zones[1].polar_angle = 90;
  zones[2].longitude = 20; zones[2].polar_angle = 90;
  zones[3].longitude = 180; zones[3].polar_angle = 90;  // isolated
  std::vector<ArcadeZoneLink> links(2);
  links[0].first = 0; links[0].last = 1;
  links[1].first = 1; links[1].last = 2;
  ZoneGraph graph;
  graph.build(zones, links, 1000.0);
  check(graph.zone_count() == 4, "the graph keeps every zone");
  check(graph.next_hop(0, 2) == 1, "0 reaches 2 through 1");
  check(graph.next_hop(2, 0) == 1, "2 reaches 0 through 1");
  check(graph.next_hop(0, 0) == -1, "a zone has no hop to itself");
  check(!graph.connected(0, 3), "an isolated zone is unreachable");
  check(graph.route_distance(0, 2) >
            graph.route_distance(0, 1), "the route distance adds up");
}
} // namespace

int main() { run(); if (failures == 0) std::printf("nav_tests: all checks passed\n"); return failures == 0 ? 0 : 1; }
