#include "srhd/game/session/arcade_bridge.hpp"

#include <algorithm>
#include <cmath>

namespace srhd::game::session {
namespace {

using arcade::Ship;
using script_fun::StagedArcadeShip;

// The demo weapon the deterministic arena arms every ship with.
arcade::Weapon make_weapon() {
  arcade::Weapon weapon;
  weapon.ammo = 800;
  weapon.max_ammo = 800;
  weapon.last_fire_tick = -weapon.fire_interval_ticks;
  weapon.damage = 12;
  weapon.projectile_speed = 12.0;
  weapon.lifetime_ticks = 30;
  return weapon;
}

// The weapon of the player's ship.  It is the same W01 homing shot the world
// already models (Weapon::kind 1 with a turn speed), so the ship the front-end
// flies can hit a ship that evades; a straight shot misses a target that keeps
// turning away.
arcade::Weapon make_player_weapon() {
  arcade::Weapon weapon = make_weapon();
  weapon.kind = 1;
  weapon.turn_speed = 1.5;
  weapon.lifetime_ticks = 60;
  return weapon;
}

// A small deterministic stream for the spawn positions, so two runs of one
// battle build the same arena.
struct SpawnRandom {
  std::uint32_t state;

  std::uint32_t next() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
  }

  double longitude() { return static_cast<double>(next() % 360u); }
  double polar() { return 45.0 + static_cast<double>(next() % 90u); }
};

int clamp_percent(int percent) {
  return std::max(1, std::min(percent, 1000));
}

} // namespace

Ship build_arcade_ship(const StagedArcadeShip& staged, std::uint32_t seed,
                       int index) {
  Ship ship;
  ship.team = staged.team;
  ship.is_player = staged.team == 0;
  ship.ai_enabled = staged.team != 0;
  ship.turn_speed = ship.is_player ? 3.3 : 2.5;
  ship.max_speed = ship.is_player ? 11.0 : 7.0;
  const int health = clamp_percent(staged.health_scale_percent);
  const int damage = clamp_percent(staged.damage_scale_percent);
  ship.max_health = 200.0 * static_cast<double>(health) / 100.0;
  ship.health = ship.max_health;
  arcade::Weapon weapon =
      ship.is_player ? make_player_weapon() : make_weapon();
  weapon.damage = weapon.damage * damage / 100;
  ship.weapons.push_back(weapon);

  SpawnRandom random{seed == 0 ? 1u : seed};
  // Spread the ships around the sphere so they do not start inside each other.
  for (int step = 0; step <= index; ++step) {
    ship.state.longitude = random.longitude();
    ship.state.polar = random.polar();
  }
  ship.state.bearing = ship.state.longitude;
  return ship;
}

ArcadeBridgeResult build_battle(arcade::World& world,
                                const script_fun::ScriptFunState& state,
                                const script_fun::QueuedArcadeBattle& battle,
                                const arcade::ArcadeMap* map,
                                std::uint32_t seed) {
  ArcadeBridgeResult result;
  result.map_name = battle.map_name;
  result.started = true;
  result.demo_arena = map == nullptr;

  std::vector<arcade::ArcadeZone> zones;
  std::vector<arcade::ArcadePoint> points;
  std::vector<arcade::ArcadeLine> lines;
  if (map != nullptr) {
    zones = map->zones;
    points = map->points;
    lines = map->lines;
  }
  world.set_zones(zones);
  world.set_stop_map(points, lines);

  // The staged ships of the entry become the ships of the battle, in staging
  // order.  An entry without staged ships falls back to the demo spawn, so the
  // battle is still playable and the HUD says the arena is the demo one.
  bool staged_any = false;
  int index = 0;
  for (const std::uint32_t handle : battle.ships) {
    if (handle == 0 || handle > state.staged_arcade_ships.size()) {
      continue;
    }
    const StagedArcadeShip& staged =
        state.staged_arcade_ships[handle - 1];
    Ship ship = build_arcade_ship(staged, seed + static_cast<std::uint32_t>(index),
                                  index);
    if (ship.is_player && result.player_index < 0) {
      result.player_index = index;
    }
    world.ships().push_back(ship);
    staged_any = true;
    ++index;
  }
  if (!staged_any) {
    result.demo_arena = true;
    world.spawn_demo(zones, seed);
    result.player_index = 0;
    for (std::size_t ship = 0; ship < world.ships().size(); ++ship) {
      if (world.ships()[ship].is_player) {
        result.player_index = static_cast<int>(ship);
        break;
      }
    }
    return result;
  }

  // The first player ship is the ship the front-end flies; the other ships of
  // its team are flown by the AI.
  for (std::size_t ship = 0; ship < world.ships().size(); ++ship) {
    Ship& candidate = world.ships()[ship];
    if (candidate.team != 0) {
      continue;
    }
    if (static_cast<int>(ship) == result.player_index) {
      candidate.is_player = true;
      candidate.ai_enabled = false;
    } else {
      candidate.is_player = false;
      candidate.ai_enabled = true;
    }
  }
  return result;
}

} // namespace srhd::game::session
