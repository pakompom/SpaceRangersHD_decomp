#include "srhd/game/session/game_session.hpp"

#include "srhd/game/arcade/reward.hpp"
#include "srhd/game/arcade/reward_delivery.hpp"
#include "srhd/game/arcade/sph.hpp"
#include "srhd/game/economy/economy.hpp"
#include "srhd/game/galaxy/generation.hpp"
#include "srhd/game/script_fun/bridge.hpp"
#include "srhd/game/session/arcade_bridge.hpp"
#include "srhd/game/space/position.hpp"
#include "srhd/game/travel/travel.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace srhd::game::session {
namespace {

using script_fun::ScriptFunState;
using script_fun::ShipInfo;
using script_fun::StarInfo;

// The fixed parameters of the slice: 73 stars, a 145x100 map, 20 sectors and a
// human player (GenerationConfig defaults).  An empty seed falls back to the
// fixed seed of the plan.
constexpr std::uint32_t kSliceSeedFallback = 123456;
constexpr std::size_t kNameLimit = 16;

// The arcade map the queued battle names.  The slice has no installed ABMap
// data in the repository, so a run without it falls back to the demo arena and
// says so in the HUD instead of pretending the real map is there.
constexpr char16_t kDefaultArcadeMap[] = u"2Stars.map";

// The slice constants a run without the installed language data uses, so the
// ship still moves and jumps.  The jump range is measured in map units: the
// generated galaxy spans roughly 145x100 units, so a range of 45 reaches the
// nearer third of the map and makes the range and fuel checks meaningful.
constexpr int kFallbackHullSize = 500;
constexpr int kFallbackFuelSize = 300;
constexpr int kFallbackEngineSize = 250;
constexpr int kFallbackSpeed = 40;
constexpr int kFallbackJumpRange = 45;

int clamp_level(int tech_level) {
  return std::max(1, std::min(tech_level, 8));
}

} // namespace

GameSession::GameSession() = default;

