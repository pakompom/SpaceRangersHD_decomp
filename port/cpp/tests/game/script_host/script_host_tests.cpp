#include "srhd/game/runtime/galaxy_runtime.hpp"
#include "srhd/game/script_host/script_host.hpp"
#include "srhd/script/error.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using srhd::game::runtime::GalaxyRuntime;
using srhd::game::script_host::ScriptHost;
using srhd::script::BuiltinArgumentList;
using srhd::script::BuiltinRegistry;
using srhd::script::ScriptError;
using srhd::script::Value;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void check_equal(std::int64_t actual, std::int64_t expected,
                 const std::string& description) {
  if (actual != expected) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (got %lld, expected %lld)\n",
                 description.c_str(), static_cast<long long>(actual),
                 static_cast<long long>(expected));
  }
}

GalaxyRuntime make_runtime() {
  GalaxyRuntime runtime;
  runtime.galaxy.selected_mods = u"AB";
  runtime.galaxy.generation_seed = 12345;
  runtime.galaxy.random_state = 6789;
  runtime.galaxy.current_turn = 10;
  runtime.galaxy.star_count = 2;
  runtime.galaxy.player_star_id = 1;
  runtime.galaxy.war_delta_win = {1, 2, 3};
  runtime.galaxy.pirate_win_type = 5;
  runtime.galaxy.custom_rules.chaotic_random = false;

  runtime.stars.resize(2);
  runtime.stars[0].planet_count = 2;
  runtime.stars[1].days_since_player_visit = 7;
  runtime.stars[1].player_presence_level = 2;

  runtime.turn_state.turns_between_liberation_groups = 30;
  runtime.turn_state.difficulty_factor = 1.0;
  runtime.sync_from_galaxy();
  return runtime;
}

bool throws_script_error(ScriptHost& host, const std::string& source) {
  try {
    host.run(source);
  } catch (const ScriptError&) {
    return true;
  }
  return false;
}

void test_set_turn_and_war_delta() {
  auto runtime = make_runtime();
  ScriptHost host(runtime);
  host.run("SetTurn(GetTurn() + 5); SetWarDelta(2, 7);");

  check_equal(runtime.galaxy.current_turn, 15, "SetTurn updates galaxy");
  check_equal(runtime.turn_state.current_turn, 15, "SetTurn updates turn state");
  check_equal(runtime.galaxy.war_delta_win[2], 7,
              "SetWarDelta updates galaxy");
  check_equal(runtime.turn_state.war_delta_win[2], 7,
              "SetWarDelta updates turn state");
}

void test_read_star_count_and_seed() {
  auto runtime = make_runtime();
  ScriptHost host(runtime);
  host.run("SetWarDelta(0, GetStarCount()); "
           "SetWarDelta(1, GetGenerationSeed()); "
           "SetWarDelta(2, GetRandomState());");

  check_equal(runtime.galaxy.war_delta_win[0], 2,
              "GetStarCount returns galaxy star count");
  check_equal(runtime.galaxy.war_delta_win[1], 12345,
              "GetGenerationSeed returns runtime seed");
  check_equal(runtime.turn_state.war_delta_win[2], 6789,
              "GetRandomState returns runtime random state");
}

void test_loop_and_function_call_host_builtins() {
  auto runtime = make_runtime();
  ScriptHost host(runtime);
  host.run(R"code(
    function bump() {
      SetTurn(GetTurn() + 1);
      SetWarDelta(0, GetWarDelta(0) + 1);
    }
    int i = 0;
    while (i < 3) {
      bump();
      i = i + 1;
    }
  )code");

  check_equal(runtime.galaxy.current_turn, 13,
              "script loop/function drives SetTurn");
  check_equal(runtime.galaxy.war_delta_win[0], 4,
              "script loop/function drives SetWarDelta");
}

void test_registry_extra_is_merged() {
  auto runtime = make_runtime();
  ScriptHost host(runtime);
  BuiltinRegistry extra;
  extra.add("HostBump", [](BuiltinArgumentList& av) {
    av[0] = Value::from_int(av.size() > 1 ? av[1].as_int() + 1 : 1);
  });
  host.run("SetTurn(GetTurn() + HostBump(4));", std::move(extra));
  check_equal(runtime.galaxy.current_turn, 15,
              "run(source, registry_extra) merges extra builtins");
}

