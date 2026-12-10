#include "srhd/game/galaxy/generation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

using srhd::game::galaxy::generate_galaxy;
using srhd::game::galaxy::GeneratedGalaxy;
using srhd::game::galaxy::GeneratedPlanet;
using srhd::game::galaxy::GenerationConfig;

bool same_galaxy(const GeneratedGalaxy& a, const GeneratedGalaxy& b) {
  if (a.stars.size() != b.stars.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.stars.size(); ++i) {
    if (a.stars[i].id != b.stars[i].id || a.stars[i].x != b.stars[i].x ||
        a.stars[i].y != b.stars[i].y ||
        a.stars[i].random_state != b.stars[i].random_state) {
      return false;
    }
  }
  if (a.constellations.size() != b.constellations.size() ||
      a.planets.size() != b.planets.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.planets.size(); ++i) {
    if (a.planets[i].id != b.planets[i].id ||
        a.planets[i].orbit_radius != b.planets[i].orbit_radius ||
        a.planets[i].owner != b.planets[i].owner ||
        a.planets[i].race != b.planets[i].race ||
        a.planets[i].orbit_angle_degrees != b.planets[i].orbit_angle_degrees) {
      return false;
    }
  }
  return a.home_star == b.home_star && a.home_planet == b.home_planet &&
         a.special_star == b.special_star &&
         a.main_pirate_planet == b.main_pirate_planet &&
         a.map_diameter == b.map_diameter &&
         a.galaxy_random_state == b.galaxy_random_state;
}

void test_layout() {
  const GenerationConfig config;
  const GeneratedGalaxy galaxy = generate_galaxy(12345, config);
  check(galaxy.stars.size() == 73, "seventy-three stars");
  check(galaxy.generation_seed == 12345, "the seed is kept");

  const int x0 = 8, x1 = config.size_x - 8, y0 = 5, y1 = config.size_y - 8;
  bool ids_ok = true;
  bool bounds_ok = true;
  bool random_ok = true;
  for (std::size_t i = 0; i < galaxy.stars.size(); ++i) {
    const auto& star = galaxy.stars[i];
    ids_ok = ids_ok && star.id == i + 1;
    bounds_ok = bounds_ok && star.x >= x0 && star.x <= x1 && star.y >= y0 &&
                star.y <= y1;
    random_ok = random_ok && star.random_state != 0 &&
                star.control_faction == 0;
  }
  check(ids_ok, "ids are 1-based without gaps");
  check(bounds_ok, "coordinates sit inside the map margins");
  check(random_ok, "random state is non-zero and coalition-owned");

  bool spacing_ok = true;
  bool forbidden_ok = true;
  for (std::size_t i = 0; i < galaxy.stars.size(); ++i) {
    for (std::size_t j = i + 1; j < galaxy.stars.size(); ++j) {
      const double dx = galaxy.stars[i].x - galaxy.stars[j].x;
      const double dy = galaxy.stars[i].y - galaxy.stars[j].y;
      if (dx * dx + dy * dy < 16.0) {
        spacing_ok = false;
      }
      if (std::fabs(dx) < 7.0 && std::fabs(dy) < 2.0) {
        forbidden_ok = false;
      }
    }
  }
  check(spacing_ok, "stars are at least four units apart");
  check(forbidden_ok, "no |dx|<7 && |dy|<2 pairs");
}

