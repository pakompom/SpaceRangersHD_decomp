#include "srhd/game/arcade/world.hpp"

#include "srhd/game/arcade/collision.hpp"

#include <algorithm>
#include <cmath>

namespace srhd::game::arcade {
namespace {
constexpr double k_pi = 3.14159265358979323846;
double radians(double degrees) { return degrees * k_pi / 180.0; }
double degrees(double radians_value) { return radians_value * 180.0 / k_pi; }
} // namespace

World::World(WorldConfig config) : config_(config) {}

void World::update_state(Ship& ship) {
  if (ship.turn_input != 0.0) {
    const double limit = ship.turn_speed * ship.turn_speed_scale;
    const double turn = ship.turn_input < -limit
                            ? -limit
                            : (ship.turn_input > limit ? limit : ship.turn_input);
    ship.state.bearing = wrap_heading(ship.state.bearing + turn);
  }
  double speed_scale = ship.movement_scale;
  double turn_scale = ship.movement_scale;
  if (tick_ < ship.disrupt_until_tick) {
    if (ship.is_player) {
      speed_scale *= 0.7;
      turn_scale *= 0.6;
    } else {
      speed_scale *= 0.5;
      turn_scale *= 0.4;
    }
  }
  ship.speed_scale = speed_scale;
  ship.turn_speed_scale = turn_scale;
}

void World::advance(Ship& ship) {
  if (!ship.alive) {
    return;
  }
  double force_x = 0.0;
  double force_y = 0.0;
  if (ship.thrust != 0.0) {
    const double bearing = radians(ship.state.bearing);
    force_x += std::sin(bearing) * ship.thrust * ship.movement_scale;
    force_y += -std::cos(bearing) * ship.thrust * ship.movement_scale;
  }
  double speed_now = std::sqrt(ship.velocity_x * ship.velocity_x +
                               ship.velocity_y * ship.velocity_y);
  if (ship.gravity_enabled) {
    const ArcadeZone* nearest = nullptr;
    double nearest_distance = 1e30;
    for (const ArcadeZone& zone : zones_) {
      if (zone.gravity_strength == 0) {
        continue;
      }
      SphericalState zs;
      zs.longitude = zone.longitude;
      zs.polar = zone.polar_angle;
      const double distance =
          spherical_distance(ship.state, zs, config_.sphere_radius);
      if (distance < nearest_distance) {
        nearest_distance = distance;
        nearest = &zone;
      }
    }
    if (nearest != nullptr) {
      const double limit = (ship.is_player && speed_now > 2.0) ? 8.0 : 2.0;
      const double gravity = static_cast<double>(nearest->gravity_strength);
      const double magnitude =
          std::fabs(gravity) * ship.mass /
          (nearest_distance * nearest_distance + 0.1);
      const double q = gravity < 0.0
                           ? -std::min(limit / 2.0, magnitude)
                           : std::min(limit, magnitude);
      SphericalState zs;
      zs.longitude = nearest->longitude;
      zs.polar = nearest->polar_angle;
      const double bearing = radians(bearing_to(ship.state, zs));
      force_x += std::sin(bearing) * q * ship.gravity_scale;
      force_y += -std::cos(bearing) * q * ship.gravity_scale;
    }
  }
  if (ship.zone_damage_enabled && ship.health > 0.0) {
    const int ship_index = static_cast<int>(
        &ship - ships_.data());
    for (const ArcadeZone& zone : zones_) {
      if (zone.damage_per_tick == 0) {
        continue;
      }
      SphericalState zs;
      zs.longitude = zone.longitude;
      zs.polar = zone.polar_angle;
      const double distance =
          spherical_distance(ship.state, zs, config_.sphere_radius);
      if (static_cast<double>(zone.radius_degrees) + ship.zone_radius + 5.0 >
          distance) {
        if (zone.damage_per_tick < 0) {
          ship.health = std::min(
              ship.max_health,
              ship.health - static_cast<double>(zone.damage_per_tick));
        } else {
          apply_ship_damage(ship, static_cast<double>(zone.damage_per_tick),
                            tick_);
          if (ship.health <= 0.0) {
            kill_ship(ship_index);
          }
        }
      }
    }
  }
  ship.velocity_x += force_x / ship.mass;
  ship.velocity_y += force_y / ship.mass;

  double speed = std::sqrt(ship.velocity_x * ship.velocity_x +
                           ship.velocity_y * ship.velocity_y);
  const double limit = ship.max_speed * ship.speed_scale;
  if (speed > limit) {
    speed = limit;
  }
  const double drag = remap_clamped(speed, 0.0, ship.max_speed,
                                    config_.low_speed_drag,
                                    config_.high_speed_drag);
  speed = std::max(0.0, speed - drag);
  if (speed > 0.0) {
    const double scale = speed / std::sqrt(ship.velocity_x * ship.velocity_x +
                                           ship.velocity_y * ship.velocity_y);
    ship.velocity_x *= scale;
    ship.velocity_y *= scale;
  } else {
    ship.velocity_x = 0.0;
    ship.velocity_y = 0.0;
  }

  double travel = degrees(std::atan2(ship.velocity_x, -ship.velocity_y));
  if (ship.is_player) {
    ship.turn_speed = remap_clamped(speed, 0.0, ship.max_speed,
                                    config_.player_slow_turn_speed,
                                    config_.player_fast_turn_speed);
    const double delta =
        heading_difference(travel, ship.state.bearing);
    const double drift = config_.player_drift_turn_step;
    travel = wrap_heading(travel + (delta < -drift ? -drift
                                     : (delta > drift ? drift : delta)));
  }

  if (ship.wall_collision_enabled && !stop_lines_.empty()) {
    Vec2 movement{ship.velocity_x, -ship.velocity_y};
    bool reflected = false;
    for (const ArcadeLine& line : stop_lines_) {
      if (!line.collidable) {
        continue;
      }
      const ArcadePoint& fa = stop_points_[static_cast<std::size_t>(line.first)];
      const ArcadePoint& fb = stop_points_[static_cast<std::size_t>(line.last)];
      SphericalState sa; sa.longitude = fa.longitude; sa.polar = fa.polar_angle;
      SphericalState sb; sb.longitude = fb.longitude; sb.polar = fb.polar_angle;
      const double da = spherical_distance(ship.state, sa, config_.sphere_radius);
      const double db = spherical_distance(ship.state, sb, config_.sphere_radius);
      const double ba = radians(bearing_to(ship.state, sa));
      const double bb = radians(bearing_to(ship.state, sb));
      const Vec2 a{da * std::sin(ba), da * std::cos(ba)};
      const Vec2 b{db * std::sin(bb), db * std::cos(bb)};
      // Only consider lines close to the ship axis (threshold 11).
      const Vec2 s{b.x - a.x, b.y - a.y};
      const double length2 = s.x * s.x + s.y * s.y;
      double closest = 0.0;
      if (length2 > 0.0) {
        double u = (-a.x * s.x + -a.y * s.y) / length2;
        u = u < 0.0 ? 0.0 : (u > 1.0 ? 1.0 : u);
        const double px = a.x + u * s.x;
        const double py = a.y + u * s.y;
        closest = std::sqrt(px * px + py * py);
      }
      if (closest > 11.0) {
        continue;
      }
      if (collide_and_reflect(movement, a, b)) {
        reflected = true;
        break;
      }
    }
    if (reflected) {
      ship.velocity_x = movement.x;
      ship.velocity_y = -movement.y;
      speed = std::sqrt(ship.velocity_x * ship.velocity_x +
                        ship.velocity_y * ship.velocity_y);
      travel = degrees(std::atan2(ship.velocity_x, -ship.velocity_y));
    }
  }

  if (speed > 0.0) {
    ship.state = advance_and_travel_bearing(ship.state, travel, speed,
                                            config_.sphere_radius);
  }
  ship.distance_travelled += speed;
}

bool World::fire(int ship_index) {
  if (ship_index < 0 || static_cast<std::size_t>(ship_index) >= ships_.size()) {
    return false;
  }
  Ship& ship = ships_[static_cast<std::size_t>(ship_index)];
  if (ship.weapons.empty()) {
    return false;
  }
  Weapon& weapon = ship.weapons[static_cast<std::size_t>(ship.primary_weapon)];
  if (weapon.ammo <= 0 ||
      tick_ - weapon.last_fire_tick < weapon.fire_interval_ticks) {
    return false;
  }
  weapon.ammo -= 1;
  weapon.last_fire_tick = tick_;
  Projectile projectile;
  projectile.state = ship.state;
  const double bearing = radians(ship.state.bearing);
  projectile.velocity_x = std::sin(bearing) * weapon.projectile_speed;
  projectile.velocity_y = -std::cos(bearing) * weapon.projectile_speed;
  projectile.damage = static_cast<double>(weapon.damage);
  projectile.source = ship_index;
  projectile.turn_speed = weapon.turn_speed;
  projectile.kind = weapon.kind;
  projectile.arm_tick = tick_ + weapon.arm_ticks;
  projectile.turn_delta = weapon.turn_delta;
  projectile.disrupt = weapon.kind == 3;
  projectile.expire_tick = tick_ + weapon.lifetime_ticks;
  projectiles_.push_back(projectile);
  return true;
}

void World::respawn(unsigned int seed) {
  const std::vector<ArcadeZone> zones = zones_;
  ships_.clear();
  projectiles_.clear();
  pending_rewards_.clear();
  tick_ = 0;
  phase_ = ArcadePhase::kBattle;
  exit_reason_ = ExitReason::kNone;
  spawn_demo(zones, seed);
}

void World::spawn_demo(const std::vector<ArcadeZone>& zones,
                       unsigned int seed) {
  zones_ = zones;
  rng_state_ = seed == 0 ? 1u : seed;
  const auto random = [this]() {
    rng_state_ ^= rng_state_ << 13;
    rng_state_ ^= rng_state_ >> 17;
    rng_state_ ^= rng_state_ << 5;
    return rng_state_;
  };
  const auto make_weapon = []() {
    Weapon weapon;
    weapon.ammo = 800;
    weapon.last_fire_tick = -weapon.fire_interval_ticks;
    weapon.damage = 12;
    weapon.projectile_speed = 12.0;
    weapon.lifetime_ticks = 30;
    return weapon;
  };
  const ArcadeZone* player_zone = nullptr;
  for (const ArcadeZone& zone : zones) {
    if (zone.kind == 1) { player_zone = &zone; break; }
  }
  if (player_zone == nullptr && !zones.empty()) {
    player_zone = &zones.front();
  }
  Ship player;
  player.is_player = true;
  player.team = 0;
  player.turn_speed = 3.3;
  player.max_speed = 11.0;
  player.weapons.push_back(make_weapon());
  if (player_zone != nullptr) {
    player.state.longitude = player_zone->longitude;
    player.state.polar = player_zone->polar_angle;
  }
  ships_.push_back(player);

  std::size_t next_zone = 0;
  for (int index = 0; index < 3; ++index) {
    Ship enemy;
    enemy.team = 1;
    enemy.ai_enabled = true;
    enemy.turn_speed = 2.5;
    enemy.max_speed = 7.0;
    enemy.weapons.push_back(make_weapon());
    if (!zones.empty()) {
      for (std::size_t tries = 0; tries < zones.size(); ++tries) {
        const ArcadeZone& zone =
            zones[(next_zone + tries) % zones.size()];
        if (zone.kind == 0) {
          enemy.state.longitude = zone.longitude;
          enemy.state.polar = zone.polar_angle;
          next_zone = (next_zone + tries + 1) % zones.size();
          break;
        }
      }
    }
    if (enemy.state.longitude == 0.0 && enemy.state.polar == 90.0) {
      enemy.state.longitude = static_cast<double>((random() % 360));
      enemy.state.polar = 45.0 + static_cast<double>(random() % 90);
    }
    ships_.push_back(enemy);
  }
}

int World::hostiles_alive(int team) const {
  int count = 0;
  for (const Ship& ship : ships_) {
    if (ship.alive && ship.team != team) {
      ++count;
    }
  }
  return count;
}

bool World::player_in_trigger_zone() const {
  const Ship* player = nullptr;
  for (const Ship& ship : ships_) {
    if (ship.is_player && ship.alive && ship.health > 0.0) {
      player = &ship;
    }
  }
  if (player == nullptr) {
    return false;
  }
  for (const ArcadeZone& zone : zones_) {
    if (zone.kind < 2 || zone.kind > 4) {
      continue;
    }
    SphericalState zs;
    zs.longitude = zone.longitude;
    zs.polar = zone.polar_angle;
    const double distance =
        spherical_distance(player->state, zs, config_.sphere_radius);
    if (distance <= static_cast<double>(zone.radius_degrees) +
                        player->zone_radius) {
      return true;
    }
  }
  return false;
}

Reward World::roll_reward(unsigned int seed, int living_enemies) {
  unsigned int state = seed == 0 ? 1u : seed;
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  if (static_cast<int>(state % 100u) >= 60) {
    return Reward{RewardKind::kNone, 0};
  }
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  const RewardKind kind =
      static_cast<RewardKind>(1 + static_cast<int>(state % 3u));
  const int amount = 1 + static_cast<int>((state >> 8) % 3u) +
                     (living_enemies > 2 ? 1 : 0);
  return Reward{kind, amount};
}

std::vector<Reward> World::take_rewards() {
  std::vector<Reward> rewards;
  rewards.swap(pending_rewards_);
  return rewards;
}

void World::kill_ship(int index) {
  if (index < 0 || static_cast<std::size_t>(index) >= ships_.size()) {
    return;
  }
  Ship& ship = ships_[static_cast<std::size_t>(index)];
  const bool was_alive = ship.alive && ship.health > 0.0;
  ship.health = 0.0;
  ship.alive = false;
  ship.velocity_x = 0.0;
  ship.velocity_y = 0.0;
  if (was_alive && ship.team != 0) {
    bool player_alive = false;
    for (const Ship& other : ships_) {
      if (other.is_player && other.alive && other.health > 0.0) {
        player_alive = true;
      }
    }
    if (player_alive) {
      reward_rng_state_ ^= reward_rng_state_ << 13;
      reward_rng_state_ ^= reward_rng_state_ >> 17;
      reward_rng_state_ ^= reward_rng_state_ << 5;
      const Reward reward = roll_reward(reward_rng_state_, hostiles_alive(0));
      if (reward.kind != RewardKind::kNone) {
        pending_rewards_.push_back(reward);
      }
    }
  }
}

int World::reward_tier(unsigned int seed) {
  unsigned int state = seed == 0 ? 1u : seed;
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return 1 + static_cast<int>(state % 3u);
}

ObjectiveKind World::objective() const {
  bool player_alive = false;
  for (const Ship& ship : ships_) {
    if (ship.is_player && ship.alive && ship.health > 0.0) {
      player_alive = true;
    }
  }
  if (!player_alive) {
    return ObjectiveKind::kDefeat;
  }
  if (player_in_trigger_zone()) {
    return ObjectiveKind::kReachedExit;
  }
  if (hostiles_alive(0) == 0) {
    return ObjectiveKind::kVictory;
  }
  return ObjectiveKind::kActive;
}

void World::update_ai() {
  for (std::size_t index = 0; index < ships_.size(); ++index) {
    Ship& ship = ships_[index];
    if (!ship.ai_enabled || !ship.alive) {
      continue;
    }
    const Ship* target = nullptr;
    double nearest = 1e30;
    for (const Ship& other : ships_) {
      if (!other.alive || other.team == ship.team || other.health <= 0.0) {
        continue;
      }
      const double distance =
          spherical_distance(ship.state, other.state, config_.sphere_radius);
      if (distance < nearest) {
        nearest = distance;
        target = &other;
      }
    }
    if (target == nullptr) {
      continue;
    }
    const double delta = heading_difference(
        ship.state.bearing, bearing_to(ship.state, target->state));
    const double directed = std::fabs(delta);
    ArcadeManeuver chosen;
    if (ship.health < ship.max_health * 0.3) {
      chosen = ArcadeManeuver::kReverseTurn;
    } else if (nearest < 250.0) {
      chosen = ArcadeManeuver::kCloseEvasion;
    } else if (directed > 60.0) {
      chosen = ArcadeManeuver::kFlank;
    } else {
      chosen = ArcadeManeuver::kApproach;
    }
    if (tick_ <= ship.maneuver_until) {
      chosen = ship.maneuver;
    } else {
      ship.maneuver = chosen;
      ship.maneuver_until = tick_ + 100;
    }
    switch (chosen) {
      case ArcadeManeuver::kApproach:
        ship.turn_input = delta >= 0.0 ? 100.0 : -100.0;
        ship.thrust = directed < 45.0
                          ? remap_clamped(directed, 0.0, 45.0, 2.5, 0.5)
                          : 0.5;
        break;
      case ArcadeManeuver::kCloseEvasion:
      case ArcadeManeuver::kReverseTurn:
        ship.turn_input = delta >= 0.0 ? 100.0 : -100.0;
        ship.thrust = -1.8;
        break;
      case ArcadeManeuver::kFlank: {
        const double desired = delta + (delta >= 0.0 ? 65.0 : -65.0);
        ship.turn_input = desired >= 0.0 ? 100.0 : -100.0;
        ship.thrust = 1.5;
        break;
      }
      case ArcadeManeuver::kFollowReverse:
        ship.turn_input = delta >= 0.0 ? 100.0 : -100.0;
        ship.thrust = 0.5;
        break;
    }
    if (tick_ >= ship.next_obstacle_scan_tick) {
      for (int sensor = 0; sensor < 8; ++sensor) {
        const double distance = clearance_in_direction(
            ship, ship.state.bearing + sensor * 45.0);
        ship.obstacle_distances[static_cast<std::size_t>(sensor)] = distance;
        ship.obstacle_levels[static_cast<std::size_t>(sensor)] =
            distance <= 60.0 ? 3 : (distance <= 120.0 ? 2
                                   : (distance <= 180.0 ? 1 : 0));
      }
      ship.next_obstacle_scan_tick = tick_ + 4;
    }
    ship.obstacle_forward = ship.obstacle_distances[0];
    ship.obstacle_right = ship.obstacle_distances[1];
    ship.obstacle_left = ship.obstacle_distances[7];
    if (ship.obstacle_levels[0] >= 3) {
      if (ship.obstacle_levels[1] < ship.obstacle_levels[7]) {
        ship.turn_input = 100.0;
      } else if (ship.obstacle_levels[7] < ship.obstacle_levels[1]) {
        ship.turn_input = -100.0;
      }
    }
    if (directed < 5.0) {
      fire(static_cast<int>(index));
    }
  }
}

double World::clearance_in_direction(const Ship& ship,
                                     double bearing) const {
  if (stop_lines_.empty()) {
    return 1e20;
  }
  const double angle = radians(bearing);
  const double dir_x = std::sin(angle);
  const double dir_y = std::cos(angle);
  const double lateral_x = std::cos(angle);
  const double lateral_y = -std::sin(angle);
  double best = 1e20;
  for (const ArcadeLine& line : stop_lines_) {
    if (!line.collidable) {
      continue;
    }
    const ArcadePoint& fa = stop_points_[static_cast<std::size_t>(line.first)];
    const ArcadePoint& fb = stop_points_[static_cast<std::size_t>(line.last)];
    SphericalState sa;
    sa.longitude = fa.longitude;
    sa.polar = fa.polar_angle;
    SphericalState sb;
    sb.longitude = fb.longitude;
    sb.polar = fb.polar_angle;
    const double da = spherical_distance(ship.state, sa, config_.sphere_radius);
    const double db = spherical_distance(ship.state, sb, config_.sphere_radius);
    const double ba = radians(bearing_to(ship.state, sa));
    const double bb = radians(bearing_to(ship.state, sb));
    const double ax = da * std::sin(ba);
    const double ay = da * std::cos(ba);
    const double bx = db * std::sin(bb);
    const double by = db * std::cos(bb);
    const double lat_a = ax * lateral_x + ay * lateral_y;
    const double lat_b = bx * lateral_x + by * lateral_y;
    const double along_a = ax * dir_x + ay * dir_y;
    const double along_b = bx * dir_x + by * dir_y;
    if ((lat_a > 0.0) == (lat_b > 0.0) && lat_a != 0.0 && lat_b != 0.0) {
      continue;
    }
    const double denominator = lat_a - lat_b;
    if (std::fabs(denominator) < 1e-12) {
      continue;
    }
    const double t = lat_a / denominator;
    if (t < 0.0 || t > 1.0) {
      continue;
    }
    const double along = along_a + t * (along_b - along_a);
    if (along > 0.0 && along < best) {
      best = along;
    }
  }
  return best;
}

void World::update_phase() {
  if (phase_ != ArcadePhase::kBattle) {
    return;  // latched once the fight is decided.
  }
  bool player_alive = false;
  for (const Ship& ship : ships_) {
    if (ship.is_player && ship.alive && ship.health > 0.0) {
      player_alive = true;
    }
  }
  if (!player_alive) {
    phase_ = ArcadePhase::kDefeat;
    exit_reason_ = ExitReason::kBattleExit;
    return;
  }
  if (player_in_trigger_zone()) {
    phase_ = ArcadePhase::kReachedExit;
    exit_reason_ = ExitReason::kZone;
    return;
  }
  if (hostiles_alive(0) == 0) {
    phase_ = ArcadePhase::kVictory;
    exit_reason_ = ExitReason::kVictoryExit;
  }
}

void World::repel_overlaps() {
  for (Ship& object : ships_) {
    if (!object.alive || object.health <= 0.0) {
      continue;
    }
    for (const Ship& other : ships_) {
      if (&other == &object || !other.alive || other.health <= 0.0) {
        continue;
      }
      const double distance =
          spherical_distance(object.state, other.state, config_.sphere_radius);
      if (distance <= 0.0 ||
          object.zone_radius + other.zone_radius <= distance) {
        continue;
      }
      const double speed = std::sqrt(object.velocity_x * object.velocity_x +
                                     object.velocity_y * object.velocity_y);
      const double direction =
          wrap_heading(bearing_to(object.state, other.state) + 180.0);
      const double magnitude = std::max(1.0, speed / 2.0);
      const double bearing = radians(direction);
      object.velocity_x = std::sin(bearing) * magnitude;
      object.velocity_y = -std::cos(bearing) * magnitude;
    }
  }
}

void World::advance_projectiles() {
  for (Projectile& projectile : projectiles_) {
    if (!projectile.active) {
      continue;
    }
    if (projectile.kind == 2) {
      if (projectile.phase == 0 && tick_ > projectile.arm_tick) {
        projectile.phase = 1;
        projectile.velocity_x = 0.0;
        projectile.velocity_y = 0.0;
      }
      if (projectile.phase == 1 && tick_ > projectile.expire_tick) {
        projectile.active = false;
        continue;
      }
      if (projectile.phase == 1 && projectile.source >= 0) {
        const Ship& shooter = ships_[static_cast<std::size_t>(projectile.source)];
        const Ship* target = nullptr;
        double nearest = 1e30;
        for (const Ship& other : ships_) {
          if (!other.alive || other.health <= 0.0 ||
              other.team == shooter.team) {
            continue;
          }
          const double distance = spherical_distance(
              projectile.state, other.state, config_.sphere_radius);
          if (distance < 300.0 && distance < nearest) {
            nearest = distance;
            target = &other;
          }
        }
        if (target != nullptr) {
          projectile.state.bearing =
              bearing_to(projectile.state, target->state);
          const double bearing = radians(projectile.state.bearing);
          projectile.velocity_x = std::sin(bearing) * 2.0;
          projectile.velocity_y = -std::cos(bearing) * 2.0;
        } else {
          projectile.velocity_x = 0.0;
          projectile.velocity_y = 0.0;
        }
      }
    } else if (tick_ >= projectile.expire_tick) {
      projectile.active = false;
      continue;
    }

    double speed = std::sqrt(projectile.velocity_x * projectile.velocity_x +
                             projectile.velocity_y * projectile.velocity_y);
    if (projectile.turn_speed > 0.0 &&
        projectile.source >= 0) {
      const Ship& shooter = ships_[static_cast<std::size_t>(projectile.source)];
      const Ship* target = nullptr;
      double nearest = 1e30;
      for (const Ship& other : ships_) {
        if (!other.alive || other.health <= 0.0 || other.team == shooter.team) {
          continue;
        }
        const double distance = spherical_distance(
            projectile.state, other.state, config_.sphere_radius);
        if (distance < nearest) {
          nearest = distance;
          target = &other;
        }
      }
      if (target != nullptr) {
        const double delta = heading_difference(
            projectile.state.bearing,
            bearing_to(projectile.state, target->state));
        const double turn = delta < -projectile.turn_speed
                                ? -projectile.turn_speed
                                : (delta > projectile.turn_speed
                                       ? projectile.turn_speed
                                       : delta);
        projectile.state.bearing =
            wrap_heading(projectile.state.bearing + turn);
        const double bearing = radians(projectile.state.bearing);
        projectile.velocity_x = std::sin(bearing) * speed;
        projectile.velocity_y = -std::cos(bearing) * speed;
      }
    }
    if (speed <= 0.0) {
      continue;
    }
    double travel = degrees(std::atan2(projectile.velocity_x,
                                       -projectile.velocity_y));
    projectile.state = advance_and_travel_bearing(projectile.state, travel,
                                                  speed, config_.sphere_radius);
    if (projectile.kind == 3 && projectile.turn_delta != 0.0) {
      projectile.state.bearing =
          wrap_heading(projectile.state.bearing + projectile.turn_delta);
      const double bearing = radians(projectile.state.bearing);
      projectile.velocity_x = std::sin(bearing) * speed;
      projectile.velocity_y = -std::cos(bearing) * speed;
    }
  }
}

void World::resolve_projectile_hits() {
  for (Projectile& projectile : projectiles_) {
    if (!projectile.active) {
      continue;
    }
    const bool owner_hittable =
        projectile.kind == 2 && projectile.phase == 1;
    for (std::size_t index = 0; index < ships_.size(); ++index) {
      if (static_cast<int>(index) == projectile.source && !owner_hittable) {
        continue;
      }
      Ship& target = ships_[index];
      if (target.health <= 0.0) {
        continue;
      }
      const double distance = spherical_distance(
          projectile.state, target.state, config_.sphere_radius);
      if (distance <= target.collision_radius + 3.0) {
        apply_ship_damage(target, projectile.damage, tick_);
        if (projectile.disrupt) {
          const int amount = static_cast<int>(projectile.damage);
          if (tick_ < target.disrupt_until_tick) {
            target.disrupt_until_tick += amount;
            if (target.is_player && target.disrupt_until_tick > 350) {
              target.disrupt_until_tick = 350;
            }
          } else {
            target.disrupt_until_tick = tick_ + amount;
          }
        }
        if (target.health <= 0.0) {
          kill_ship(static_cast<int>(index));
        }
        projectile.active = false;
        break;
      }
    }
  }
  projectiles_.erase(
      std::remove_if(projectiles_.begin(), projectiles_.end(),
                     [](const Projectile& p) { return !p.active; }),
      projectiles_.end());
}

double apply_ship_damage(Ship& ship, double damage, int tick) {
  if (damage <= 0.0) {
    return 0.0;
  }
  if (tick >= 0) {
    ship.shield_hit_tick = tick;
  }
  double remaining = damage;
  if (ship.shield > 0.0) {
    const double absorbed = std::min(ship.shield, remaining);
    ship.shield -= absorbed;
    remaining -= absorbed;
  }
  const double health_damage = std::min(ship.health, remaining);
  ship.health = std::max(0.0, ship.health - remaining);
  return health_damage;
}

double weapon_charge(int ammo, int max_ammo) {
  if (max_ammo <= 0 || ammo <= 0) {
    return 0.0;
  }
  if (ammo >= max_ammo) {
    return 1.0;
  }
  return static_cast<double>(ammo) / max_ammo;
}

bool shield_regen_ready(const Ship& ship, int tick) {
  return tick - ship.shield_hit_tick >= ship.shield_regen_delay;
}

namespace {
bool out_of_combat(const World& world, const Ship& ship) {
  return world.hostiles_alive(ship.team) == 0;
}
} // namespace

void World::step() {
  ++tick_;
  for (Ship& ship : ships_) {
    if (!ship.alive) {
      continue;
    }
    for (Weapon& weapon : ship.weapons) {
      if (weapon.recharge_interval_ticks > 0 && weapon.ammo < weapon.max_ammo &&
          tick_ - weapon.last_recharge_tick >= weapon.recharge_interval_ticks &&
          (!weapon.recharge_out_of_combat_only || out_of_combat(*this, ship))) {
        ++weapon.ammo;
        weapon.last_recharge_tick = tick_;
      }
    }
  }
  for (Ship& ship : ships_) {
    if (ship.alive && ship.max_shield > 0.0 && ship.shield < ship.max_shield &&
        ship.shield_regen > 0.0 && shield_regen_ready(ship, tick_) &&
        (!ship.shield_regen_out_of_combat_only || out_of_combat(*this, ship))) {
      ship.shield = std::min(ship.max_shield,
                             ship.shield + ship.shield_regen);
    }
  }
  update_ai();
  for (Ship& ship : ships_) {
    update_state(ship);
  }
  for (Ship& ship : ships_) {
    advance(ship);
  }
  advance_projectiles();
  if ((tick_ & 1) == 0) {
    resolve_projectile_hits();
    repel_overlaps();
  }
  update_phase();
}

} // namespace srhd::game::arcade
