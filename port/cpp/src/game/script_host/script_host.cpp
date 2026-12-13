#include "srhd/game/script_host/script_host.hpp"

#include "srhd/script/error.hpp"
#include "srhd/script/program.hpp"
#include "srhd/script/value.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace srhd::game::script_host {
namespace {

using srhd::script::BuiltinArgumentList;
using srhd::script::BuiltinRegistry;
using srhd::script::ScriptError;
using srhd::script::Value;
using srhd::script::ValueKind;

constexpr int kWarDeltaCount = 3;

void require_argc(const BuiltinArgumentList& arguments, std::size_t expected,
                  std::string_view name) {
  // arguments[0] is the result slot; the remaining entries are script args.
  const std::size_t provided = arguments.empty() ? 0 : arguments.size() - 1;
  if (provided != expected) {
    throw ScriptError(std::string(name) + " expects " +
                      std::to_string(expected) + " argument(s), got " +
                      std::to_string(provided));
  }
}

bool is_integer(const Value& value) {
  return value.kind() == ValueKind::Int || value.kind() == ValueKind::Dword;
}

std::int32_t require_int(const BuiltinArgumentList& arguments,
                         std::size_t index, std::string_view name) {
  const Value& value = arguments[index];
  if (!is_integer(value)) {
    throw ScriptError(std::string(name) + ": argument " +
                      std::to_string(index) + " must be an integer");
  }
  return value.as_int();
}

std::uint32_t require_dword(const BuiltinArgumentList& arguments,
                            std::size_t index, std::string_view name) {
  const Value& value = arguments[index];
  if (!is_integer(value)) {
    throw ScriptError(std::string(name) + ": argument " +
                      std::to_string(index) + " must be an integer");
  }
  return value.as_dword();
}

int require_war_index(const BuiltinArgumentList& arguments,
                      std::string_view name) {
  const std::int32_t index = require_int(arguments, 1, name);
  if (index < 0 || index >= kWarDeltaCount) {
    throw ScriptError(std::string(name) + ": index must be in 0.." +
                      std::to_string(kWarDeltaCount - 1));
  }
  return index;
}

void set_turn(runtime::GalaxyRuntime& runtime, std::int32_t turn) {
  runtime.galaxy.current_turn = turn;
  runtime.turn_state.current_turn = turn;
  // The host script writes the canonical counter only.  The script state is
  // brought up to date by GalaxyRuntime::run_turn(), which is where the turn
  // of the scripts is meaningful; a host that only pokes the counter leaves
  // the serialized script state exactly as the existing slice harness pins it.
}

void set_war_delta(runtime::GalaxyRuntime& runtime, int index,
                   std::int32_t value) {
  runtime.galaxy.war_delta_win[static_cast<std::size_t>(index)] = value;
  runtime.turn_state.war_delta_win[static_cast<std::size_t>(index)] = value;
}

void set_random_state(runtime::GalaxyRuntime& runtime, std::uint32_t value) {
  runtime.galaxy.random_state = value;
  runtime.turn_state.random_state = value;
}

} // namespace

srhd::script::BuiltinRegistry make_host_builtins(runtime::GalaxyRuntime& runtime) {
  BuiltinRegistry registry = srhd::script::make_default_builtins();

  registry.add("GetTurn", [&runtime](BuiltinArgumentList& arguments) {
    require_argc(arguments, 0, "GetTurn");
    arguments[0] = Value::from_int(runtime.galaxy.current_turn);
  });

  registry.add("SetTurn", [&runtime](BuiltinArgumentList& arguments) {
    require_argc(arguments, 1, "SetTurn");
    const std::int32_t turn = require_int(arguments, 1, "SetTurn");
    set_turn(runtime, turn);
    arguments[0] = Value::from_int(turn);
  });

  registry.add("GetStarCount", [&runtime](BuiltinArgumentList& arguments) {
    require_argc(arguments, 0, "GetStarCount");
    arguments[0] = Value::from_int(static_cast<int>(runtime.galaxy.star_count));
  });

  registry.add("GetWarDelta", [&runtime](BuiltinArgumentList& arguments) {
    require_argc(arguments, 1, "GetWarDelta");
    const int index = require_war_index(arguments, "GetWarDelta");
    arguments[0] = Value::from_int(
        runtime.galaxy.war_delta_win[static_cast<std::size_t>(index)]);
  });

  registry.add("SetWarDelta", [&runtime](BuiltinArgumentList& arguments) {
    require_argc(arguments, 2, "SetWarDelta");
    const int index = require_war_index(arguments, "SetWarDelta");
    const std::int32_t value = require_int(arguments, 2, "SetWarDelta");
    set_war_delta(runtime, index, value);
    arguments[0] = Value::from_int(value);
  });

  registry.add("GetRandomState", [&runtime](BuiltinArgumentList& arguments) {
    require_argc(arguments, 0, "GetRandomState");
    arguments[0] = Value::from_dword(runtime.galaxy.random_state);
  });

  registry.add("SetRandomState", [&runtime](BuiltinArgumentList& arguments) {
    require_argc(arguments, 1, "SetRandomState");
    const std::uint32_t value =
        require_dword(arguments, 1, "SetRandomState");
    set_random_state(runtime, value);
    arguments[0] = Value::from_dword(value);
  });

  registry.add("GetGenerationSeed", [&runtime](BuiltinArgumentList& arguments) {
    require_argc(arguments, 0, "GetGenerationSeed");
    arguments[0] = Value::from_dword(runtime.galaxy.generation_seed);
  });

  return registry;
}

ScriptHost::ScriptHost(runtime::GalaxyRuntime& runtime)
    : runtime_(runtime), builtins_(make_host_builtins(runtime)) {}

void ScriptHost::run(std::string source) {
  srhd::script::Program program(std::move(source), builtins_);
  program.run();
}

void ScriptHost::run(std::string source,
                     srhd::script::BuiltinRegistry registry_extra) {
  BuiltinRegistry merged = builtins_;
  for (const auto& entry : registry_extra.functions()) {
    merged.add(entry.first, entry.second);
  }
  srhd::script::Program program(std::move(source), std::move(merged));
  program.run();
}

} // namespace srhd::game::script_host
