#include "srhd/game/script_engine/script_engine.hpp"

#include "srhd/script/error.hpp"
#include "srhd/script/program.hpp"
#include "srhd/script/value.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace srhd::game::script_engine {
namespace {

using srhd::game::script::ScriptVariable;
using srhd::game::script::ScriptVariableKind;
using srhd::game::script_fun::ToUtf8;
using srhd::script::Value;

Value value_of(const ScriptVariable& variable) {
  switch (variable.kind) {
    case ScriptVariableKind::kDword:
      return Value::from_dword(variable.dword_value);
    case ScriptVariableKind::kFloat:
      return Value::from_float(variable.float_value);
    case ScriptVariableKind::kString:
      return Value::from_string(ToUtf8(variable.string_value));
    default:
      return Value::from_int(variable.int_value);
  }
}

// The local scope of a script starts from the variables its container
// declares (source/script/aScript.pas:2825).
void seed_locals(std::map<std::string, Value>& locals,
                 const std::vector<ScriptVariable>& variables) {
  for (const ScriptVariable& variable : variables) {
    locals[ToUtf8(variable.name)] = value_of(variable);
  }
}

} // namespace

ScriptEngine::ScriptEngine() = default;

ScriptEngine::ScriptEngine(ScriptEngine&&) noexcept = default;

ScriptEngine& ScriptEngine::operator=(ScriptEngine&&) noexcept = default;

std::size_t ScriptEngine::start_script(
    srhd::game::script::ScriptDefinition definition, std::u16string file_name) {
  ActiveScript script;
  script.file_name = std::move(file_name);
  script.definition = std::move(definition);
  seed_locals(script.locals, script.definition.local_variables);
  // The shared block of the container goes into the scope every script of the
  // galaxy shares (source/script/aScript.pas:1207).
  for (const ScriptVariable& variable : script.definition.shared_variables) {
    const std::string name = ToUtf8(variable.name);
    if (state_.shared_variables.count(name) == 0) {
      state_.shared_variables[name] = value_of(variable);
    }
  }
  // The groups of the container become the ships the script works with: the
  // first group is the ship of the script (the player of the mission), the
  // others are its partners (TScript.Ships).
  script.ships.clear();
  for (std::size_t index = 0; index < script.definition.groups.size(); ++index) {
    const std::uint32_t ship = state_.AddShip(
        script.definition.groups[index].name, static_cast<std::int32_t>(index));
    // The global player ship is owned by the galaxy.  The script's own current
    // ship is set by run_turn_code() and is what the Player() binding prefers.
    state_.SetGroupShip(static_cast<std::int32_t>(index),
                        static_cast<std::int32_t>(ship));
    script.ships.push_back(ship);
  }
  // The stars and the places of the container join the same handle space, so
  // the script variables that hold them resolve.
  for (const auto& star : script.definition.stars) {
    state_.AddStar(star.name);
  }
  for (const auto& place : script.definition.places) {
    state_.AddPlace(place.name, 0, place.radius);
  }
  // InitCode runs once when the script is started (TScript.RunInitCode); its
  // local scope becomes the initial scope of the running script.
  if (!script.definition.init_code.empty()) {
    const std::uint32_t current_ship =
        script.ships.empty() ? 0 : script.ships.front();
    state_.current_ship = current_ship;
    srhd::script::Program program(
        ToUtf8(script.definition.init_code),
        srhd::game::script_fun::make_script_fun_builtins(state_));
    for (const auto& [name, value] : script.locals) {
      program.variables()[name] = value;
    }
    if (current_ship != 0) {
      program.variables()["CurShip"] = Value::from_dword(current_ship);
    }
    program.set_shared_variables(&state_.shared_variables);
    try {
      program.run();
    } catch (...) {
      state_.current_ship = 0;
      throw;
    }
    for (const auto& [name, value] : program.variables()) {
      script.locals[name] = value;
    }
    state_.current_ship = 0;
  }
  scripts_.push_back(std::move(script));
  return scripts_.size() - 1;
}

bool ScriptEngine::run_turn_code(std::size_t index) {
  if (index >= scripts_.size()) {
    return false;
  }
  ActiveScript& script = scripts_[index];
  if (script.definition.turn_code.empty()) {
    return false;
  }
  // The script works with its own ship (TScript.CurrentShip,
  // source/script/aScript.pas:2134): the binding Player() answers it and the
  // local CurShip carries it into the script.
  const std::uint32_t current_ship =
      script.ships.empty() ? 0 : script.ships.front();
  state_.current_ship = current_ship;
  srhd::script::Program program(
      ToUtf8(script.definition.turn_code),
      srhd::game::script_fun::make_script_fun_builtins(state_));
  // The scope of the script survives the call: its local variables are put
  // back into the program and read out again afterwards.
  for (const auto& [name, value] : script.locals) {
    program.variables()[name] = value;
  }
  if (current_ship != 0) {
    program.variables()["CurShip"] = Value::from_dword(current_ship);
  }
  program.set_shared_variables(&state_.shared_variables);
  try {
    program.run();
  } catch (...) {
    state_.current_ship = 0;
    throw;
  }
  for (const auto& [name, value] : program.variables()) {
    script.locals[name] = value;
  }
  state_.current_ship = 0;
  return true;
}

std::size_t ScriptEngine::run_turn_codes() {
  std::size_t executed = 0;
  for (std::size_t index = 0; index < scripts_.size(); ++index) {
    if (run_turn_code(index)) {
      ++executed;
    }
  }
  remove_finished_scripts();
  return executed;
}

std::size_t ScriptEngine::remove_finished_scripts() {
  const std::size_t before = scripts_.size();
  scripts_.erase(
      std::remove_if(scripts_.begin(), scripts_.end(),
                     [](const ActiveScript& script) {
                       return script.ships.empty();
                     }),
      scripts_.end());
  return before - scripts_.size();
}

std::uint32_t ScriptEngine::find_script(const std::u16string& file_name) const {
  for (std::size_t index = 0; index < scripts_.size(); ++index) {
    if (scripts_[index].file_name == file_name) {
      return static_cast<std::uint32_t>(index + 1);
    }
  }
  return 0;
}

} // namespace srhd::game::script_engine
