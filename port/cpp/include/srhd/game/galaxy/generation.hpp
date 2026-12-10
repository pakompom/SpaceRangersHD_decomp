#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace srhd::game::galaxy {

// One generated star.  G1 fills the identity, coordinates and random state; later
// slices add the system and constellation fields the plan lists.
struct GeneratedStar {
  std::uint32_t id = 0;            // 1-based, creation order
  std::u16string name;
  float x = 0.0f;                  // TStar.Position.X
  float y = 0.0f;
  std::int32_t control_faction = 0;  // TStar.ControlFaction (sfCoalition at gen)
  std::uint32_t random_state = 0;    // TStar.RandomState
  std::int32_t constellation = -1;   // index into constellations, -1 = none
};

// A generated constellation (TConstellation subset).  G2 fills the center,
// membership and a simplified symmetric adjacency; the outline geometry is not
// modelled, so area-based reassignment and the real visibility use proxies.
struct GeneratedConstellation {
  std::uint32_t id = 0;            // 1..constellation_count
  float center_x = 0.0f;
  float center_y = 0.0f;
  bool visible = false;
  std::uint8_t home_distance_tier = 3;
  std::vector<int> stars;          // star indices, AddStar order
  std::vector<int> adjacent;       // constellation indices, symmetric
};

struct GeneratedGalaxy {
  std::uint32_t generation_seed = 0;
  std::uint32_t galaxy_random_state = 0;  // final value of stream A
  std::vector<GeneratedStar> stars;
  std::vector<GeneratedConstellation> constellations;
};

// The constants `LoadConstellationsConfiguration` reads, with the shipped defaults.
struct GenerationConfig {
  std::uint32_t star_count = 73;
  std::int32_t size_x = 145;
  std::int32_t size_y = 100;
  std::uint8_t constellation_count = 20;
  std::uint8_t player_race = 2;  // oiHuman
};

// A pure, deterministic galaxy generator.  Two RNG streams drive it: stream A is
// the original Galaxy.RandomState recurrence; stream B replaces the Delphi
// System.Random the port cannot recover, with a fixed 32-bit LCG and the same call
// order, a documented divergence.  G1 lays out the stars across the map.
GeneratedGalaxy generate_galaxy(std::uint32_t seed,
                                const GenerationConfig& config);

} // namespace srhd::game::galaxy