#include "srhd/game/galaxy/generation.hpp"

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
  return true;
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
                star.control_faction == 0 && star.constellation == -1;
  }
  check(ids_ok, "ids are 1-based without gaps");
  check(bounds_ok, "coordinates sit inside the map margins");
  check(random_ok, "random state is non-zero, coalition, no constellation");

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
  test_determinism();
  if (failures == 0) {
    std::printf("generation_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}