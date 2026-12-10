#include "srhd/game/script_fun/bridge.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

using srhd::game::galaxy::GenerationConfig;
using srhd::game::galaxy::GeneratedGalaxy;
using srhd::game::galaxy::generate_galaxy;
using srhd::game::script_fun::apply_generated_galaxy;
using srhd::game::script_fun::ConstellationInfo;
using srhd::game::script_fun::PlanetInfo;
using srhd::game::script_fun::ScriptFunState;
using srhd::game::script_fun::StarInfo;

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

const StarInfo* star_by_handle(const ScriptFunState& state, std::uint32_t handle) {
  for (const StarInfo& star : state.stars) {
    if (star.handle == handle) {
      return &star;
    }
  }
  return nullptr;
}

const ConstellationInfo* constellation_by_handle(const ScriptFunState& state,
                                                 std::uint32_t handle) {
  for (const ConstellationInfo& constellation : state.constellations) {
    if (constellation.handle == handle) {
      return &constellation;
    }
  }
  return nullptr;
}

void run() {
  const GenerationConfig config;
  const GeneratedGalaxy galaxy = generate_galaxy(123456, config);
  ScriptFunState state;
  apply_generated_galaxy(state, galaxy);

  check(state.stars.size() == galaxy.stars.size(),
        "all stars applied");
  check(state.planets.size() == galaxy.planets.size(),
        "all planets applied");
  check(state.constellations.size() == config.constellation_count,
        "all constellations applied");

  bool star_link_ok = true;
  for (const ConstellationInfo& constellation : state.constellations) {
    for (const std::uint32_t handle : constellation.stars) {
      const StarInfo* star = star_by_handle(state, handle);
      if (star == nullptr || star->constellation != constellation.handle) {
        star_link_ok = false;
      }
    }
  }
  check(star_link_ok, "constellation stars point back at the constellation");

  bool star_reverse_ok = true;
  for (const StarInfo& star : state.stars) {
    if (star.constellation == 0) {
      star_reverse_ok = false;
      continue;
    }
    const ConstellationInfo* constellation =
        constellation_by_handle(state, star.constellation);
    if (constellation == nullptr) {
      star_reverse_ok = false;
      continue;
    }
    bool listed = false;
    for (const std::uint32_t handle : constellation->stars) {
      if (handle == star.handle) {
        listed = true;
      }
    }
    if (!listed) {
      star_reverse_ok = false;
    }
  }
  check(star_reverse_ok, "each star is listed by its constellation");

  bool adjacent_ok = true;
  for (const ConstellationInfo& constellation : state.constellations) {
    for (const std::uint32_t adjacent : constellation.adjacent) {
      const ConstellationInfo* other =
          constellation_by_handle(state, adjacent);
      if (other == nullptr) {
        adjacent_ok = false;
        continue;
      }
      bool back = false;
      for (const std::uint32_t handle : other->adjacent) {
        if (handle == constellation.handle) {
          back = true;
        }
      }
      if (!back) {
        adjacent_ok = false;
      }
    }
  }
  check(adjacent_ok, "adjacency resolves to symmetric constellation handles");

  std::size_t pirate_index = 0;
  bool have_pirate = false;
  for (std::size_t i = 0; i < galaxy.planets.size(); ++i) {
    if (galaxy.planets[i].is_main_pirate_planet) {
      pirate_index = i;
      have_pirate = true;
    }
  }
  check(have_pirate, "generator flags a main pirate planet");
  check(state.main_pirate_planet != 0 &&
            have_pirate &&
            state.planets[pirate_index].handle == state.main_pirate_planet,
        "main pirate planet carries the flag and handle");

  bool fields_ok = true;
  for (std::size_t i = 0; i < galaxy.planets.size(); ++i) {
    const PlanetInfo& info = state.planets[i];
    if (info.owner != static_cast<std::uint32_t>(galaxy.planets[i].owner) ||
        info.race != galaxy.planets[i].race ||
        std::fabs(info.orbit_radius - galaxy.planets[i].orbit_radius) > 1e-3 ||
        info.economy != galaxy.planets[i].economy ||
        static_cast<float>(info.radius) != galaxy.planets[i].radius) {
      fields_ok = false;
    }
  }
  check(fields_ok, "planet owner/race/orbit/economy copied");

  bool star_fields_ok = true;
  for (std::size_t i = 0; i < galaxy.stars.size(); ++i) {
    if (state.stars[i].random_state != galaxy.stars[i].random_state ||
        state.stars[i].control_faction != galaxy.stars[i].control_faction ||
        state.stars[i].generation_seed != galaxy.stars[i].generation_seed ||
        state.stars[i].map_diameter != galaxy.stars[i].map_diameter) {
      star_fields_ok = false;
    }
  }
  check(star_fields_ok, "star random state and faction copied");
}

} // namespace

int main() {
  run();
  if (failures == 0) {
    std::printf("bridge_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
