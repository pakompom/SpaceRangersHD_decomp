#include "srhd/game/robot/bridge.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace {

using namespace srhd::game::robot;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

class FakeRobotInterface : public IRobotInterface {
public:
  int support_result = kSupportAllowed;
  std::int32_t run_result = kBattleResultInterrupted;

  int initialize_calls = 0;
  int finalize_calls = 0;
  int support_calls = 0;
  int run_calls = 0;
  bool callbacks_wired = false;
  DisplaySettings seen_settings;
  std::string seen_map;
  std::string seen_language;
  std::string seen_start;
  std::string seen_win;
  std::string seen_terron;
  std::array<std::int32_t, kBattleStatisticsCount> stats_at_entry{};

  void initialize(const RobotCallbacks& callbacks) override {
    ++initialize_calls;
    callbacks_wired = static_cast<bool>(callbacks.play_sound);
  }

  void finalize() override { ++finalize_calls; }

  int support() override {
    ++support_calls;
    return support_result;
  }

  std::int32_t run(
      std::string_view map_name, const DisplaySettings& settings,
      std::string_view language, std::string_view start_text,
      std::string_view win_text, std::string_view loss_text,
      std::string_view terron_name,
      std::array<std::int32_t, kBattleStatisticsCount>& statistics) override {
    ++run_calls;
    seen_map = std::string(map_name);
    seen_settings = settings;
    seen_language = std::string(language);
    seen_start = std::string(start_text);
    seen_win = std::string(win_text);
    seen_terron = std::string(terron_name);
    stats_at_entry = statistics;
    statistics[0] = -4500;
    statistics[1] = 7;
    (void)loss_text;
    return run_result;
  }
};

RobotBattleRequest make_request() {
  RobotBattleRequest request;
  request.map_file_name = "alpha.cmap";
  request.start_text = u8"start";
  request.win_text = u8"win";
  request.loss_text = u8"loss";
  request.terron_name = u8"terron";
  return request;
}

void test_bridge_contract() {
  FakeRobotInterface robot;
  RobotHost host;
  host.robot_brightness = 0.5f;
  host.robot_contrast = 0.5f;
  host.language = "Russian";
  host.callbacks.play_sound = [](std::u16string_view) {};
  int before = 0;
  int after = 0;
  host.before_run = [&before]() { ++before; };
  host.after_run = [&after]() { ++after; };
  auto request = make_request();
  request.map_id = 7;
  const auto outcome = run_planetary_battle(request, robot, host);

  check(robot.initialize_calls == 1 && robot.callbacks_wired,
        "callbacks passed to interface initialize");
  check(robot.support_calls == 1 && robot.support_result == kSupportAllowed,
        "support query allows entry");
  check(robot.run_calls == 1 && before == 1 && after == 1,
        "run invoked once with host hooks");
  check(robot.seen_map == "alpha.cmap" && robot.seen_language == "Russian" &&
            robot.seen_start == "start" && robot.seen_win == "win" &&
            robot.seen_terron == "terron",
        "battle request and language forwarded");
  check(std::fabs(robot.seen_settings.brightness - 0.75f) < 1e-6f &&
            std::fabs(robot.seen_settings.contrast - 0.75f) < 1e-6f,
        "brightness and contrast use robot value / 2 + 0.5");
  check(robot.seen_settings.color_depth == 32,
        "color depth forced to 32");
  bool zeroed = true;
  for (const auto value : robot.stats_at_entry) {
    zeroed = zeroed && value == 0;
  }
  check(zeroed, "all six statistics zeroed before run");
  check(outcome.statistics[0] == -4500 && outcome.statistics[1] == 7,
        "statistics returned from run");
}

void test_unsupported_and_missing() {
  FakeRobotInterface robot;
  robot.support_result = 1;
  RobotHost host;
  const auto outcome =
      run_planetary_battle(make_request(), robot, host);
  check(outcome.result == kBattleResultUnsupported && outcome.error,
        "nonzero Support() reports unsupported");
  check(robot.run_calls == 0, "unsupported interface is not run");

  const auto missing =
      run_planetary_battle(make_request(), nullptr, host);
  check(missing.result == kBattleResultNoInterface && missing.error,
        "missing interface reports error");
}

