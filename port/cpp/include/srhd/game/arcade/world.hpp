#pragma once

#include "srhd/game/arcade/map.hpp"
#include "srhd/game/arcade/sph.hpp"

#include <array>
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

struct Weapon {
  int ammo = 800;
  int fire_interval_ticks = 30;
  int last_fire_tick = 0;
  int damage = 12;
  double projectile_speed = 12.0;
  int lifetime_ticks = 30;
  double turn_speed = 0.0;  // W01 homing, degrees per tick (0 = straight)
  int kind = 0;             // 0 straight, 1 W01, 2 W02, 3 W05
  int arm_ticks = 25;       // W02 arming delay
  double turn_delta = 0.0;  // W05 offset/5
  int max_ammo = 800;       // used by the weapon charge display
  int recharge_interval_ticks = 0;  // 0 disables ammo regeneration
  int last_recharge_tick = 0;
  bool recharge_out_of_combat_only = false;
};

enum class ObjectiveKind { kActive, kVictory, kDefeat, kReachedExit };

enum class ArcadePhase { kBattle, kVictory, kReachedExit, kDefeat };
enum class ExitReason { kNone, kZone, kVictoryExit, kBattleExit };
enum class ArcadeManeuver { kApproach, kCloseEvasion, kFlank, kReverseTurn, kFollowReverse };
enum class RewardKind { kNone, kMoney, kItem, kWeapon };

struct Reward {
  RewardKind kind = RewardKind::kNone;
  int amount = 0;
};

struct Projectile {
  SphericalState state;
  double velocity_x = 0.0;
  double velocity_y = 0.0;
  double damage = 0.0;
  int source = -1;
  double turn_speed = 0.0;
  int kind = 0;
  int phase = 0;
  int arm_tick = 0;
  double turn_delta = 0.0;
  bool disrupt = false;
  int expire_tick = 0;
  bool active = true;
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
  int disrupt_until_tick = 0;
  double health = 200.0;
  double max_health = 200.0;
  double shield = 0.0;      // optional impulse shields, 0 = none
  double max_shield = 0.0;
  double shield_regen = 0.0;   // points per tick
  int shield_regen_delay = 0;  // ticks after a hit before regeneration
  int shield_hit_tick = -1000000;
  bool shield_regen_out_of_combat_only = false;
  double collision_radius = 6.0;
  double zone_radius = 5.4;
  double gravity_scale = 1.0;
  bool gravity_enabled = false;
  bool zone_damage_enabled = false;
  bool wall_collision_enabled = false;
  bool is_player = false;
  int team = 0;
  bool alive = true;
  bool ai_enabled = false;
  ArcadeManeuver maneuver = ArcadeManeuver::kApproach;
  int maneuver_until = 0;
  double obstacle_forward = 1e20;
  double obstacle_left = 1e20;
  double obstacle_right = 1e20;
  std::array<double, 8> obstacle_distances{};
  std::array<int, 8> obstacle_levels{};
  int next_obstacle_scan_tick = 0;
  std::vector<Weapon> weapons;
  int primary_weapon = 0;
};

// Applies damage to shields first, then health; returns health damage taken.
// A tick >= 0 records shield_hit_tick for delayed regeneration.
double apply_ship_damage(Ship& ship, double damage, int tick = -1);

// Weapon charge in [0, 1] for the UI (Ammo/MaxAmmo), 0 without capacity.
double weapon_charge(int ammo, int max_ammo);

// True when the shield may regenerate on `tick`.
bool shield_regen_ready(const Ship& ship, int tick);

class World {
 public:
  explicit World(WorldConfig config = {});
  const WorldConfig& config() const noexcept { return config_; }
  std::vector<Ship>& ships() noexcept { return ships_; }
  const std::vector<Ship>& ships() const noexcept { return ships_; }
  void set_zones(std::vector<ArcadeZone> zones) { zones_ = std::move(zones); }
  std::vector<Projectile>& projectiles() noexcept { return projectiles_; }
  const std::vector<Projectile>& projectiles() const noexcept {
    return projectiles_;
  }

  // Fires the ship's primary weapon if it is ready; returns true on a shot.
  bool fire(int ship_index);

  // A9a: deterministic demo spawn (player + three AI) and simple AI/objective.
  void spawn_demo(const std::vector<ArcadeZone>& zones, unsigned int seed);
  // A9b21: clears the battle state (ships, shots, rewards) and respawns on the
  // preserved zones with a fresh deterministic seed.
  void respawn(unsigned int seed);
  int hostiles_alive(int team) const;
  ObjectiveKind objective() const;
  bool player_in_trigger_zone() const;
  void kill_ship(int index);
  // Deterministic reward tier (1..3) from an isolated RNG, independent of combat.
  static int reward_tier(unsigned int seed);
  static Reward roll_reward(unsigned int seed, int living_enemies);
  std::vector<Reward> take_rewards();
  ArcadePhase phase() const noexcept { return phase_; }
  ExitReason exit_reason() const noexcept { return exit_reason_; }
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
  void update_ai();
  void update_phase();
  double clearance_in_direction(const Ship& ship, double bearing) const;
  void repel_overlaps();
  void advance_projectiles();
  void resolve_projectile_hits();

  WorldConfig config_;
  std::vector<Ship> ships_;
  std::vector<ArcadeZone> zones_;
  std::vector<ArcadePoint> stop_points_;
  std::vector<ArcadeLine> stop_lines_;
  std::vector<Projectile> projectiles_;
  unsigned int rng_state_ = 1;
  unsigned int reward_rng_state_ = 1;
  std::vector<Reward> pending_rewards_;
  ArcadePhase phase_ = ArcadePhase::kBattle;
  ExitReason exit_reason_ = ExitReason::kNone;
  int tick_ = 0;
};

} // namespace srhd::game::arcade
