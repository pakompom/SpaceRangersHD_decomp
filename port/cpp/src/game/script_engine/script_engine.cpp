#include "srhd/game/script_engine/script_engine.hpp"

#include "srhd/game/save_load.hpp"
#include "srhd/game/script_fun/script_state_save.hpp"
#include "srhd/script/error.hpp"
#include "srhd/script/program.hpp"
#include "srhd/script/value.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace srhd::game::script_engine {
namespace {

using srhd::game::script::ScriptVariable;
using srhd::game::script::ScriptVariableKind;
using srhd::game::script_fun::ToUtf8;
using srhd::script::Value;

constexpr std::uint32_t kEngineSaveVersion = 2;

void write_string(srhd::resources::ByteBuffer& out, const std::string& text) {
  out.add_u32(static_cast<std::uint32_t>(text.size()));
  if (!text.empty()) {
    out.add_bytes(text.data(), text.size());
  }
}

void write_value(srhd::resources::ByteBuffer& out, const Value& value) {
  out.add_u32(static_cast<std::uint32_t>(value.kind()));
  switch (value.kind()) {
    case srhd::script::ValueKind::Empty:
      break;
    case srhd::script::ValueKind::Int:
      out.add_i32(value.as_int());
      break;
    case srhd::script::ValueKind::Dword:
      out.add_u32(value.as_dword());
      break;
    case srhd::script::ValueKind::Float:
      out.add_f64(value.as_float());
      break;
    case srhd::script::ValueKind::String:
      write_string(out, value.as_string());
      break;
    case srhd::script::ValueKind::Array: {
      const auto array = value.as_array();
      const auto& items = array->items;
      out.add_u32(static_cast<std::uint32_t>(items.size()));
      for (const Value& item : items) {
        write_value(out, item);
      }
      out.add_u32(static_cast<std::uint32_t>(array->named.size()));
      for (const auto& [name, item] : array->named) {
        write_string(out, name);
        write_value(out, item);
      }
      break;
    }
  }
}

Value read_value(srhd::core::ByteReader& reader) {
  const auto kind = static_cast<srhd::script::ValueKind>(reader.read_u32());
  switch (kind) {
    case srhd::script::ValueKind::Empty:
      return Value::empty();
    case srhd::script::ValueKind::Int:
      return Value::from_int(reader.read_i32());
    case srhd::script::ValueKind::Dword:
      return Value::from_dword(reader.read_u32());
    case srhd::script::ValueKind::Float:
      return Value::from_float(reader.read_f64());
    case srhd::script::ValueKind::String: {
      const auto length = reader.read_u32();
      std::string text;
      if (length != 0) {
        text.resize(length);
        reader.read_bytes(text.data(), text.size());
      }
      return Value::from_string(std::move(text));
    }
    case srhd::script::ValueKind::Array: {
      auto array = std::make_shared<srhd::script::ArrayData>();
      const auto item_count = reader.read_u32();
      array->items.reserve(item_count);
      for (std::uint32_t index = 0; index < item_count; ++index) {
        array->items.push_back(read_value(reader));
      }
      const auto named_count = reader.read_u32();
      for (std::uint32_t index = 0; index < named_count; ++index) {
        const auto length = reader.read_u32();
        std::string name;
        if (length != 0) {
          name.resize(length);
          reader.read_bytes(name.data(), name.size());
        }
        array->named[std::move(name)] = read_value(reader);
      }
      return Value::from_array(std::move(array));
    }
  }
  throw srhd::game::SaveFormatError("unknown script value kind");
}

void write_scope(srhd::resources::ByteBuffer& out,
                 const std::map<std::string, Value>& scope) {
  out.add_u32(static_cast<std::uint32_t>(scope.size()));
  for (const auto& [name, value] : scope) {
    write_string(out, name);
    write_value(out, value);
  }
}

std::map<std::string, Value> read_scope(srhd::core::ByteReader& reader) {
  std::map<std::string, Value> scope;
  const auto count = reader.read_u32();
  for (std::uint32_t index = 0; index < count; ++index) {
    const auto length = reader.read_u32();
    std::string name;
    if (length != 0) {
      name.resize(length);
      reader.read_bytes(name.data(), name.size());
    }
    scope[std::move(name)] = read_value(reader);
  }
  return scope;
}

std::string read_string(srhd::core::ByteReader& reader) {
  const auto length = reader.read_u32();
  std::string text;
  if (length != 0) {
    text.resize(length);
    reader.read_bytes(text.data(), text.size());
  }
  return text;
}

// The minimum of a container the engine needs to resume a script when the raw
// bytes are absent (a hand-built definition in a test): the code it runs and
// the objects it creates.  The scopes travel separately.
void write_minimal_definition(srhd::resources::ByteBuffer& out,
                              const srhd::game::script::ScriptDefinition& def) {
  write_string(out, ToUtf8(def.init_code));
  write_string(out, ToUtf8(def.turn_code));
  out.add_u32(static_cast<std::uint32_t>(def.groups.size()));
  for (const auto& group : def.groups) {
    write_string(out, ToUtf8(group.name));
  }
  out.add_u32(static_cast<std::uint32_t>(def.stars.size()));
  for (const auto& star : def.stars) {
    write_string(out, ToUtf8(star.name));
  }
  out.add_u32(static_cast<std::uint32_t>(def.places.size()));
  for (const auto& place : def.places) {
    write_string(out, ToUtf8(place.name));
    out.add_i32(place.radius);
  }
}

srhd::game::script::ScriptDefinition read_minimal_definition(
    srhd::core::ByteReader& reader) {
  srhd::game::script::ScriptDefinition def;
  def.version = 6;
  def.init_code = srhd::game::script_fun::ToUtf16(read_string(reader));
  def.turn_code = srhd::game::script_fun::ToUtf16(read_string(reader));
  const auto group_count = reader.read_u32();
  def.groups.resize(group_count);
  for (auto& group : def.groups) {
    group.name = srhd::game::script_fun::ToUtf16(read_string(reader));
  }
  const auto star_count = reader.read_u32();
  def.stars.resize(star_count);
  for (auto& star : def.stars) {
    star.name = srhd::game::script_fun::ToUtf16(read_string(reader));
  }
  const auto place_count = reader.read_u32();
  def.places.resize(place_count);
  for (auto& place : def.places) {
    place.name = srhd::game::script_fun::ToUtf16(read_string(reader));
    place.radius = reader.read_i32();
  }
  return def;
}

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
  const std::size_t index = install_script(std::move(definition), std::move(file_name));
  ActiveScript& script = scripts_[index];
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
  return index;
}