void GameSession::new_game(const NewGameOptions& options) {
  runtime_ = runtime::GalaxyRuntime{};
  screen_ = Screen::kStarMap;
  selected_star_ = 0;
  jump_target_star_ = -1;
  transition_busy_ = false;
  battle_running_ = false;
  battle_demo_arena_ = false;
  battle_map_name_.clear();
  last_reward_ = arcade::RewardItem{};
  last_battle_won_ = false;
  jump_days_remaining_ = 0;

  seed_ = options.seed != 0 ? options.seed : kSliceSeedFallback;
  player_name_ = options.player_name;
  if (player_name_.empty()) {
    player_name_ = u"Ranger";
  }
  if (player_name_.size() > kNameLimit) {
    player_name_.resize(kNameLimit);
  }

  const galaxy::GenerationConfig config;  // 73 stars, 145x100, 20 sectors, human
  const galaxy::GeneratedGalaxy generated =
      galaxy::generate_galaxy(seed_, config);

  ScriptFunState& state = runtime_.scripts.state();
  script_fun::apply_generated_galaxy(state, generated);
  if (options.equipment.has_value()) {
    state.equipment = *options.equipment;
  }
  if (options.hull_series.has_value()) {
    state.hull_series = *options.hull_series;
  }
  // The tech level the generated planets imply; the ship is equipped at it.
  state.galaxy_tech_level = 1;

  // The canonical clock and the galaxy bookkeeping of the runtime.
  runtime_.galaxy.generation_seed = seed_;
  runtime_.galaxy.random_state = generated.galaxy_random_state;
  runtime_.galaxy.star_count =
      static_cast<std::uint16_t>(generated.stars.size());
  runtime_.galaxy.planet_count =
      static_cast<std::uint16_t>(generated.planets.size());
  runtime_.galaxy.constellation_count =
      static_cast<std::uint16_t>(generated.constellations.size());
  runtime_.galaxy.current_turn = 1;
  // GeneratedStar.id is 1-based, while the runtime indexes its star vector
  // with a 0-based index: the home star is stored as the index it has there.
  const int home_index =
      generated.home_star >= 0 && static_cast<std::size_t>(generated.home_star) <
                                       generated.stars.size()
          ? generated.home_star
          : 0;
  runtime_.galaxy.player_star_id = static_cast<std::uint32_t>(home_index);
  runtime_.sync_from_galaxy();
  runtime_.stars.assign(generated.stars.size(), turn::StarTurnState{});
  for (std::size_t index = 0; index < generated.stars.size(); ++index) {
    runtime_.stars[index].planet_count =
        static_cast<std::size_t>(std::count_if(
            generated.planets.begin(), generated.planets.end(),
            [index](const galaxy::GeneratedPlanet& planet) {
              return planet.star == static_cast<int>(index);
            }));
  }

  // The player ship: a ranger of the home star with the hull, the fuel tanks
  // and the engine the equipment tables size.  Every value is derived from the
  // seed and the configuration, so one seed always builds the same ship.
  const std::uint32_t ship_handle = state.AddShip(player_name_);
  state.player_ship = ship_handle;
  ShipInfo& ship = state.ships.back();
  ship.type_id = static_cast<std::uint32_t>(script_fun::k_ship_type_ranger);
  ship.owner = script_fun::k_owner_human;
  ship.pilot_race = static_cast<std::uint8_t>(script_fun::k_owner_human);
  ship.in_space = true;
  ship.money = state.economy.average_ranger_capital;
  ship.creation_turn = runtime_.galaxy.current_turn;
  ship.seed = seed_ ^ 0x9E3779B9u;
  ship.home_planet = 0;
  const StarInfo& home_star =
      state.stars[static_cast<std::size_t>(home_index)];
  ship.star = static_cast<std::int32_t>(home_star.handle);
  ship.x = 0;
  ship.y = 0;
  for (std::size_t kind = 0; kind < ship.slot_counts.size(); ++kind) {
    ship.slot_counts[kind] = std::max(
        config::EquipmentConfig::k_minimum_hull_slot_counts[kind],
        config::EquipmentConfig::k_default_hull_slot_counts[kind]);
  }

  const config::EquipmentConfig& equipment = state.equipment;
  const int level = clamp_level(state.galaxy_tech_level);
  const auto size_of = [&equipment](int base_size, int fallback,
                                    std::size_t factor_index) {
    const int base = base_size > 0 ? base_size : fallback;
    return std::max(
        1, static_cast<int>(std::lround(
               static_cast<double>(base) * equipment.k_size_factors[factor_index])));
  };

  const int hull_size =
      size_of(equipment.hull_base_size, kFallbackHullSize, 4);
  {
    const std::uint32_t hull = state.AddItemObject(
        script_fun::ScriptItemClass::kHull,
        static_cast<std::uint32_t>(script_fun::k_item_type_hull), u"Hull");
    if (script_fun::ScriptItemObject* item = state.ItemObjectFor(hull)) {
      item->weight = hull_size;
      item->hull_points = hull_size;
      item->level = level;
      item->owner = ship.owner;
      item->equipped_flag = true;
      item->cost = economy::hull_generated_cost(hull_size, level,
                                                ship.slot_counts);
    }
    ship.inventory.insert(ship.inventory.begin(), hull);
    ship.equipped_hull = hull;
    ship.hull_weight = hull_size;
    ship.hull_points = hull_size;
  }

  const auto add_equipment = [&](std::int32_t item_type, int weight, int slot,
                                 std::int32_t cost) {
    const std::uint32_t handle = state.AddItemObject(
        script_fun::ScriptItemClass::kEquipment,
        static_cast<std::uint32_t>(item_type));
    if (script_fun::ScriptItemObject* item = state.ItemObjectFor(handle)) {
      item->weight = weight;
      item->level = level;
      item->owner = ship.owner;
      item->cost = cost;
      item->equipped_flag = true;
      item->assigned_slot = slot;
    }
    ship.inventory.push_back(handle);
    return handle;
  };

  const int fuel_size =
      size_of(equipment.fuel_tanks_base_size, kFallbackFuelSize, 4);
  const std::uint32_t fuel_tanks = add_equipment(
      script_fun::k_item_type_fuel_tanks, fuel_size,
      script_fun::k_slot_fuel_tanks,
      economy::fuel_tanks_generated_cost(
          fuel_size, level,
          equipment.fuel_tanks_base_size > 0 ? equipment.fuel_tanks_base_size
                                             : kFallbackFuelSize,
          static_cast<int>(ship.owner)));
  if (script_fun::ScriptItemObject* item = state.ItemObjectFor(fuel_tanks)) {
    item->capacity = fuel_size;
  }
  ship.fuel = fuel_size;
  ship.fuel_capacity = fuel_size;

  const int engine_size =
      size_of(equipment.engine_base_size, kFallbackEngineSize, 0);
  add_equipment(script_fun::k_item_type_engine, engine_size,
                script_fun::k_slot_engine,
                economy::engine_generated_cost(
                    engine_size, level,
                    equipment.engine_base_size > 0 ? equipment.engine_base_size
                                                   : kFallbackEngineSize,
                    static_cast<int>(ship.owner)));
  ship.engine = level;
  // The engine table gives the speed and the jump range per level; without the
  // installed data the slice constants keep the ship moving and jumping.  The
  // fuel table gives the capacity per level, so a tank only holds what its
  // level allows.
  const auto& engine_speed = equipment.engine_speed;
  const auto& engine_jump = equipment.engine_jump;
  const auto& fuel_capacity = equipment.fuel_capacity;
  ship.speed = engine_speed[static_cast<std::size_t>(level)] > 0
                   ? engine_speed[static_cast<std::size_t>(level)]
                   : kFallbackSpeed;
  ship.jump_range = engine_jump[static_cast<std::size_t>(level)] > 0
                        ? engine_jump[static_cast<std::size_t>(level)]
                        : kFallbackJumpRange;
  if (fuel_capacity[static_cast<std::size_t>(level)] > 0) {
    ship.fuel_capacity =
        std::min(ship.fuel_capacity, fuel_capacity[static_cast<std::size_t>(level)]);
    ship.fuel = ship.fuel_capacity;
  }
  state.rebuild_equipment_cache(ship);

  // One deterministic battle in the home system, queued the way StartAB does:
  // the staged ships and the queue entry that names the map and the star.
  script_fun::StagedArcadeShip staged;
  staged.team = 0;
  staged.spawn_graph_key = u"Player";
  staged.script_label = u"Slice";
  staged.source_ship = ship_handle;
  const std::uint32_t player_staged = state.stage_arcade_ship(staged);
  script_fun::StagedArcadeShip enemy;
  enemy.team = 1;
  enemy.spawn_graph_key = u"Enemy";
  enemy.script_label = u"Slice";
  enemy.health_scale_percent = 100;
  enemy.damage_scale_percent = 100;
  const std::uint32_t enemy_staged = state.stage_arcade_ship(enemy);

  script_fun::QueuedArcadeBattle battle;
  battle.map_name = kDefaultArcadeMap;
  battle.ships = {player_staged, enemy_staged};
  state.queued_arcade_battles.push_back(battle);
  state.gab_status = 0;

  selected_star_ = home_index;
  jump_target_star_ = -1;
  runtime_.ui.player_star_day_prepared = false;
  prepare_player_star_day();
}