void test_invalid_arguments() {
  auto runtime = make_runtime();
  ScriptHost host(runtime);

  check(throws_script_error(host, "SetWarDelta(3, 1);"),
        "war delta index above range is rejected");
  check(throws_script_error(host, "GetWarDelta(-1);"),
        "negative war delta index is rejected");
  check(throws_script_error(host, "SetWarDelta(0);"),
        "SetWarDelta arity is checked");
  check(throws_script_error(host, "GetTurn(1);"),
        "GetTurn arity is checked");
  check(throws_script_error(host, "SetTurn(\"x\");"),
        "SetTurn type is checked");
  check(throws_script_error(host, "SetRandomState(1.5);"),
        "SetRandomState rejects non-integer type");

  check_equal(runtime.galaxy.current_turn, 10,
              "failed scripts do not change the turn");
  check_equal(runtime.galaxy.war_delta_win[2], 3,
              "failed scripts do not change war deltas");
}

void test_save_restore_preserves_script_changes() {
  auto runtime = make_runtime();
  ScriptHost host(runtime);
  host.run("SetTurn(GetTurn() + 5); "
           "SetWarDelta(2, 7); "
           "SetRandomState(GetRandomState() + 1);");

  const auto expected_hash = runtime.state_hash();
  const auto bytes = runtime.save();
  check(bytes.size() > 64, "runtime save is not empty");

  GalaxyRuntime restored;
  restored.load(bytes);

  check_equal(restored.state_hash(), expected_hash,
              "save/load preserves state hash after script changes");
  check_equal(restored.galaxy.current_turn, 15,
              "save/load preserves script turn");
  check_equal(restored.turn_state.current_turn, 15,
              "save/load preserves script turn state");
  check_equal(restored.galaxy.war_delta_win[2], 7,
              "save/load preserves script war delta");
  check_equal(restored.galaxy.random_state, 6790,
              "save/load preserves script random state");
}

// The hash line of the existing srhd_vita_slice harness.  verify_vita_run.py
// pins it as
//   script: turn 33 war 5 -2 7 seed 123456 stars 2 hash 0_1078777306 roundtrip 1
// so a change to GalaxyRuntime::state_hash() that moves the value breaks an
// accepted Vita3K run.  The guard below reproduces that scenario on the host
// and fails before such a change reaches the slice.
void test_slice_script_line_hash_is_pinned() {
  GalaxyRuntime runtime;
  runtime.galaxy.generation_seed = 12345;
  runtime.galaxy.random_state = 6789;
  runtime.galaxy.current_turn = 10;
  runtime.galaxy.star_count = 2;
  runtime.galaxy.war_delta_win = {1, 2, 3};
  runtime.sync_from_galaxy();

  ScriptHost host(runtime);
  host.run(R"code(
      function AdvanceTurns(limit) {
        int total = 0;
        for (int i = 0; i < limit; i = i + 1) {
          total = total + GetTurn() + 1;
        }
        result = total;
      }
      SetTurn(AdvanceTurns(3));
      SetWarDelta(0, 5);
      SetWarDelta(1, -2);
      SetWarDelta(2, 7);
      SetRandomState(123456);
  )code");

  const std::uint64_t hash_before = runtime.state_hash();
  const auto saved = runtime.save();
  runtime.load(saved);
  const std::uint64_t hash_after = runtime.state_hash();

  check_equal(runtime.galaxy.current_turn, 33, "slice script turn is 33");
  check_equal(runtime.galaxy.war_delta_win[0], 5, "slice war delta 0");
  check_equal(runtime.galaxy.war_delta_win[1], -2, "slice war delta 1");
  check_equal(runtime.galaxy.war_delta_win[2], 7, "slice war delta 2");
  check_equal(runtime.galaxy.random_state, 123456, "slice random state");
  check_equal(runtime.galaxy.star_count, 2, "slice star count");
  // The value the slice log pins: 0_1078777306, i.e. the high half is zero.
  check_equal(static_cast<long long>(hash_before >> 32), 0,
              "slice hash high half is 0");
  check_equal(static_cast<long long>(hash_before & 0xffffffffu), 1078777306LL,
              "slice hash low half is the pinned 1078777306");
  check(hash_before == hash_after, "slice round trip keeps the hash");
}

} // namespace

int main() {
  test_set_turn_and_war_delta();
  test_read_star_count_and_seed();
  test_loop_and_function_call_host_builtins();
  test_registry_extra_is_merged();
  test_invalid_arguments();
  test_save_restore_preserves_script_changes();
  test_slice_script_line_hash_is_pinned();

  if (failures != 0) {
    std::fprintf(stderr, "script_host_tests: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("script_host_tests: OK\n");
  return 0;
}
