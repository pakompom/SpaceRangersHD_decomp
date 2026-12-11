#pragma once

#include "srhd/game/arcade/map.hpp"
#include "srhd/game/arcade/sph.hpp"

#include <vector>

namespace srhd::game::arcade {

struct WorldConfig {
  double sphere_radius = 1000.0;
  double low_speed_drag = 0.007;
  double high_speed_drag = 0.18;
  double player_drift_turn_step = 1.8;
  double player_slow_turn_speed = 3.8;
  double player_fast_turn_speed = 2.5;
};

struct Ship {
  SphericalState state;
  double velocity_x = 0.0;  // arc units per tick
  double velocity_y = 0.0;
  double mass = 10.0;
  double thrust = 0.0;
  double turn_input = 0.0;
  double turn_speed = 2.0;
  double max_speed = 5.0;
  double movement_scale = 1.0;
  double speed_scale = 1.0;
  double turn_speed_scale = 1.0;
  double distance_travelled = 0.0;
  double health = 200.0;
  double max_health = 200.0;
  double collision_radius = 6.0;
  double zone_radius = 5.4;
  double gravity_scale = 1.0;
  bool gravity_enabled = false;
  bool zone_damage_enabled = false;
  bool wall_collision_enabled = false;
  bool is_player = false;
};

class World {
 public:
  explicit World(WorldConfig config = {});
  const WorldConfig& config() const noexcept { return config_; }
  std::vector<Ship>& ships() noexcept { return ships_; }
  const std::vector<Ship>& ships() const noexcept { return ships_; }
  void set_zones(std::vector<ArcadeZone> zones) { zones_ = std::move(zones); }
  void set_stop_map(std::vector<ArcadePoint> points, std::vector<ArcadeLine> lines) {
    stop_points_ = std::move(points);
    stop_lines_ = std::move(lines);
  }
  int tick() const noexcept { return tick_; }

  // TimerTakt order: UpdateState for every ship, then Advance for every ship.
  void step();

 private:
  void update_state(Ship& ship);
  void advance(Ship& ship);

  WorldConfig config_;
  std::vector<Ship> ships_;
  std::vector<ArcadeZone> zones_;
  std::vector<ArcadePoint> stop_points_;
  std::vector<ArcadeLine> stop_lines_;
  int tick_ = 0;
};

} // namespace srhd::game::arcade
