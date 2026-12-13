#include "srhd/game/session/game_session.hpp"

#include "srhd/game/arcade/world.hpp"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}

void check_equal(long long actual, long long expected, const char* what) {
  if (actual != expected) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (got %lld, want %lld)\n", what, actual,
                 expected);
  }
}

using srhd::game::session::GameSession;
using srhd::game::session::JumpRefusal;
using srhd::game::session::NewGameOptions;
using srhd::game::session::Screen;

// Two runs of one seed build the same game; another seed builds another one.
void test_seed_determinism() {
  NewGameOptions options;
  options.player_name = u"Tester";
  options.seed = 777;

  GameSession first;
  first.new_game(options);
  GameSession second;
  second.new_game(options);

  check(first.state_hash() == second.state_hash(),
        "one seed builds the same game twice");
  check_equal(static_cast<long long>(first.state().stars.size()), 73,
              "the slice generates 73 stars");
  check_equal(static_cast<long long>(first.state().planets.size()),
              static_cast<long long>(second.state().planets.size()),
              "the planet count is stable");

  NewGameOptions other = options;
  other.seed = 778;
  GameSession third;
  third.new_game(other);
  check(first.state_hash() != third.state_hash(),
        "another seed builds another galaxy");
  check(first.state().stars[0].x != third.state().stars[0].x ||
            first.state().stars[0].y != third.state().stars[0].y,
        "another seed moves the stars");

  // An empty seed falls back to the fixed seed of the slice.
  NewGameOptions empty;
  GameSession fallback;
  fallback.new_game(empty);
  check_equal(static_cast<long long>(fallback.seed()), 123456,
              "an empty seed falls back to 123456");
  check(fallback.player_name() == u"Ranger",
        "an empty name falls back to the default name");
}

// The home star is a real star of the generated galaxy and the index the
// runtime uses is the 0-based one.
void test_home_star() {
  NewGameOptions options;
  options.seed = 4242;
  GameSession session;
  session.new_game(options);

  const auto index = static_cast<std::size_t>(
      session.runtime().galaxy.player_star_id);
  check(index < session.runtime().stars.size(),
        "player_star_id indexes a real star of the runtime");
  check(index < session.state().stars.size(),
        "player_star_id indexes a real star of the script state");
  check_equal(session.selected_star(),
              static_cast<long long>(session.runtime().galaxy.player_star_id),
              "the selected star is the home star");
  check(session.player() != nullptr, "the player ship exists");
  check_equal(session.player_star_index(),
              static_cast<long long>(session.runtime().galaxy.player_star_id),
              "the player ship sits in the home star");
  check(session.player_star_day_prepared(),
        "the day of the home star is prepared after the bootstrap");
}

// The bootstrap queues exactly one battle in the home system.
void test_battle_queue() {
  NewGameOptions options;
  options.seed = 31337;
  GameSession session;
  session.new_game(options);

  check_equal(
      static_cast<long long>(session.state().queued_arcade_battles.size()), 1,
      "the bootstrap queues exactly one battle");
  check(!session.state().queued_arcade_battles.front().map_name.empty(),
        "the queued battle names a map");
  check_equal(
      static_cast<long long>(
          session.state().queued_arcade_battles.front().ships.size()),
      2, "the queued battle stages the player and one enemy");
  check(session.battle_available(), "the battle button is active");
  check(!session.battle_running(), "no battle runs before the button");
}