void GameSession::select_star(int index) {
  const int count = static_cast<int>(state().stars.size());
  if (index < 0 || index >= count) {
    return;
  }
  selected_star_ = index;
}

void GameSession::set_jump_target_star(int index) {
  const int count = static_cast<int>(state().stars.size());
  if (index < 0 || index >= count) {
    jump_target_star_ = -1;
    return;
  }
  jump_target_star_ = index;
}

ShipInfo* GameSession::player() noexcept {
  return state().ShipFor(state().player_ship);
}

const ShipInfo* GameSession::player() const noexcept {
  return state().ShipFor(state().player_ship);
}

std::uint32_t GameSession::player_star_handle() const noexcept {
  const ShipInfo* ship = player();
  return ship != nullptr && ship->star >= 0
             ? static_cast<std::uint32_t>(ship->star)
             : 0;
}

int GameSession::player_star_index() const noexcept {
  const std::uint32_t handle = player_star_handle();
  if (handle == 0) {
    return -1;
  }
  for (std::size_t index = 0; index < state().stars.size(); ++index) {
    if (state().stars[index].handle == handle) {
      return static_cast<int>(index);
    }
  }
  return -1;
}

bool GameSession::order_move(float x, float y) {
  ShipInfo* ship = player();
  if (ship == nullptr || ship->speed <= 0 || ship->in_hyperspace) {
    return false;
  }
  // The order goes through the same fields the OrderMove builtin writes, so
  // advance_ship_orders steps it with the travel bridge.
  ship->order = script_fun::k_order_move;
  ship->order_destination_x = x;
  ship->order_destination_y = y;
  ship->order_absolute = true;
  ship->order_target = 0;
  ship->order_data = 0;
  return true;
}