std::size_t ScriptEngine::install_script(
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

std::vector<std::uint8_t> ScriptEngine::save() const {
  srhd::resources::ByteBuffer out;
  out.add_u32(kEngineSaveVersion);
  out.add_i32(state_.turn);
  // D8d: the script-facing world travels with the scripts.
  const auto state_bytes = save_script_fun_state(state_);
  out.add_u32(static_cast<std::uint32_t>(state_bytes.size()));
  if (!state_bytes.empty()) {
    out.add_bytes(state_bytes.data(), state_bytes.size());
  }
  write_scope(out, state_.shared_variables);
  out.add_u32(static_cast<std::uint32_t>(scripts_.size()));
  for (const ActiveScript& script : scripts_) {
    write_string(out, ToUtf8(script.file_name));
    out.add_u32(static_cast<std::uint32_t>(script.definition.raw_bytes.size()));
    if (!script.definition.raw_bytes.empty()) {
      out.add_bytes(script.definition.raw_bytes.data(),
                    script.definition.raw_bytes.size());
    }
    write_minimal_definition(out, script.definition);
    write_scope(out, script.locals);
    out.add_u32(static_cast<std::uint32_t>(script.ships.size()));
    for (const std::uint32_t ship : script.ships) {
      out.add_u32(ship);
    }
    out.add_u32(static_cast<std::uint32_t>(script.ether_ids.size()));
    for (const std::string& id : script.ether_ids) {
      write_string(out, id);
    }
    out.add_i32(script.template_index);
  }
  return out.bytes();
}

void ScriptEngine::load(const std::vector<std::uint8_t>& bytes) {
  srhd::core::ByteReader reader(bytes.data(), bytes.size());
  const auto version = reader.read_u32();
  if (version != kEngineSaveVersion) {
    throw srhd::game::SaveFormatError("unknown script engine save version");
  }
  ScriptEngine restored;
  restored.state_.turn = reader.read_i32();
  // D8d: the script-facing world rides ahead of the scopes.
  if (version >= 2) {
    const auto state_size = reader.read_u32();
    if (state_size > reader.remaining()) {
      throw srhd::game::SaveFormatError(
          "truncated script state blob in engine save");
    }
    std::vector<std::uint8_t> state_bytes(state_size);
    if (state_size != 0) {
      reader.read_bytes(state_bytes.data(), state_bytes.size());
    }
    load_script_fun_state(restored.state_, state_bytes);
  }
  restored.state_.shared_variables = read_scope(reader);
  const auto script_count = reader.read_u32();
  for (std::uint32_t index = 0; index < script_count; ++index) {
    const auto name_length = reader.read_u32();
    std::string file_name;
    if (name_length != 0) {
      file_name.resize(name_length);
      reader.read_bytes(file_name.data(), file_name.size());
    }
    const auto container_length = reader.read_u32();
    std::vector<std::uint8_t> container;
    if (container_length != 0) {
      container.resize(container_length);
      reader.read_bytes(container.data(), container.size());
    }
    auto minimal = read_minimal_definition(reader);
    auto scope = read_scope(reader);
    std::vector<std::uint32_t> ships;
    const auto ship_count = reader.read_u32();
    ships.reserve(ship_count);
    for (std::uint32_t ship_index = 0; ship_index < ship_count; ++ship_index) {
      ships.push_back(reader.read_u32());
    }
    std::vector<std::string> ether_ids;
    const auto ether_count = reader.read_u32();
    ether_ids.reserve(ether_count);
    for (std::uint32_t ether_index = 0; ether_index < ether_count;
         ++ether_index) {
      const auto length = reader.read_u32();
      std::string id;
      if (length != 0) {
        id.resize(length);
        reader.read_bytes(id.data(), id.size());
      }
      ether_ids.push_back(std::move(id));
    }
    const std::int32_t template_index = reader.read_i32();

    if (container.empty()) {
      // A hand-built definition travels as its minimum only.
      restored.install_script(std::move(minimal),
                              srhd::game::script_fun::ToUtf16(file_name));
    } else {
      // Re-install the script from its container (which recreates its ships and
      // objects deterministically), so the saved handles resolve.
      restored.install_script(
          srhd::game::script::LoadScriptDefinition(std::move(container)),
          srhd::game::script_fun::ToUtf16(file_name));
    }
    ActiveScript& script = restored.scripts_.back();
    script.locals = std::move(scope);
    script.ships = std::move(ships);
    script.ether_ids = std::move(ether_ids);
    script.template_index = template_index;
  }
  *this = std::move(restored);
}

} // namespace srhd::game::script_engine
