#include "srhd/game/robot/bridge.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <string_view>

namespace srhd::game::robot {

BattleOutcome run_planetary_battle(const RobotBattleRequest& request,
                                   IRobotInterface& robot_interface,
                                   const RobotHost& host) {
  BattleOutcome outcome;
  robot_interface.initialize(host.callbacks);
  if (robot_interface.support() != kSupportAllowed) {
    outcome.result = kBattleResultUnsupported;
    outcome.error = true;
    return outcome;
  }

  if (host.before_run) {
    host.before_run();
  }

  DisplaySettings settings = host.settings;
  settings.brightness = host.robot_brightness / 2.0f + 0.5f;
  settings.contrast = host.robot_contrast / 2.0f + 0.5f;
  settings.color_depth = 32;
  outcome.statistics.fill(0);

  std::int32_t raw_result = kBattleResultInterrupted;
  try {
    raw_result = robot_interface.run(
        request.map_file_name, settings, host.language, request.start_text,
        request.win_text, request.loss_text, request.terron_name,
        outcome.statistics);
  } catch (const std::exception&) {
    outcome.error = true;
  } catch (...) {
    outcome.error = true;
  }
  outcome.result = raw_result;
  if (raw_result >= kBattleErrorBase) {
    outcome.result = raw_result - kBattleErrorBase;
    outcome.error = true;
    outcome.warning = outcome.result >= kBattleResultInterrupted;
  }
  if (outcome.result == kBattleResultExit && !outcome.error) {
    if (host.request_exit) {
      host.request_exit();
    }
    outcome.exit_requested = true;
    return outcome;
  }

  if (host.after_run) {
    host.after_run();
  }
  if (outcome.result == kBattleResultCompleted && request.map_id.has_value()) {
    const auto elapsed_ms =
        static_cast<std::int64_t>(outcome.statistics[0]);
    const auto score =
        static_cast<std::int32_t>(-elapsed_ms / 1000);
    const std::int32_t level = request.difficulty == 1 ? 2 : 1;
    if (host.record_completion) {
      host.record_completion(*request.map_id, score, level);
      outcome.completion_recorded = true;
    }
  }
  if (host.return_to_menu) {
    host.return_to_menu();
  }
  outcome.return_requested = true;
  return outcome;
}

BattleOutcome run_planetary_battle(const RobotBattleRequest& request,
                                   IRobotInterface* robot_interface,
                                   const RobotHost& host) {
  if (robot_interface == nullptr) {
    BattleOutcome outcome;
    outcome.error = true;
    outcome.result = kBattleResultNoInterface;
    return outcome;
  }
  return run_planetary_battle(request, *robot_interface, host);
}

} // namespace srhd::game::robot