JumpCheck GameSession::check_jump(int target_star_index) const {
  JumpCheck check;
  const ShipInfo* ship = player();
  if (ship == nullptr) {
    check.refusal = JumpRefusal::kNoShip;
    return check;
  }
  const ScriptFunState& state = this->state();
  if (target_star_index < 0 ||
      static_cast<std::size_t>(target_star_index) >= state.stars.size()) {
    check.refusal = JumpRefusal::kNoTarget;
    return check;
  }
  if (ship->in_hyperspace || ship->order == script_fun::k_order_jump) {
    check.refusal = JumpRefusal::kAlreadyInTransit;
    return check;
  }
  const int current = player_star_index();
  if (current < 0 || current == target_star_index) {
    check.refusal = JumpRefusal::kSameStar;
    return check;
  }
  const StarInfo& from = state.stars[static_cast<std::size_t>(current)];
  const StarInfo& to = state.stars[static_cast<std::size_t>(target_star_index)];
  const space::PointF a{static_cast<float>(from.x), static_cast<float>(from.y)};
  const space::PointF b{static_cast<float>(to.x), static_cast<float>(to.y)};
  // The original measures star to star (aShip.pas:9904) and pays that distance
  // in fuel on departure.
  check.distance = static_cast<int>(std::lround(space::point_distance(a, b)));
  check.reach = travel::fuel_limited_jump_range(ship->jump_range, ship->fuel);
  check.days = travel::calculate_jump_travel_days(check.distance);
  if (check.distance > ship->jump_range) {
    check.refusal = JumpRefusal::kOutOfRange;
    return check;
  }
  if (check.distance > ship->fuel || check.distance > check.reach) {
    check.refusal = JumpRefusal::kNotEnoughFuel;
    return check;
  }
  return check;
}

JumpCheck GameSession::order_jump(int target_star_index) {
  const JumpCheck check = check_jump(target_star_index);
  if (!check.ok()) {
    // A refused jump changes nothing: the ship keeps its star and its fuel.
    return check;
  }
  ShipInfo* ship = player();
  ScriptFunState& state = this->state();
  const int current = player_star_index();
  const StarInfo& from = state.stars[static_cast<std::size_t>(current)];
  const StarInfo& to =
      state.stars[static_cast<std::size_t>(target_star_index)];
  // The jump runs through the travel bridge: the fuel is paid on departure and
  // the ship counts down its days in hyperspace, so the star changes only when
  // the countdown ends (aShip.pas:9904, aGalaxy.pas:2609).  The bridge measures
  // the jump from the ship to OrderDestination, so the destination sits at the
  // star-to-star distance from the ship and the fuel it pays is that distance.
  ship->order = script_fun::k_order_jump;
  ship->order_target = to.handle;
  ship->order_destination_x =
      static_cast<float>(ship->x) + static_cast<float>(check.distance);
  ship->order_destination_y = static_cast<float>(ship->y);
  ship->order_absolute = true;
  ship->order_data = static_cast<std::uint32_t>(check.days);
  ship->planet = -1;
  ship->in_space = true;
  ship->transit_origin_star = static_cast<std::int32_t>(from.handle);
  jump_days_remaining_ = check.days;
  jump_target_star_ = target_star_index;
  return check;
}

