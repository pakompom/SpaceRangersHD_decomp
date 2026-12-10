#include "srhd/game/script_fun/bridge.hpp"

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace srhd::game::script_fun {
namespace {

std::u16string numbered(const char16_t* prefix, std::uint32_t id) {
  std::u16string out(prefix);
  const std::string digits = std::to_string(id);
  for (const char digit : digits) {
    out.push_back(static_cast<char16_t>(digit));
  }
  return out;
}

} // namespace

void apply_generated_galaxy(ScriptFunState& state,
                            const galaxy::GeneratedGalaxy& galaxy) {
  std::vector<std::uint32_t> star_handles;
  star_handles.reserve(galaxy.stars.size());
  for (const galaxy::GeneratedStar& star : galaxy.stars) {
    const std::uint32_t handle =
        state.AddStar(numbered(u"Star ", star.id),
                      static_cast<std::int32_t>(std::lround(star.x)),
                      static_cast<std::int32_t>(std::lround(star.y)));
    StarInfo& info = state.stars.back();
    info.random_state = star.random_state;
    info.generation_seed = star.generation_seed;
    info.map_diameter = star.map_diameter;
    info.control_faction = star.control_faction;
    star_handles.push_back(handle);
  }

  std::vector<std::uint32_t> planet_handles;
  planet_handles.reserve(galaxy.planets.size());
  for (const galaxy::GeneratedPlanet& planet : galaxy.planets) {
    const std::uint32_t handle =
        state.AddPlanet(numbered(u"Planet ", planet.id));
    PlanetInfo& info = state.planets.back();
    info.star = static_cast<std::int32_t>(
        star_handles[static_cast<std::size_t>(planet.star)]);
    info.owner = static_cast<std::uint32_t>(planet.owner);
    info.race = planet.race;
    info.orbit_radius = planet.orbit_radius;
    info.orbit_angle_degrees = planet.orbit_angle_degrees;
    info.orbital_velocity = planet.orbital_velocity;
    info.economy = planet.economy;
    info.radius = static_cast<std::int32_t>(planet.radius);
    for (std::size_t i = 0; i < info.invention_levels.size(); ++i) {
      info.invention_levels[i] =
          static_cast<std::int32_t>(planet.invention_levels[i]);
    }
    info.coalition_owned =
        ((k_planet_owner_mask_coalition >> info.owner) & 1U) != 0;
    planet_handles.push_back(handle);
    if (planet.is_main_pirate_planet) {
      state.main_pirate_planet = handle;
    }
  }

  std::vector<std::uint32_t> constellation_handles;
  constellation_handles.reserve(galaxy.constellations.size());
  for (const galaxy::GeneratedConstellation& constellation :
       galaxy.constellations) {
    constellation_handles.push_back(
        state.AddConstellation(numbered(u"Sector ", constellation.id)));
  }

  for (std::size_t c = 0; c < galaxy.constellations.size(); ++c) {
    ConstellationInfo* info =
        state.FindConstellation(static_cast<std::uint32_t>(c) + 1);
    if (info == nullptr) {
      continue;
    }
    info->visible = galaxy.constellations[c].visible;
    info->home_distance_tier = galaxy.constellations[c].home_distance_tier;
    for (const int star_index : galaxy.constellations[c].stars) {
      if (star_index >= 0 &&
          static_cast<std::size_t>(star_index) < star_handles.size()) {
        state.AssignStarToConstellation(
            constellation_handles[c],
            star_handles[static_cast<std::size_t>(star_index)]);
      }
    }
    for (const int adjacent : galaxy.constellations[c].adjacent) {
      if (adjacent >= 0 &&
          static_cast<std::size_t>(adjacent) < constellation_handles.size()) {
        info->adjacent.push_back(
            constellation_handles[static_cast<std::size_t>(adjacent)]);
      }
    }
  }
}

} // namespace srhd::game::script_fun
