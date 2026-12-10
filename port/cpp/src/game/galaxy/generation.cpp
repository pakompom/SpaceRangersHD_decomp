#include "srhd/game/galaxy/generation.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <utility>
#include <vector>

namespace srhd::game::galaxy {
namespace {

// Stream A: the Galaxy.RandomState recurrence NextRandomIntRange uses
// (aMyFunction.pas:201).  Cardinal arithmetic wraps like the original.
struct GalaxyRng {
  std::uint32_t state = 0;

  std::int32_t next_int(std::int32_t low, std::int32_t high) {
    const std::uint32_t old = state;
    state = state * 7981u + 567u + state / 7981u;
    if (state == old) {
      state = state * 7281u + 517u + state / 7181u;
    }
    const std::int32_t base = low < high ? low : high;
    const std::uint32_t span = static_cast<std::uint32_t>(
        low < high ? high - low + 1 : low - high + 1);
    return base + static_cast<std::int32_t>(state % span);
  }
};

// Stream B: a fixed 32-bit LCG standing in for the Delphi System.Random the port
// cannot reproduce from the provided sources, advanced in the same order.
struct DelphyRandom {
  std::uint32_t seed = 1;

  std::uint32_t next() { return seed = seed * 0x08088405u + 1u; }
  std::int32_t next_int(std::int32_t low, std::int32_t high) {
    const std::uint32_t span =
        static_cast<std::uint32_t>(high - low + 1);
    return low + static_cast<std::int32_t>(next() % span);
  }
};

int round_half_even(double value) {
  return static_cast<int>(std::nearbyint(value));
}

} // namespace

GeneratedGalaxy generate_galaxy(std::uint32_t seed,
                                const GenerationConfig& config) {
  GeneratedGalaxy galaxy;
  galaxy.generation_seed = seed;

  const std::uint32_t star_count =
      config.star_count == 0 ? 73u : config.star_count;
  const std::int32_t size_x = config.size_x;
  const std::int32_t size_y = config.size_y;

  // A coarse grid holds every star so the layout guarantees the minimum spacing
  // without retries: a cell wide enough that horizontal neighbours differ by at
  // least seven in X after the jitter, which also rules out the forbidden
  // |dx| < 7 && |dy| < 2 pairs.
  const int columns = 11;
  const int rows = 7;
  const int cell_count = columns * rows;
  if (static_cast<int>(star_count) > cell_count) {
    return galaxy; // not used with the shipped 73 <= 77
  }
  const int x0 = 8;
  const int x1 = size_x - 8;
  const int y0 = 5;
  const int y1 = size_y - 8;

  // Shuffle the cell indices so the stars spread out deterministically.
  std::vector<int> cells(static_cast<std::size_t>(cell_count));
  std::iota(cells.begin(), cells.end(), 0);
  DelphyRandom random;
  random.seed = seed ^ 0x9E3779B9u;
  if (random.seed == 0) {
    random.seed = 1;
  }
  for (int i = cell_count - 1; i > 0; --i) {
    const std::int32_t j = random.next_int(0, i);
    std::swap(cells[static_cast<std::size_t>(i)],
              cells[static_cast<std::size_t>(j)]);
  }

  GalaxyRng stream_a;
  stream_a.state = seed;
  galaxy.stars.reserve(star_count);
  for (std::uint32_t index = 0; index < star_count; ++index) {
    const int cell = cells[static_cast<std::size_t>(index)];
    const int column = cell % columns;
    const int row = cell / columns;
    const double center_x =
        columns == 1 ? x0 : x0 + (x1 - x0) * (static_cast<double>(column) /
                                              (columns - 1));
    const double center_y =
        rows == 1 ? y0 : y0 + (y1 - y0) * (static_cast<double>(row) / (rows - 1));
    int x = round_half_even(center_x) + random.next_int(-2, 2);
    int y = round_half_even(center_y) + random.next_int(-2, 2);
    if (x < x0) x = x0;
    if (x > x1) x = x1;
    if (y < y0) y = y0;
    if (y > y1) y = y1;

    GeneratedStar star;
    star.id = index + 1;
    star.x = static_cast<float>(x);
    star.y = static_cast<float>(y);
    star.control_faction = 0; // sfCoalition at generation
    star.random_state = static_cast<std::uint32_t>(
        stream_a.next_int(100000, 0x7FFFFFFF));
    star.generation_seed = star.random_state;
    star.constellation = -1;
    galaxy.stars.push_back(std::move(star));
  }

  // G2: twenty constellations on a 5x4 center grid.
  const int constellation_count = config.constellation_count;
  if (constellation_count > 0) {
    galaxy.constellations.resize(static_cast<std::size_t>(constellation_count));
    const int center_columns = 5;
    const int center_rows =
        (constellation_count + center_columns - 1) / center_columns;
    for (int index = 0; index < constellation_count; ++index) {
      GeneratedConstellation& constellation =
          galaxy.constellations[static_cast<std::size_t>(index)];
      constellation.id = static_cast<std::uint32_t>(index) + 1;
      const int column = index % center_columns;
      const int row = index / center_columns;
      constellation.center_x = static_cast<float>(
          center_columns == 1
              ? x0
              : x0 + (x1 - x0) * (static_cast<double>(column) /
                                  (center_columns - 1)));
      constellation.center_y = static_cast<float>(
          center_rows == 1
              ? y0
              : y0 + (y1 - y0) * (static_cast<double>(row) /
                                  (center_rows - 1)));
    }

    // Membership: the original formula, with the I >= 51 reassignment proxied by
    // "fewest stars" (largest area per star) since the port has no outline areas.
    const double reassign_threshold =
        static_cast<double>(star_count) / 1.46;
    for (std::uint32_t index = 0; index < star_count; ++index) {
      const int i = static_cast<int>(index);
      int target = 0;
      if (i == 70 || i == 71) {
        target = constellation_count - 1;
      } else {
        if (i < 65) {
          target = i % 18;
        } else {
          target = 18;
          if (i > 68) {
            target = i % (constellation_count - 1);
          }
        }
        if (static_cast<double>(i) > reassign_threshold &&
            random.next() % 1000u < 600u) {
          int fewest = 0;
          for (int c = 1; c < constellation_count; ++c) {
            if (galaxy.constellations[static_cast<std::size_t>(c)].stars.size() <
                galaxy.constellations[static_cast<std::size_t>(fewest)]
                    .stars.size()) {
              fewest = c;
            }
          }
          target = fewest;
        }
      }
      if (target < 0 || target >= constellation_count) {
        target = 0;
      }
      galaxy.stars[index].constellation = target;
      galaxy.constellations[static_cast<std::size_t>(target)].stars.push_back(i);
    }

    // Simplified symmetric adjacency: each constellation joins its two nearest
    // centers.
    std::vector<std::vector<char>> linked(
        static_cast<std::size_t>(constellation_count),
        std::vector<char>(static_cast<std::size_t>(constellation_count), 0));
    for (int c = 0; c < constellation_count; ++c) {
      std::vector<std::pair<float, int>> by_distance;
      for (int other = 0; other < constellation_count; ++other) {
        if (other == c) {
          continue;
        }
        const float dx =
            galaxy.constellations[static_cast<std::size_t>(c)].center_x -
            galaxy.constellations[static_cast<std::size_t>(other)].center_x;
        const float dy =
            galaxy.constellations[static_cast<std::size_t>(c)].center_y -
            galaxy.constellations[static_cast<std::size_t>(other)].center_y;
        by_distance.emplace_back(dx * dx + dy * dy, other);
      }
      std::stable_sort(by_distance.begin(), by_distance.end(),
                       [](const auto& left, const auto& right) {
                         return left.first < right.first;
                       });
      const int neighbours =
          std::min<int>(2, static_cast<int>(by_distance.size()));
      for (int n = 0; n < neighbours; ++n) {
        const int other = by_distance[static_cast<std::size_t>(n)].second;
        linked[static_cast<std::size_t>(c)][static_cast<std::size_t>(other)] = 1;
        linked[static_cast<std::size_t>(other)][static_cast<std::size_t>(c)] = 1;
      }
    }
    for (int c = 0; c < constellation_count; ++c) {
      for (int other = 0; other < constellation_count; ++other) {
        if (linked[static_cast<std::size_t>(c)][static_cast<std::size_t>(other)] != 0) {
          galaxy.constellations[static_cast<std::size_t>(c)].adjacent.push_back(
              other);
        }
      }
    }

  }

  // G3: planets per star (GenerateSystemContents + TPlanet.InitGenerated subset).
  const int constellation_count_g3 = config.constellation_count;
  galaxy.planets.clear();
  float max_diameter = 0.0f;
  for (std::uint32_t s = 0; s < star_count; ++s) {
    GeneratedStar& star = galaxy.stars[s];
    DelphyRandom star_rng{star.random_state == 0 ? 1u : star.random_state};
    int total_planets = 0;
    int inhabited = 0;
    const int idx = static_cast<int>(s);
    int special = 0;
    if (idx == 2) {
      total_planets = 7;
      inhabited = 0;
    } else if (idx < 5) {
      total_planets = 6;
      inhabited = 3;
    } else if (idx == 70) {
      total_planets = 3;
      inhabited = 10;  // main-pirate sentinel (InhabitedCountOrSpecialMode)
      special = 10;
    } else if (idx == 71) {
      total_planets = 5;
      inhabited = 11;  // special-star sentinel
      special = 11;
      galaxy.special_star = idx;
    } else {
      total_planets = star_rng.next_int(3, 6);
      inhabited = total_planets / 2 + star_rng.next_int(0, 1);
      if (inhabited > 2 * total_planets / 3.0) {
        inhabited = round_half_even(2.0 * total_planets / 3.0);
      }
      if (inhabited > 3) {
        inhabited = 3;
      }
    }

    // Star radius: a fallback template, the original loads it from Main.dat.
    star.system_radius = static_cast<float>(120 + star_rng.next_int(0, 80));

    int inhabited_count = inhabited;
    if (special == 10) {
      inhabited_count = 1;
    } else if (special == 11) {
      inhabited_count = std::min(3, total_planets);
    }

    for (int k = 0; k < total_planets; ++k) {
      GeneratedPlanet planet;
      planet.star = idx;
      planet.index_in_star = k;
      planet.id = static_cast<std::uint32_t>(galaxy.planets.size()) + 1u;

      // The planet seed advances stream A; InitGenerated then uses the planet's
      // own RandomState.
      const std::uint32_t planet_seed = static_cast<std::uint32_t>(
          stream_a.next_int(100000, 0x7FFFFFFF));
      DelphyRandom prng{planet_seed == 0 ? 1u : planet_seed};

      const bool is_inhabited = k < inhabited_count;
      planet.radius = static_cast<float>(
          is_inhabited ? 70 + prng.next_int(0, 50) : 40 + prng.next_int(0, 30));

      if (k == 0) {
        planet.orbit_radius = planet.radius + star.system_radius + 350.0f;
      } else {
        const GeneratedPlanet& previous =
            galaxy.planets[galaxy.planets.size() - 1];
        const double clamped =
            std::min(6.0, std::max(1.0, static_cast<double>(k)));
        const double extra =
            200.0 + std::nearbyint(200.0 - (clamped - 1.0) / 5.0 * 200.0);
        planet.orbit_radius = previous.orbit_radius + previous.radius +
                              planet.radius + static_cast<float>(extra);
      }
      planet.orbital_velocity =
          static_cast<float>(prng.next_int(0, 1) * 2 - 1) *
          static_cast<float>(4.5 - k / 2.0);
      planet.orbit_angle_degrees = prng.next_int(0, 359);

      if (!is_inhabited) {
        planet.owner = 6;  // oiUninhabited
        planet.race = 0;
      } else if (special == 10 && k == 0) {
        planet.owner = 7;  // oiPirate
        planet.race = 0;
        planet.is_main_pirate_planet = true;
        galaxy.main_pirate_planet = planet.id;
      } else {
        const int c = star.constellation;
        int race = 0;
        if (c == 0 || c == 6) {
          race = 0;  // oiMaloc
        } else if (c == 1 || c == 5) {
          race = 1;  // oiPeleng
        } else if (c == 2 || c == 7) {
          race = 2;  // oiHuman
        } else if (c == 3 || c == 8) {
          race = 3;  // oiFeyan
        } else if (c == 4 || c == 9) {
          race = 4;  // oiGaal
        } else {
          race = prng.next_int(0, 4);
        }
        planet.owner = race;
        planet.race = race;
      }

      planet.government = prng.next_int(0, 4);
      const int economy_roll = prng.next_int(1, 3);
      planet.economy = economy_roll <= 1 ? 0 : (economy_roll <= 2 ? 1 : 2);

      planet.invention_levels.fill(1);
      static const int boost_by_race[5] = {5, 6, 7, 8, 9};
      const int race_for_boost =
          planet.race >= 0 && planet.race < 5 ? planet.race : 0;
      for (int b = 0; b < boost_by_race[race_for_boost]; ++b) {
        const int track = prng.next_int(0, 19);
        if (planet.invention_levels[static_cast<std::size_t>(track)] < 3) {
          ++planet.invention_levels[static_cast<std::size_t>(track)];
        }
      }
      planet.research_level_percent = prng.next_int(20, 40);
      planet.research_level_step = prng.next_int(5, 10);

      const float diameter = static_cast<float>(
          round_half_even(planet.orbit_radius + planet.radius + 800.0) * 2);
      if (diameter > max_diameter) {
        max_diameter = diameter;
      }
      galaxy.planets.push_back(planet);
    }

    if (total_planets > 0) {
      const GeneratedPlanet& last = galaxy.planets.back();
      star.map_diameter = static_cast<std::int32_t>(
          round_half_even(last.orbit_radius + last.radius + 800.0) * 2);
    } else {
      star.map_diameter = static_cast<std::int32_t>(
          round_half_even(star.system_radius + 800.0) * 2);
    }
  }
  galaxy.map_diameter = max_diameter;

  // Home star from the player-race planet; tiers/visibility follow the home
  // constellation (visible = home or a direct neighbour).
  int home_star = -1;
  std::uint32_t home_planet = 0;
  for (const GeneratedPlanet& planet : galaxy.planets) {
    if (planet.owner == config.player_race && planet.race == config.player_race) {
      home_star = planet.star;
      home_planet = planet.id;
      break;
    }
  }
  if (home_star < 0) {
    for (const GeneratedPlanet& planet : galaxy.planets) {
      if (planet.owner != 6) {
        home_star = planet.star;
        home_planet = planet.id;
        break;
      }
    }
  }
  if (home_star < 0 && !galaxy.planets.empty()) {
    home_star = galaxy.planets.front().star;
    home_planet = galaxy.planets.front().id;
  }
  galaxy.home_star = home_star;
  galaxy.home_planet = home_planet;

  if (constellation_count_g3 > 0 && !galaxy.constellations.empty()) {
    const int home_c =
        home_star >= 0
            ? galaxy.stars[static_cast<std::size_t>(home_star)].constellation
            : 0;
    for (GeneratedConstellation& constellation : galaxy.constellations) {
      constellation.home_distance_tier = 3;
      constellation.visible = false;
    }
    if (home_c >= 0 && home_c < constellation_count_g3) {
      galaxy.constellations[static_cast<std::size_t>(home_c)]
          .home_distance_tier = 0;
      galaxy.constellations[static_cast<std::size_t>(home_c)].visible = true;
      for (const int adjacent :
           galaxy.constellations[static_cast<std::size_t>(home_c)].adjacent) {
        GeneratedConstellation& la =
            galaxy.constellations[static_cast<std::size_t>(adjacent)];
        if (la.home_distance_tier > 1) {
          la.home_distance_tier = 1;
        }
        la.visible = true;
        for (const int second : la.adjacent) {
          GeneratedConstellation& lb =
              galaxy.constellations[static_cast<std::size_t>(second)];
          if (lb.home_distance_tier > 2) {
            lb.home_distance_tier = 2;
          }
        }
      }
    }
  }

  galaxy.galaxy_random_state = stream_a.state;
  return galaxy;
}

} // namespace srhd::game::galaxy