void GameSession::cancel_order() {
  ShipInfo* ship = player();
  if (ship == nullptr) {
    return;
  }
  ship->order = script_fun::k_order_none;
  ship->order_target = 0;
  ship->order_absolute = false;
  ship->order_data = 0;
  ship->in_hyperspace = false;
  jump_days_remaining_ = 0;
}

void GameSession::prepare_player_star_day() {
  // StartPlayerStarPreparation (ThreadCalc.pas:171): the day of the player's
  // star is prepared and the flag goes up.  The slice prepares it
  // synchronously, so there is no thread to wait for.
  const int index = player_star_index();
  if (index >= 0 && static_cast<std::size_t>(index) < runtime_.stars.size()) {
    turn::prepare_star_next_day(runtime_.stars[static_cast<std::size_t>(index)],
                                true);
  }
  runtime_.ui.player_star_day_prepared = true;
}

void GameSession::step_player_jump() {
  ShipInfo* ship = player();
  if (ship == nullptr || ship->order != script_fun::k_order_jump) {
    return;
  }
  ScriptFunState& state = this->state();
  travel::ShipTravelState travel_ship;
  travel_ship.position = {static_cast<float>(ship->x),
                          static_cast<float>(ship->y)};
  travel_ship.speed = ship->speed;
  travel_ship.order = travel::ShipOrder::kJump;
  travel_ship.order_data = ship->order_data;
  travel_ship.order_destination = {ship->order_destination_x,
                                   ship->order_destination_y};
  travel_ship.in_hyperspace = ship->in_hyperspace;
  travel_ship.jump_committed = ship->in_hyperspace;
  travel_ship.jump_days_remaining = jump_days_remaining_;
  travel_ship.current_star = player_star_index();
  travel_ship.jump_range = ship->jump_range;
  travel_ship.fuel = ship->fuel;
  travel::TravelTarget target;
  target.star_index = jump_target_star_;
  target.point = {0.0f, 0.0f};
  travel::TravelStepContext context;
  travel::advance_ship_order(travel_ship, target, context);

  ship->fuel = travel_ship.fuel;
  ship->in_hyperspace = travel_ship.in_hyperspace;
  jump_days_remaining_ = travel_ship.jump_days_remaining;
  ship->order_data = static_cast<std::uint32_t>(jump_days_remaining_);
  if (travel_ship.order != travel::ShipOrder::kNone) {
    return;
  }
  // The bridge cleared the order: either it refused the departure (range or
  // fuel, and the ship never entered hyperspace) or the countdown ended and the
  // ship is back in normal space.
  if (jump_target_star_ >= 0 &&
      static_cast<std::size_t>(jump_target_star_) < state.stars.size() &&
      travel_ship.current_star == jump_target_star_) {
    // TransferShipsInTransit (aGalaxy.pas:2609): the ship lands in the star it
    // was ordered to.
    const StarInfo& arrived =
        state.stars[static_cast<std::size_t>(jump_target_star_)];
    ship->star = static_cast<std::int32_t>(arrived.handle);
    ship->x = 0;
    ship->y = 0;
    selected_star_ = jump_target_star_;
    runtime_.galaxy.player_star_id =
        static_cast<std::uint32_t>(jump_target_star_);
  }
  // A refused departure keeps the star and the fuel; only the order is gone.
  ship->order = script_fun::k_order_none;
  ship->order_target = 0;
  ship->order_absolute = false;
  ship->order_data = 0;
  ship->transit_origin_star = -1;
  jump_days_remaining_ = 0;
}