void test_constellations() {
  const GenerationConfig config;
  const GeneratedGalaxy galaxy = generate_galaxy(12345, config);
  check(galaxy.constellations.size() == config.constellation_count,
        "twenty constellations");

  bool partition_ok = true;
  std::vector<int> seen(galaxy.stars.size(), 0);
  for (std::size_t c = 0; c < galaxy.constellations.size(); ++c) {
    for (const int star : galaxy.constellations[c].stars) {
      if (star < 0 || static_cast<std::size_t>(star) >= galaxy.stars.size()) {
        partition_ok = false;
        continue;
      }
      ++seen[static_cast<std::size_t>(star)];
      if (galaxy.stars[static_cast<std::size_t>(star)].constellation !=
          static_cast<int>(c)) {
        partition_ok = false;
      }
    }
  }
  for (const int count : seen) {
    if (count != 1) {
      partition_ok = false;
    }
  }
  check(partition_ok, "every star belongs to exactly one constellation");

  bool adjacency_ok = true;
  for (std::size_t c = 0; c < galaxy.constellations.size(); ++c) {
    for (const int other : galaxy.constellations[c].adjacent) {
      if (other < 0 ||
          static_cast<std::size_t>(other) >= galaxy.constellations.size() ||
          other == static_cast<int>(c)) {
        adjacency_ok = false;
        continue;
      }
      const auto& back = galaxy.constellations[static_cast<std::size_t>(other)].adjacent;
      if (std::find(back.begin(), back.end(), static_cast<int>(c)) == back.end()) {
        adjacency_ok = false;
      }
    }
  }
  check(adjacency_ok, "adjacency is symmetric and excludes self");

  bool tier_ok = true;
  for (const auto& constellation : galaxy.constellations) {
    if (constellation.home_distance_tier > 3) {
      tier_ok = false;
    }
    if (constellation.visible != (constellation.home_distance_tier <= 1)) {
      tier_ok = false;
    }
  }
  check(tier_ok, "tiers are 0..3 and visibility covers the home tier 0 and 1");

  check(!galaxy.stars.empty() && galaxy.stars[70].constellation == 19 &&
            galaxy.stars[71].constellation == 19,
        "stars 70 and 71 land in the hidden constellation 19");
}