void test_exit_path() {
  FakeRobotInterface robot;
  robot.run_result = kBattleResultExit;
  RobotHost host;
  int exits = 0;
  int after = 0;
  int menu = 0;
  host.request_exit = [&exits]() { ++exits; };
  host.after_run = [&after]() { ++after; };
  host.return_to_menu = [&menu]() { ++menu; };
  const auto outcome =
      run_planetary_battle(make_request(), robot, host);
  check(outcome.result == 0 && outcome.exit_requested && exits == 1,
        "result 0 requests screen-loop exit");
  check(after == 0 && menu == 0 && !outcome.completion_recorded,
        "exit path skips restore and completion");
}

void test_completion_path() {
  for (const int difficulty : {1, 2}) {
    FakeRobotInterface robot;
    robot.run_result = kBattleResultCompleted;
    RobotHost host;
    std::vector<std::tuple<std::int32_t, std::int32_t, std::int32_t>>
        recordings;
    int menu = 0;
    host.record_completion =
        [&recordings](std::int32_t id, std::int32_t score,
                      std::int32_t level) {
          recordings.emplace_back(id, score, level);
        };
    host.return_to_menu = [&menu]() { ++menu; };
    auto request = make_request();
    request.map_id = 7;
    request.difficulty = difficulty;
    const auto outcome = run_planetary_battle(request, robot, host);
    check(outcome.result == 3 && outcome.completion_recorded,
          "result 3 records completion");
    check(recordings.size() == 1 &&
              std::get<0>(recordings[0]) == 7 &&
              std::get<1>(recordings[0]) == 4 &&
              std::get<2>(recordings[0]) == (difficulty == 1 ? 2 : 1),
          "map id, elapsed seconds and difficulty level recorded");
    check(menu == 1 && outcome.return_requested,
          "result 3 returns to robot map menu");
  }

  FakeRobotInterface robot;
  robot.run_result = kBattleResultCompleted;
  RobotHost host;
  int recordings = 0;
  host.record_completion = [&recordings](std::int32_t, std::int32_t,
                                         std::int32_t) { ++recordings; };
  const auto outcome =
      run_planetary_battle(make_request(), robot, host);
  check(!outcome.completion_recorded && recordings == 0,
        "result 3 without map id does not record completion");
}

void test_error_codes() {
  FakeRobotInterface robot;
  robot.run_result = 100;
  RobotHost host;
  int exits = 0;
  int menu = 0;
  host.request_exit = [&exits]() { ++exits; };
  host.return_to_menu = [&menu]() { ++menu; };
  auto outcome = run_planetary_battle(make_request(), robot, host);
  check(outcome.result == 0 && outcome.error && !outcome.warning,
        "result 100 decodes to error with code 0");
  check(exits == 0 && menu == 1, "error result does not exit screen loop");

  robot.run_result = 101;
  outcome = run_planetary_battle(make_request(), robot, host);
  check(outcome.result == 1 && outcome.error && outcome.warning,
        "result 101 decodes to warning");

  robot.run_result = 103;
  auto request = make_request();
  request.map_id = 3;
  int recordings = 0;
  host.record_completion = [&recordings](std::int32_t, std::int32_t,
                                         std::int32_t) { ++recordings; };
  outcome = run_planetary_battle(request, robot, host);
  check(outcome.result == 3 && outcome.error && recordings == 1,
        "result 103 warns but still records completion as native FRun");

  robot.run_result = kBattleResultInterrupted;
  outcome = run_planetary_battle(make_request(), robot, host);
  check(outcome.result == 1 && !outcome.error && !outcome.exit_requested,
        "result 1 returns to menu without error");
}

} // namespace

int main() {
  test_bridge_contract();
  test_unsupported_and_missing();
  test_exit_path();
  test_completion_path();
  test_error_codes();
  return failures == 0 ? 0 : 1;
}