// The turn advances by exactly one, the scripts saw the old number and the
// flag of the prepared day follows the cycle of the original.
void test_end_turn() {
  NewGameOptions options;
  options.seed = 2024;
  GameSession session;
  session.new_game(options);

  const std::int32_t before = session.runtime().galaxy.current_turn;
  check(session.player_star_day_prepared(),
        "the flag is up before the turn");
  const auto report = session.end_turn();
  check_equal(report.turn_after, before + 1, "the turn grows by exactly one");
  check_equal(session.runtime().galaxy.current_turn, before + 1,
              "the canonical clock grew by one");
  check_equal(session.state().turn, before + 1,
              "the script state follows the canonical clock");
  check(report.scripts_ran, "the galaxy phase ran the scripts");
  check(session.player_star_day_prepared(),
        "the flag is up again after the turn");
  check(!report.journal.empty(), "the turn reports its stages");

  // A second turn is deterministic and keeps counting.
  const auto second = session.end_turn();
  check_equal(second.turn_after, before + 2, "the second turn grows again");
  check(!session.transition_busy(), "the transition is over after the turn");
}

// A move order steps the ship with its speed; the position follows the travel
// bridge.
void test_move_order() {
  NewGameOptions options;
  options.seed = 99;
  GameSession session;
  session.new_game(options);

  const std::int32_t start_x = session.player()->x;
  const std::int32_t start_y = session.player()->y;
  const int speed = session.player()->speed;
  check(speed > 0, "the player ship has a positive speed");
  check(session.order_move(static_cast<float>(start_x + speed * 3),
                           static_cast<float>(start_y)),
        "the move order is accepted");
  check_equal(session.player()->order,
              srhd::game::script_fun::k_order_move, "the order is a move");

  session.end_turn();
  const std::int32_t moved_x = session.player()->x;
  check(moved_x > start_x, "the ship moved toward the destination");
  check(moved_x <= start_x + speed * 3, "the ship did not overshoot");

  // The order ends once the destination is reached.
  for (int turn = 0; turn < 4; ++turn) {
    session.end_turn();
  }
  check_equal(session.player()->order,
              srhd::game::script_fun::k_order_none,
              "the move order ends at the destination");
  check_equal(session.player()->x, start_x + speed * 3,
              "the ship arrived at the ordered point");
}

// A jump is refused without changing anything when the star is too far or the
// fuel is short, and an accepted jump takes days and lands in the target.
void test_jump_order() {
  NewGameOptions options;
  options.seed = 5150;
  GameSession session;
  session.new_game(options);

  const int home = session.player_star_index();
  check(home >= 0, "the player starts in a star");
  const std::uint32_t home_handle =
      session.state().stars[static_cast<std::size_t>(home)].handle;

  // Jumping to the star the ship is in is refused.
  const auto same = session.check_jump(home);
  check(same.refusal == JumpRefusal::kSameStar,
        "a jump to the current star is refused");

  // Find a star in range and one out of range.
  int near_star = -1;
  int far_star = -1;
  for (int index = 0; index < static_cast<int>(session.state().stars.size());
       ++index) {
    if (index == home) {
      continue;
    }
    const auto check_jump = session.check_jump(index);
    if (check_jump.ok() && near_star < 0) {
      near_star = index;
    }
    if (check_jump.refusal == JumpRefusal::kOutOfRange && far_star < 0) {
      far_star = index;
    }
  }
  check(near_star >= 0, "the slice has a star within jump range");
  check(far_star >= 0, "the slice has a star out of jump range");

  // A refused jump changes nothing.
  const std::int32_t fuel_before = session.player()->fuel;
  const auto refused = session.order_jump(far_star);
  check(refused.refusal == JumpRefusal::kOutOfRange,
        "a jump beyond the range is refused");
  check_equal(session.player()->fuel, fuel_before,
              "a refused jump spends no fuel");
  check_equal(session.player()->star, static_cast<long long>(home_handle),
              "a refused jump keeps the star");
  check_equal(session.player()->order,
              srhd::game::script_fun::k_order_none,
              "a refused jump leaves no order");

  // A jump without fuel is refused too.
  session.player()->fuel = 1;
  const auto dry = session.order_jump(near_star);
  check(dry.refusal == JumpRefusal::kNotEnoughFuel ||
            dry.refusal == JumpRefusal::kOutOfRange,
        "a jump without fuel is refused");
  check_equal(session.player()->star, static_cast<long long>(home_handle),
              "a dry jump keeps the star");
  session.player()->fuel = fuel_before;

  // An accepted jump pays the fuel up front and takes the computed days.
  const auto accepted = session.order_jump(near_star);
  check(accepted.ok(), "a jump in range with fuel is accepted");
  check(accepted.days >= 2, "a jump takes at least two days");
  check_equal(session.player()->order,
              srhd::game::script_fun::k_order_jump, "the order is a jump");
  check_equal(session.player()->star, static_cast<long long>(home_handle),
              "the ship is still in the origin star when it departs");

  session.end_turn();
  check_equal(session.player()->fuel, fuel_before - accepted.distance,
              "the departure paid the distance in fuel");
  check(session.player()->in_hyperspace, "the ship is in hyperspace");

  for (int day = 0; day < accepted.days + 2; ++day) {
    if (session.player_star_index() == near_star) {
      break;
    }
    session.end_turn();
  }
  check_equal(session.player_star_index(), near_star,
              "the ship arrives in the target star");
  check(!session.player()->in_hyperspace, "the ship left hyperspace");
  check_equal(session.player()->order,
              srhd::game::script_fun::k_order_none,
              "the jump order ended on arrival");
  check_equal(session.selected_star(), near_star,
              "the map follows the ship to the new star");
}