TurnReport GameSession::end_turn() {
  TurnReport report;
  report.turn_before = runtime_.galaxy.current_turn;
  transition_busy_ = true;

  if (runtime_.galaxy.stasis_mod_enabled != 0) {
    // In stasis the preparation, CompleteDay and the increment are skipped and
    // the flag still goes up (ThreadCalc.pas:171).
    runtime_.ui.player_star_day_prepared = true;
    report.turn_after = runtime_.galaxy.current_turn;
    transition_busy_ = false;
    return report;
  }

  // ProcessPlayerStarTurn (ThreadCalc.pas:83-100): the player's star, then
  // CompleteDay, then TransferShipsInTransit, then the flag goes down.
  if (!runtime_.ui.player_star_day_prepared) {
    prepare_player_star_day();
  }
  // GetPlayer.NextDay -> PlayerStar.NextDay: the orders of the player's star.
  state().advance_world_step();
  step_player_jump();
  const int index = player_star_index();
  if (index >= 0 && static_cast<std::size_t>(index) < runtime_.stars.size()) {
    // Galaxy.CompleteDay: the day of the player's star closes.
    turn::prepare_star_next_day(runtime_.stars[static_cast<std::size_t>(index)],
                                true);
  }
  runtime_.ui.player_star_day_prepared = false;

  // The galaxy phase: the other stars, the scripts on the current turn, the
  // increment and the remaining steps (TGalaxy.NextDay, aGalaxy.pas:2316).
  const auto result = runtime_.run_turn();
  report.scripts_ran = true;
  for (const turn::TurnStageRecord& stage : result.journal) {
    report.journal.push_back(stage.name);
  }

  // The day of the player's star is prepared again for the new turn.
  prepare_player_star_day();
  report.turn_after = runtime_.galaxy.current_turn;
  transition_busy_ = false;
  return report;
}

bool GameSession::battle_available() const noexcept {
  return !state().queued_arcade_battles.empty();
}

bool GameSession::start_battle() {
  if (battle_running_ || !battle_available()) {
    return false;
  }
  // The queue entry stays until the battle closes, so a defeat leaves the
  // galaxy exactly as it was.
  const script_fun::QueuedArcadeBattle& queued =
      state().queued_arcade_battles.front();
  battle_ = arcade::World{};
  const unsigned int battle_seed =
      runtime_.galaxy.generation_seed ^
      static_cast<unsigned int>(runtime_.galaxy.current_turn);
  // The slice carries no installed ABMap data, so the real .map of the entry
  // cannot be read and the bridge builds the deterministic demo arena; the HUD
  // shows that instead of pretending the real map is there.
  const ArcadeBridgeResult built =
      build_battle(battle_, state(), queued, nullptr, battle_seed);
  battle_map_name_ = built.map_name;
  battle_demo_arena_ = built.demo_arena;
  battle_player_index_ = built.player_index;
  battle_running_ = true;
  screen_ = Screen::kBattle;
  return true;
}

bool GameSession::step_battle() {
  if (!battle_running_) {
    return false;
  }
  battle_.step();
  return battle_.phase() == arcade::ArcadePhase::kBattle;
}

void GameSession::battle_input(double turn_input, double thrust, bool fire) {
  if (!battle_running_ || battle_player_index_ < 0 ||
      static_cast<std::size_t>(battle_player_index_) >=
          battle_.ships().size()) {
    return;
  }
  arcade::Ship& ship =
      battle_.ships()[static_cast<std::size_t>(battle_player_index_)];
  if (!ship.alive) {
    return;
  }
  ship.turn_input = turn_input;
  ship.thrust = thrust;
  if (fire) {
    battle_.fire(battle_player_index_);
  }
}