void test_planets() {
  const GenerationConfig config;
  const GeneratedGalaxy galaxy = generate_galaxy(12345, config);

  std::vector<int> per_star(galaxy.stars.size(), 0);
  for (const auto& planet : galaxy.planets) {
    if (planet.star < 0 ||
        static_cast<std::size_t>(planet.star) >= per_star.size()) {
      check(false, "planet star index valid");
      return;
    }
    ++per_star[static_cast<std::size_t>(planet.star)];
  }

  bool counts_ok = true;
  for (std::size_t s = 0; s < per_star.size(); ++s) {
    const int count = per_star[s];
    int expected = -1;
    if (s == 2) {
      expected = 7;
    } else if (s < 5) {
      expected = 6;
    } else if (s == 70) {
      expected = 3;
    } else if (s == 71) {
      expected = 5;
    }
    if (expected >= 0 && count != expected) {
      counts_ok = false;
    }
    if (expected < 0 && (count < 3 || count > 6)) {
      counts_ok = false;
    }
  }
  check(counts_ok, "planet counts follow the per-index table");

  bool orbit_ok = true;
  bool angle_ok = true;
  bool velocity_ok = true;
  bool ranges_ok = true;
  bool science_ok = true;
  float last_orbit = -1.0f;
  int current_star = -1;
  const GeneratedPlanet* last_planet = nullptr;
  for (const auto& planet : galaxy.planets) {
    if (planet.star != current_star) {
      current_star = planet.star;
      last_orbit = -1.0f;
    }
    if (planet.orbit_radius <= last_orbit) {
      orbit_ok = false;
    }
    last_orbit = planet.orbit_radius;
    last_planet = &planet;
    if (planet.orbit_angle_degrees < 0 || planet.orbit_angle_degrees > 359) {
      angle_ok = false;
    }
    if (std::fabs(planet.orbital_velocity) > 4.5f + 1e-4f) {
      velocity_ok = false;
    }
    if (planet.owner < 0 || planet.owner > 7 || planet.race < 0 ||
        planet.race > 4 || planet.economy < 0 || planet.economy > 2) {
      ranges_ok = false;
    }
    if (planet.owner == 6 && planet.race != 0) {
      ranges_ok = false;
    }
    for (const auto level : planet.invention_levels) {
      if (level < 1 || level > 3) {
        science_ok = false;
      }
    }
  }
  check(orbit_ok, "orbit radius strictly increases within a star");
  check(angle_ok, "orbit angle is 0..359");
  check(velocity_ok, "orbital velocity magnitude is at most 4.5");
  check(ranges_ok, "owner/race/economy in range; uninhabited has race 0");
  check(science_ok, "invention levels are 1..3");

  bool pirate_ok = false;
  for (const auto& planet : galaxy.planets) {
    if (planet.id == galaxy.main_pirate_planet) {
      pirate_ok = planet.is_main_pirate_planet && planet.star == 70;
    }
  }
  check(pirate_ok, "main pirate planet is flagged and on star 70");

  bool home_ok = false;
  if (galaxy.home_star >= 0 &&
      static_cast<std::size_t>(galaxy.home_star) < galaxy.stars.size()) {
    const int home_c = galaxy.stars[static_cast<std::size_t>(galaxy.home_star)]
                           .constellation;
    if (home_c >= 0 &&
        static_cast<std::size_t>(home_c) < galaxy.constellations.size()) {
      home_ok = galaxy.constellations[static_cast<std::size_t>(home_c)]
                    .home_distance_tier == 0 &&
                galaxy.constellations[static_cast<std::size_t>(home_c)]
                    .visible;
    }
  }
  check(home_ok, "home constellation is tier 0 and visible");

  float expected_diameter = 0.0f;
  current_star = -1;
  last_planet = nullptr;
  for (const auto& planet : galaxy.planets) {
    if (planet.star != current_star) {
      if (last_planet != nullptr) {
        const float d = static_cast<float>(
            std::nearbyint(last_planet->orbit_radius + last_planet->radius + 800.0) *
            2);
        if (d > expected_diameter) {
          expected_diameter = d;
        }
      }
      current_star = planet.star;
    }
    last_planet = &planet;
  }
  if (last_planet != nullptr) {
    const float d = static_cast<float>(
        std::nearbyint(last_planet->orbit_radius + last_planet->radius + 800.0) * 2);
    if (d > expected_diameter) {
      expected_diameter = d;
    }
  }
  check(std::fabs(galaxy.map_diameter - expected_diameter) < 1e-3f,
        "map diameter follows ComputeMapDiameter");

  bool per_star_diameter_ok = true;
  for (std::size_t s = 0; s < galaxy.stars.size(); ++s) {
    const GeneratedPlanet* last = nullptr;
    for (const auto& planet : galaxy.planets) {
      if (planet.star == static_cast<int>(s)) {
        last = &planet;
      }
    }
    int expected = 0;
    if (last != nullptr) {
      expected = static_cast<int>(
          std::nearbyint(last->orbit_radius + last->radius + 800.0) * 2);
    } else {
      expected = static_cast<int>(
          std::nearbyint(galaxy.stars[s].system_radius + 800.0) * 2);
    }
    if (galaxy.stars[s].map_diameter != expected) {
      per_star_diameter_ok = false;
    }
    if (galaxy.stars[s].generation_seed != galaxy.stars[s].random_state) {
      per_star_diameter_ok = false;
    }
  }
  check(per_star_diameter_ok,
        "each star's map diameter and generation seed are filled");
}

void test_determinism() {
  const GenerationConfig config;
  const GeneratedGalaxy first = generate_galaxy(777, config);
  const GeneratedGalaxy again = generate_galaxy(777, config);
  check(same_galaxy(first, again), "the same seed reproduces the galaxy");

  const GeneratedGalaxy other = generate_galaxy(778, config);
  check(!same_galaxy(first, other), "a different seed changes the galaxy");
}

} // namespace

int main() {
  test_layout();
  test_constellations();
  test_planets();
  test_determinism();
  if (failures == 0) {
    std::printf("generation_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}