// The battle only starts on the button; an input frame turns and arms the ship
// the front-end flies.
void test_battle() {
  NewGameOptions options;
  options.seed = 8086;
  GameSession session;
  session.new_game(options);

  check(!session.battle_running(), "no battle runs before the button");
  check(session.start_battle(), "the battle starts on the button");
  check(session.battle_running(), "the battle is running");
  check_equal(static_cast<long long>(session.screen()),
              static_cast<long long>(Screen::kBattle),
              "the screen is the battle");
  check(session.battle_used_demo_arena(),
        "the slice reports the demo arena it uses");
  check(!session.can_save(), "saving is refused during a battle");
  check_equal(session.battle_player_index(), 0,
              "the first staged ship is the one the front-end flies");
  check_equal(static_cast<long long>(session.battle().ships().size()), 2,
              "the battle holds the two staged ships");

  const double bearing_before = session.battle().ships()[0].state.bearing;
  const std::size_t shots_before = session.battle().projectiles().size();
  session.battle_input(100.0, 1.0, true);
  check(session.battle().projectiles().size() > shots_before,
        "the trigger arms a shot");
  session.step_battle();
  check(session.battle().ships()[0].state.bearing != bearing_before,
        "the turn input turns the ship");
  session.battle_input(0.0, 0.0, false);

  // A second start is refused while the battle runs.
  check(!session.start_battle(), "a running battle cannot be restarted");
  session.finish_battle();
  check(!session.battle_running(), "the battle is closed");
}

// The autopilot of the scripted route aims at the nearest hostile and wins the
// battle on its own, so the acceptance route finishes without a pad.
void test_battle_autopilot() {
  NewGameOptions options;
  options.seed = 8086;
  GameSession session;
  session.new_game(options);
  check(session.start_battle(), "the battle starts");

  int ticks = 0;
  while (session.battle_running() && ticks < 60000) {
    double turn = 0.0;
    double thrust = 0.0;
    bool fire = false;
    session.battle_autopilot(turn, thrust, fire);
    session.battle_input(turn, thrust, fire);
    if (!session.step_battle()) {
      break;
    }
    ++ticks;
  }
  check(ticks > 0 && ticks < 60000,
        "the autopilot finishes the battle in a bounded number of ticks");
  check_equal(static_cast<long long>(session.battle().phase()),
              static_cast<long long>(
                  srhd::game::arcade::ArcadePhase::kVictory),
              "the autopilot wins the battle");
  session.finish_battle();
  check(session.last_battle_won(), "the session records the victory");
  check(!session.battle_available(), "the queue is empty after the victory");
  // A won battle leaves no enemy alive, and the original grants the drop
  // unconditionally in that case (ab_ShipAI.pas:299-302), so the reward
  // always reaches the ship.
  check(session.last_reward().kind !=
            srhd::game::arcade::RewardKind::kNone,
        "a won battle always hands out a reward");
}

