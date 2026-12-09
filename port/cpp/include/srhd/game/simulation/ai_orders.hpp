#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "srhd/game/simulation/types.hpp"

namespace srhd::game::simulation {

struct FlightMoveInput {
  int system_radius = 0;
  int map_diameter = 0;
  std::uint32_t seed = 0;
};

struct PointRoll {
  Point point;
  std::uint32_t seed = 0;
};

struct OrbitRoll {
  Point point;
  double angle_degrees = 0.0;
  std::uint32_t seed = 0;
};

PointRoll choose_random_free_flight_move(const FlightMoveInput& input) noexcept;

OrbitRoll choose_pirate_planet_orbit(double orbit_radius,
                                     std::uint32_t seed) noexcept;

PointRoll warrior_random_patrol(std::uint32_t seed) noexcept;

bool is_home_patrol_turn(int ship_id, int current_turn, int home_star_id,
                         int current_star_id) noexcept;

struct FollowWeapon {
  int range = 0;
  bool usable = true;
};

struct FollowState {
  ShipOrder order = ShipOrder::kNone;
  std::uint8_t mode = 0;
  std::vector<FollowWeapon> weapons;
  double collision_radius = 0.0;
  double target_collision_radius = 0.0;
  bool is_player = true;
  int map_diameter = 0;
  Point position;
  Point target_position;
  std::uint32_t ship_seed = 0;
  std::int32_t current_turn = 0;
};

std::uint8_t get_follow_mode(const FollowState& state);

std::uint8_t get_effective_follow_mode(const FollowState& state);

int calculate_follow_radius(const FollowState& state);

struct TravelInput {
  ShipOrder order = ShipOrder::kNone;
  Point position;
  Point destination;
  Point target_position;
  int speed = 0;
};

int estimate_travel_turns(const TravelInput& input) noexcept;

int estimate_travel_turns_to_point(const Point& from, const Point& to,
                                   int speed) noexcept;

struct LiberationStar {
  Faction control_faction = Faction::kCoalition;
  bool has_custom_faction = false;
  std::int32_t battle = 0;
  std::int32_t constellation_id = 0;
  Point position;
  std::vector<double> star_distances;
};

struct StarSelectionInput {
  std::vector<LiberationStar> stars;
  std::optional<Point> origin;
  Faction friendly_faction = Faction::kCoalition;
  std::uint32_t seed = 0;
};

struct StarSelectionOutcome {
  std::optional<std::size_t> star_index;
  std::uint32_t seed = 0;
};

StarSelectionOutcome select_star_for_liberation_attack(
    const StarSelectionInput& input) noexcept;

} // namespace srhd::game::simulation
