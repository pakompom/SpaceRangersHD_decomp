#include "srhd/game/session/slice_save.hpp"

#include <cstdio>
#include <cstring>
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
using srhd::game::session::NewGameOptions;
using srhd::game::session::Screen;
using srhd::game::session::SliceFrontEnd;
using srhd::game::session::SliceSaveDocument;

// A game with a few turns, an order and a moved selection.
GameSession make_session(std::uint32_t seed) {
  NewGameOptions options;
  options.player_name = u"Saver";
  options.seed = seed;
  GameSession session;
  session.new_game(options);
  session.end_turn();
  session.end_turn();
  session.select_star(5);
  session.set_jump_target_star(9);
  return session;
}

// A save survives the round trip: the hash, the remaining state, the flag of
// the prepared day and the front-end position come back.
void test_round_trip() {
  GameSession session = make_session(9001);
  const std::uint64_t hash = session.state_hash();
  const std::int32_t turn = session.runtime().galaxy.current_turn;
  const bool prepared = session.player_star_day_prepared();
  const std::int32_t money = session.player()->money;
  const std::size_t stars = session.state().stars.size();

  SliceFrontEnd front_end;
  front_end.screen = Screen::kStarScene;
  front_end.selected_star = 5;
  front_end.jump_target_star = 9;
  front_end.jump_days_remaining = 0;
  const std::vector<std::uint8_t> bytes =
      srhd::game::session::save_slice(session, front_end);

  GameSession restored;
  srhd::game::session::load_slice(restored, bytes);
  check_equal(static_cast<long long>(restored.state_hash()),
              static_cast<long long>(hash),
              "the state hash survives the round trip");
  check_equal(restored.runtime().galaxy.current_turn, turn,
              "the turn survives the round trip");
  check_equal(restored.player_star_day_prepared() ? 1 : 0, prepared ? 1 : 0,
              "player_star_day_prepared survives the round trip");
  check_equal(restored.player()->money, money, "the money survives");
  check_equal(static_cast<long long>(restored.state().stars.size()),
              static_cast<long long>(stars), "the stars survive");
  check_equal(static_cast<long long>(restored.screen()),
              static_cast<long long>(Screen::kStarScene),
              "the screen survives");
  check_equal(restored.selected_star(), 5, "the selected star survives");
  check_equal(restored.jump_target_star(), 9, "the jump target survives");
  check(restored.player_name() == u"Saver", "the player name survives");
  check_equal(static_cast<long long>(restored.seed()), 9001,
              "the seed survives");
  check(restored.runtime().remaining.ranger_quotas ==
            session.runtime().remaining.ranger_quotas,
        "the remaining quotas survive");

  // The restored session keeps playing the same way.
  const auto before = session.end_turn();
  const auto after = restored.end_turn();
  check_equal(after.turn_after, before.turn_after,
              "the restored game advances the same way");
  check_equal(static_cast<long long>(restored.state_hash()),
              static_cast<long long>(session.state_hash()),
              "the restored game keeps the same state after a turn");
}

// The remaining-turn state is really carried, not rebuilt from defaults.
void test_remaining_state_carried() {
  GameSession session = make_session(1234);
  session.runtime().remaining.ranger_quotas = {7, 8, 9, 10, 11};
  session.runtime().remaining.planet_news.push_back({42});
  session.runtime().ui.map_center_x = 321;
  session.runtime().ui.shown_player_tips = 4;
  const std::vector<std::uint8_t> bytes =
      srhd::game::session::save_slice(session);

  GameSession restored;
  srhd::game::session::load_slice(restored, bytes);
  check(restored.runtime().remaining.ranger_quotas ==
            session.runtime().remaining.ranger_quotas,
        "the remaining quotas are carried");
  check_equal(static_cast<long long>(
                  restored.runtime().remaining.planet_news.size()),
              1, "the remaining planet news is carried");
  check_equal(restored.runtime().remaining.planet_news[0].turn, 42,
              "the remaining news turn is carried");
  check_equal(restored.runtime().ui.map_center_x, 321,
              "the interface state is carried");
  check_equal(restored.runtime().ui.shown_player_tips, 4,
              "the shown tips are carried");
  check_equal(static_cast<long long>(restored.state_hash()),
              static_cast<long long>(session.state_hash()),
              "the hash covers the remaining state and the interface");
}