// A defeat leaves the galaxy exactly as it was: the queue keeps its entry and
// no reward is handed out.
void test_battle_defeat() {
  NewGameOptions options;
  options.seed = 8086;
  GameSession session;
  session.new_game(options);
  check(session.start_battle(), "the battle starts");

  session.battle().kill_ship(session.battle_player_index());
  session.step_battle();
  check_equal(static_cast<long long>(session.battle().phase()),
              static_cast<long long>(srhd::game::arcade::ArcadePhase::kDefeat),
              "losing the ship ends the battle in defeat");

  const std::int32_t money_before = session.player()->money;
  const std::size_t queue_before = session.state().queued_arcade_battles.size();
  const std::int32_t turn_before = session.runtime().galaxy.current_turn;
  const std::size_t stars_before = session.state().stars.size();
  session.finish_battle();
  check(!session.last_battle_won(), "the session records the defeat");
  check_equal(static_cast<long long>(
                  session.state().queued_arcade_battles.size()),
              static_cast<long long>(queue_before),
              "a defeat keeps the queue entry");
  check_equal(session.player()->money, money_before,
              "a defeat gives no money");
  check(session.battle_available(),
        "the battle button stays active after a defeat");
  check_equal(session.runtime().galaxy.current_turn, turn_before,
              "a defeat does not move the clock");
  check_equal(static_cast<long long>(session.state().stars.size()),
              static_cast<long long>(stars_before),
              "a defeat leaves the galaxy alone");
  check(session.can_save(), "saving is allowed again after the battle");
}

// A won battle hands the reward to the ship and empties the queue.
void test_battle_victory() {
  NewGameOptions options;
  options.seed = 8086;
  GameSession session;
  session.new_game(options);
  check(session.start_battle(), "the battle starts");

  // Clear the enemies the way the front-end would after the player won, then
  // let the world notice it.
  srhd::game::arcade::World& world = session.battle();
  for (std::size_t index = 0; index < world.ships().size(); ++index) {
    if (world.ships()[index].team != 0) {
      world.kill_ship(static_cast<int>(index));
    }
  }
  session.step_battle();
  check_equal(static_cast<long long>(world.phase()),
              static_cast<long long>(srhd::game::arcade::ArcadePhase::kVictory),
              "clearing the enemies wins the battle");

  const std::int32_t money_before = session.player()->money;
  session.finish_battle();
  check(session.last_battle_won(), "the session records the victory");
  check(!session.battle_available(), "the queue is empty after the victory");
  check(session.player()->money > money_before ||
            session.last_reward().kind != srhd::game::arcade::RewardKind::kNone,
        "the reward reached the player ship");
  check(session.state().staged_arcade_ships.empty(),
        "the staged ships are taken after the victory");
  check_equal(static_cast<long long>(session.screen()),
              static_cast<long long>(Screen::kStarScene),
              "the session returns to the star scene");
}

// A defeat does not break the galaxy: the turn still runs afterwards.
void test_turn_after_battle() {
  NewGameOptions options;
  options.seed = 606;
  GameSession session;
  session.new_game(options);
  check(session.start_battle(), "the battle starts");
  session.battle().kill_ship(session.battle_player_index());
  session.step_battle();
  session.finish_battle();
  const std::int32_t before = session.runtime().galaxy.current_turn;
  const auto report = session.end_turn();
  check_equal(report.turn_after, before + 1,
              "the turn still advances after a battle");
}

} // namespace

int main() {
  test_seed_determinism();
  test_home_star();
  test_battle_queue();
  test_end_turn();
  test_move_order();
  test_jump_order();
  test_battle();
  test_battle_autopilot();
  test_battle_defeat();
  test_battle_victory();
  test_turn_after_battle();
  if (failures == 0) {
    std::printf("session_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
