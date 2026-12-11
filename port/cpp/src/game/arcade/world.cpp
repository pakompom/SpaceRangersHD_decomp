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
  // No disrupt/bonuses yet: speed/turn scales follow movement scale.
  ship.speed_scale = ship.movement_scale;
  ship.turn_speed_scale = ship.movement_scale;
}

void World::advance(Ship& ship) {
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
          ship.health =
              std::max(0.0, ship.health - static_cast<double>(zone.damage_per_tick));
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
  projectile.expire_tick = tick_ + weapon.lifetime_ticks;
  projectiles_.push_back(projectile);
  return true;
}

void World::advance_projectiles() {
  for (Projectile& projectile : projectiles_) {
    if (!projectile.active) {
      continue;
    }
    if (tick_ >= projectile.expire_tick) {
      projectile.active = false;
      continue;
    }
    const double speed = std::sqrt(projectile.velocity_x * projectile.velocity_x +
                                   projectile.velocity_y * projectile.velocity_y);
    if (speed <= 0.0) {
      continue;
    }
    double travel = degrees(std::atan2(projectile.velocity_x,
                                       -projectile.velocity_y));
    projectile.state = advance_and_travel_bearing(projectile.state, travel,
                                                  speed, config_.sphere_radius);
  }
}

void World::resolve_projectile_hits() {
  for (Projectile& projectile : projectiles_) {
    if (!projectile.active) {
      continue;
    }
    for (std::size_t index = 0; index < ships_.size(); ++index) {
      if (static_cast<int>(index) == projectile.source) {
        continue;
      }
      Ship& target = ships_[index];
      if (target.health <= 0.0) {
        continue;
      }
      const double distance = spherical_distance(
          projectile.state, target.state, config_.sphere_radius);
      if (distance <= target.collision_radius + 3.0) {
        target.health = std::max(0.0, target.health - projectile.damage);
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

void World::step() {
  ++tick_;
  for (Ship& ship : ships_) {
    update_state(ship);
  }
  for (Ship& ship : ships_) {
    advance(ship);
  }
  advance_projectiles();
  if ((tick_ & 1) == 0) {
    resolve_projectile_hits();
  }
}

} // namespace srhd::game::arcade