// A foreign or damaged file is refused and leaves the live session alone.
void test_rejects_bad_files() {
  GameSession session = make_session(555);
  const std::vector<std::uint8_t> bytes =
      srhd::game::session::save_slice(session);
  const std::uint64_t hash = session.state_hash();

  GameSession live = make_session(777);
  const std::uint64_t live_hash = live.state_hash();

  // A file of another format.
  std::vector<std::uint8_t> foreign = bytes;
  foreign[0] ^= 0xFF;
  bool refused = false;
  try {
    srhd::game::session::load_slice(live, foreign);
  } catch (const srhd::game::session::SliceSaveError&) {
    refused = true;
  }
  check(refused, "a file with a foreign magic is refused");
  check_equal(static_cast<long long>(live.state_hash()),
              static_cast<long long>(live_hash),
              "a refused file leaves the live state untouched");

  // A file with a damaged payload.
  std::vector<std::uint8_t> damaged = bytes;
  damaged[damaged.size() / 2] ^= 0x5A;
  refused = false;
  try {
    srhd::game::session::load_slice(live, damaged);
  } catch (const srhd::game::session::SliceSaveError&) {
    refused = true;
  }
  check(refused, "a file with a bad checksum is refused");
  check_equal(static_cast<long long>(live.state_hash()),
              static_cast<long long>(live_hash),
              "a damaged file leaves the live state untouched");

  // A truncated file.
  std::vector<std::uint8_t> truncated(bytes.begin(), bytes.begin() + 6);
  refused = false;
  try {
    srhd::game::session::load_slice(live, truncated);
  } catch (const srhd::game::session::SliceSaveError&) {
    refused = true;
  }
  check(refused, "a truncated file is refused");

  // A file of another version.
  std::vector<std::uint8_t> other_version = bytes;
  other_version[4] = 0x7F;
  refused = false;
  try {
    srhd::game::session::load_slice(live, other_version);
  } catch (const srhd::game::session::SliceSaveError&) {
    refused = true;
  }
  check(refused, "a file of another version is refused");

  // The original save still loads.
  GameSession restored;
  srhd::game::session::load_slice(restored, bytes);
  check_equal(static_cast<long long>(restored.state_hash()),
              static_cast<long long>(hash), "the good file still loads");
}

// Saving is refused during a battle, and the file write is atomic.
void test_file_round_trip() {
  GameSession session = make_session(4242);
  const std::vector<std::uint8_t> bytes =
      srhd::game::session::save_slice(session);
  const std::u16string path = srhd::game::session::slice_save_path(u"/tmp");

  check(srhd::game::session::write_slice_file(path, bytes),
        "the save is written to the slot");
  std::vector<std::uint8_t> read;
  check(srhd::game::session::read_slice_file(path, read),
        "the slot is read back");
  check(read == bytes, "the slot holds the same bytes");

  // An interrupted write keeps the old slot: the temporary file is written and
  // renamed, so a failed write must not touch the slot.
  const std::vector<std::uint8_t> other =
      srhd::game::session::save_slice(make_session(1));
  check(srhd::game::session::write_slice_file(path, other),
        "the slot is overwritten");
  srhd::game::session::read_slice_file(path, read);
  check(read == other, "the new bytes are in the slot");

  // A write into a directory that does not exist fails without touching the
  // old slot.
  const std::u16string bad = u"/tmp/definitely-missing-dir/slice.sav";
  check(!srhd::game::session::write_slice_file(bad, bytes),
        "a write into a missing directory fails");
  srhd::game::session::read_slice_file(path, read);
  check(read == other, "a failed write leaves the old slot valid");

  // The battle refuses a save.
  GameSession battle = make_session(99);
  check(battle.start_battle(), "the battle starts");
  bool refused = false;
  try {
    srhd::game::session::save_slice(battle);
  } catch (const srhd::game::session::SliceSaveError&) {
    refused = true;
  }
  check(refused, "saving during a battle is refused");
}

} // namespace

int main() {
  test_round_trip();
  test_remaining_state_carried();
  test_rejects_bad_files();
  test_file_round_trip();
  if (failures == 0) {
    std::printf("slice_save_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
