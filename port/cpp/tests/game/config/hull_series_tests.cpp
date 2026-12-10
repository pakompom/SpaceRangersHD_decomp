#include "srhd/game/config/hull_series.hpp"
#include "srhd/resources/config_tree.hpp"

#include <cstdio>

namespace {

int failures = 0;

void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}

using srhd::game::config::ht_transport;
using srhd::game::config::load_hull_series;
using srhd::game::config::select_hull_series;
using srhd::resources::ConfigTree;

ConfigTree make_tree() {
  ConfigTree tree;
  tree.parse_text(
      "HullType {\n"
      "  Hull10 {\n"
      "    Race = Any\n"
      "    ShipType = Any\n"
      "    Size = 80\n"
      "    Cost = 120\n"
      "    Year = 5\n"
      "    Probability = 1\n"
      "  }\n"
      "  Hull2 {\n"
      "    Race = Maloc\n"
      "    ShipType = Transport\n"
      "    Size = 100\n"
      "    Weapon = -2\n"
      "    Radar = -1\n"
      "    Year = 0\n"
      "    Probability = 1\n"
      "  }\n"
      "  HullOldfag {\n"
      "    Race = Any\n"
      "    ShipType = Any\n"
      "  }\n"
      "}\n");
  return tree;
}

void run() {
  const auto loaded = load_hull_series(make_tree());
  check(loaded.has_value(), "the HullType block loads");
  if (!loaded.has_value()) {
    return;
  }
  check(loaded->series.size() == 2, "HullOldfag is skipped");
  check(loaded->series[0].system_name == "Hull2", "series sorted by suffix");
  check(loaded->series[1].system_name == "Hull10", "numeric suffix sorts 2 < 10");
  check(loaded->series[0].allowed_owners == 0x01, "Maloc owner mask");
  check(loaded->series[0].allowed_ship_types == (1u << ht_transport),
        "Transport ship-type mask");
  check(loaded->series[0].slot_bonuses[7] == -2, "weapon slot bonus");
  check(loaded->series[0].slot_bonuses[2] == -1, "radar slot bonus");
  check(loaded->series[1].size_percent == 80, "size percent");
  check(loaded->series[1].cost_percent == 120, "cost percent");
  check(loaded->series[1].year == 5, "year");
  check(loaded->series[1].probability_weight == 1, "probability");
  check(loaded->series[1].allowed_owners == 0x1F, "Any owner mask");

  std::uint32_t seed = 123;
  const int chosen =
      select_hull_series(*loaded, 0, ht_transport, 0, 1000000, 8, seed);
  check(chosen >= 0 && chosen < 2, "a permissive series is selectable");
  check(seed != 123, "select_hull_series advances the random state");

  ConfigTree empty;
  empty.parse_text("Other {\n}\n");
  check(!load_hull_series(empty).has_value(),
        "a tree without HullType yields nullopt");
}

} // namespace

int main() {
  run();
  if (failures == 0) {
    std::printf("hull_series_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