void GameSession::finish_battle() {
  if (!battle_running_) {
    return;
  }
  last_reward_ = arcade::RewardItem{};
  last_battle_won_ = false;
  const arcade::ArcadePhase phase = battle_.phase();
  if (phase == arcade::ArcadePhase::kVictory) {
    last_battle_won_ = true;
    battle_.take_rewards();
    arcade::SimpleRewardFactory factory;
    arcade::RewardInput input;
    // hostiles_alive(0) counts the ships that are not on the player's team.
    input.living_enemies = battle_.hostiles_alive(0);
    // The original grants the drop unconditionally when no enemy is left
    // (ab_ShipAI.pas:299-302, first branch of the condition); the 50 and 60
    // gates of the other two branches only apply while enemies are still
    // alive.  World::update_phase() reaches kVictory only when
    // hostiles_alive(0) == 0, so a won battle always takes the unconditional
    // branch here.  SimpleRewardFactory takes the gate as a percentage and
    // drops when the roll exceeds it, so 100 means "always"; the factory
    // itself is left alone because the existing slice harness pins its
    // behaviour.
    input.danger = 100;
    arcade::RewardItem item;
    if (factory.make(input, runtime_.galaxy.generation_seed ^
                                 static_cast<unsigned int>(
                                     runtime_.galaxy.current_turn),
                     item)) {
      last_reward_ = item;
      arcade::deliver_reward(state(), state().player_ship, item);
    }
    // The queue entry is dropped after the reward reached the ship.
    if (!state().queued_arcade_battles.empty()) {
      state().queued_arcade_battles.erase(state().queued_arcade_battles.begin());
    }
    state().take_staged_arcade_ships();
    state().gab_status = 0;
  } else if (phase == arcade::ArcadePhase::kDefeat) {
    // The ship is damaged and there is no reward; the galaxy state is left
    // exactly as it was, so the queue keeps its entry.
    if (ShipInfo* ship = player()) {
      ship->hull_points = std::max(1, ship->hull_points / 2);
    }
  }
  // kReachedExit closes the battle without a reward and without touching the
  // queue entry, which keeps the StartAB semantics of the original.
  battle_running_ = false;
  screen_ = Screen::kStarScene;
}

void GameSession::battle_autopilot(double& turn_input, double& thrust,
                                    bool& fire) const {
  turn_input = 0.0;
  thrust = 0.0;
  fire = false;
  if (!battle_running_ || battle_player_index_ < 0 ||
      static_cast<std::size_t>(battle_player_index_) >=
          battle_.ships().size()) {
    return;
  }
  const arcade::Ship& self =
      battle_.ships()[static_cast<std::size_t>(battle_player_index_)];
  if (!self.alive) {
    return;
  }
  // The nearest living hostile decides the aim.
  const arcade::Ship* target = nullptr;
  double best = 1e30;
  for (const arcade::Ship& other : battle_.ships()) {
    if (!other.alive || other.team == self.team) {
      continue;
    }
    const double distance = arcade::spherical_distance(
        self.state, other.state, battle_.config().sphere_radius);
    if (distance < best) {
      best = distance;
      target = &other;
    }
  }
  thrust = 1.0;
  if (target == nullptr) {
    return;
  }
  // The turn input is in degrees per tick and the world clamps it to the turn
  // speed of the ship, so the difference is handed over as it is.
  const double wanted = arcade::bearing_to(self.state, target->state);
  const double difference =
      arcade::heading_difference(self.state.bearing, wanted);
  const double directed = std::abs(difference);
  turn_input = difference;
  // The approach of the world AI (World::update_ai, kApproach): slow down as
  // the nose comes onto the target, so the ship does not fly past it.
  thrust = directed < 45.0 ? arcade::remap_clamped(directed, 0.0, 45.0, 2.5, 0.5)
                           : 0.5;
  if (best < 180.0) {
    // Close in: brake, so the ship stays on the target instead of overshooting.
    thrust = -1.8;
  }
  // The trigger goes down once the nose points at the target, at any distance,
  // exactly as the AI ships fire.
  fire = directed < 5.0;
}

bool GameSession::can_save() const noexcept {
  return !battle_running_ && !transition_busy_ && state().player_ship != 0;
}

void GameSession::restore(runtime::GalaxyRuntime runtime, Screen screen,
                          int selected_star, int jump_target_star,
                          int jump_days_remaining, std::u16string player_name,
                          std::uint32_t seed) {
  runtime_ = std::move(runtime);
  screen_ = screen;
  selected_star_ = selected_star;
  jump_target_star_ = jump_target_star;
  jump_days_remaining_ = jump_days_remaining;
  player_name_ = std::move(player_name);
  seed_ = seed;
  transition_busy_ = false;
  battle_running_ = false;
  battle_demo_arena_ = false;
  battle_player_index_ = -1;
  battle_map_name_.clear();
  battle_ = arcade::World{};
  last_reward_ = arcade::RewardItem{};
  last_battle_won_ = false;
  // The mirror of the clock follows the restored runtime.
  runtime_.sync_script_clock();
}

} // namespace srhd::game::session
