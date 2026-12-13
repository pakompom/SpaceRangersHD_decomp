#pragma once

#include "srhd/game/arcade/reward.hpp"
#include "srhd/game/arcade/world.hpp"
#include "srhd/game/config/equipment_config.hpp"
#include "srhd/game/config/hull_series.hpp"
#include "srhd/game/runtime/galaxy_runtime.hpp"
#include "srhd/game/script_fun/script_fun.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace srhd::game::session {

// The screens of the slice.  The front-end moves between them; the session
// keeps the one it is on so a save can bring it back.
enum class Screen : std::uint8_t {
  kNewGame = 0,
  kStarMap = 1,
  kStarScene = 2,
  kBattle = 3,
};

// The configuration a new game is built from.  The fixed parameters of the
// slice (73 stars, 20 sectors, human, default equipment) live in
// GameSession::new_game; a caller that has the language data of an installed
// game hands it in here.
struct NewGameOptions {
  std::u16string player_name;
  std::uint32_t seed = 123456;
  std::optional<config::EquipmentConfig> equipment;
  std::optional<config::HullSeriesTable> hull_series;
};

// Why a jump order was refused.  The slice checks range and fuel up front and
// never changes the star of the ship when it refuses.
enum class JumpRefusal : std::uint8_t {
  kNone = 0,
  kNoShip = 1,
  kSameStar = 2,
  kNoTarget = 3,
  kOutOfRange = 4,
  kNotEnoughFuel = 5,
  kAlreadyInTransit = 6,
};

struct JumpCheck {
  JumpRefusal refusal = JumpRefusal::kNone;
  int distance = 0;
  int reach = 0;   // fuel_limited_jump_range
  int days = 0;    // calculate_jump_travel_days
  bool ok() const noexcept { return refusal == JumpRefusal::kNone; }
};

// What one End Turn did, for the HUD and the tests.
struct TurnReport {
  std::int32_t turn_before = 0;
  std::int32_t turn_after = 0;
  bool scripts_ran = false;
  bool battle_ended = false;
  std::vector<std::string> journal;
};

class GameSession {
 public:
  GameSession();

  // Builds a fresh game: the generated galaxy, the player ship in the home
  // star and one queued battle there.  Deterministic for a given seed.
  void new_game(const NewGameOptions& options);

  // --- queries -----------------------------------------------------------
  const runtime::GalaxyRuntime& runtime() const noexcept { return runtime_; }
  runtime::GalaxyRuntime& runtime() noexcept { return runtime_; }
  script_fun::ScriptFunState& state() noexcept { return runtime_.scripts.state(); }
  const script_fun::ScriptFunState& state() const noexcept {
    return runtime_.scripts.state();
  }

  Screen screen() const noexcept { return screen_; }
  void set_screen(Screen screen) noexcept { screen_ = screen; }
  // 0-based index into runtime.stars and runtime.scripts.state().stars.
  int selected_star() const noexcept { return selected_star_; }
  void select_star(int index);
  int jump_target_star() const noexcept { return jump_target_star_; }
  void set_jump_target_star(int index);
  const std::u16string& player_name() const noexcept { return player_name_; }
  std::uint32_t seed() const noexcept { return seed_; }
  bool player_star_day_prepared() const noexcept {
    return runtime_.ui.player_star_day_prepared;
  }
  // True while the turn transition or a battle runs: saving is refused then.
  bool transition_busy() const noexcept { return transition_busy_; }

  script_fun::ShipInfo* player() noexcept;
  const script_fun::ShipInfo* player() const noexcept;
  // 0-based index of the star the player ship is in, -1 without a ship.
  int player_star_index() const noexcept;
  std::uint32_t player_star_handle() const noexcept;

  // --- orders ------------------------------------------------------------
  // Move inside the player's star system to the given point.
  bool order_move(float x, float y);
  // Jump to the star selected on the map; refuses without changing anything
  // when the star is out of range or the fuel is short.
  JumpCheck check_jump(int target_star_index) const;
  JumpCheck order_jump(int target_star_index);
  // Clears the pending order and the transit flags.
  void cancel_order();

  // --- turn --------------------------------------------------------------
  // The synchronous turn of the original: the player's star, then the galaxy.
  TurnReport end_turn();
  // Days a jump still needs, 0 when the ship is not in transit.
  int jump_days_remaining() const noexcept { return jump_days_remaining_; }

  // --- battle ------------------------------------------------------------
  bool battle_available() const noexcept;
  // Starts the first queued battle.  Returns false when the queue is empty.
  bool start_battle();
  bool battle_running() const noexcept { return battle_running_; }
  arcade::World& battle() noexcept { return battle_; }
  const arcade::World& battle() const noexcept { return battle_; }
  bool battle_used_demo_arena() const noexcept { return battle_demo_arena_; }
  const std::u16string& battle_map_name() const noexcept {
    return battle_map_name_;
  }
  // Index of the ship the front-end flies, -1 before the battle starts.
  int battle_player_index() const noexcept { return battle_player_index_; }
  // Steps the battle one tick.  Returns false when the battle is over.
  bool step_battle();
  // Feeds one frame of input to the ship the front-end flies: the turn
  // (-100..100), the thrust and the trigger.
  void battle_input(double turn_input, double thrust, bool fire);
  // Computes one frame of input that turns the ship toward the nearest hostile
  // and fires once the nose is on it.  The scripted acceptance route and the
  // host tests use it, so a battle finishes deterministically without a pad.
  void battle_autopilot(double& turn_input, double& thrust, bool& fire) const;
  // Closes a finished battle and returns to the star scene.  A victory hands
  // the reward to the player ship and drops the queue entry.
  void finish_battle();
  // The reward the last finished battle delivered, for the HUD and the tests.
  const arcade::RewardItem& last_reward() const noexcept {
    return last_reward_;
  }
  bool last_battle_won() const noexcept { return last_battle_won_; }

  // --- save --------------------------------------------------------------
  bool can_save() const noexcept;
  // The hash of the whole runtime, including the remaining-turn state and the
  // interface state that travel in the slice save; a save/load round trip is
  // proven with it.  GalaxyRuntime::state_hash() keeps the narrower coverage
  // the existing srhd_vita_slice harness pins.
  std::uint64_t state_hash() const { return runtime_.full_state_hash(); }
  // Replaces the whole state with the one of a parsed save.  The caller
  // validated the document; the session drops any running battle and the
  // pending transition.
  void restore(runtime::GalaxyRuntime runtime, Screen screen, int selected_star,
               int jump_target_star, int jump_days_remaining,
               std::u16string player_name, std::uint32_t seed);

 private:
  void prepare_player_star_day();
  void step_player_jump();

  runtime::GalaxyRuntime runtime_;
  Screen screen_ = Screen::kNewGame;
  int selected_star_ = 0;
  int jump_target_star_ = -1;
  std::u16string player_name_;
  std::uint32_t seed_ = 123456;
  bool transition_busy_ = false;

  bool battle_running_ = false;
  bool battle_demo_arena_ = false;
  int battle_player_index_ = -1;
  std::u16string battle_map_name_;
  int jump_days_remaining_ = 0;
  arcade::World battle_;
  arcade::RewardItem last_reward_;
  bool last_battle_won_ = false;
};

} // namespace srhd::game::session
