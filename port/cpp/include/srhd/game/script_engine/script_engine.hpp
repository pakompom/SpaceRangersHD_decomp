#pragma once

#include "srhd/game/script/scr.hpp"
#include "srhd/game/script_fun/script_fun.hpp"
#include "srhd/core/byte_reader.hpp"
#include "srhd/resources/byte_buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace srhd::game::script_engine {

// The scripts the galaxy carries (TGalaxy.Scripts).
//
// The original keeps one TScript per running mission: its init code, its turn
// code and its own scope of local variables, while the shared variables
// (GlobalScriptVariables, aScript.pas:1207) are common to all of them.  A
// script whose ships are all gone is dropped from the list at the end of the
// turn (source/game/aGalaxy.pas:2319).
struct ActiveScript {
  // The script file name, the key of SF_ScriptRun and the label of the errors.
  std::u16string file_name;
  // The decoded container: init code, turn code, states and variables.
  srhd::game::script::ScriptDefinition definition;
  // The scope of the script: its local variables plus the shared ones.  The
  // local part survives between the turns, the shared part is owned by the
  // engine and shared by every script.
  std::map<std::string, srhd::script::Value> locals;
  // The ships the script is bound to (TScript.Ships).  A script without ships
  // is removed at the end of the turn.
  std::vector<std::uint32_t> ships;
  // The bubbles the script owns (TScript.EtherIds).
  std::vector<std::string> ether_ids;
  // The index of the script template that started it, -1 = none.
  std::int32_t template_index = -1;
};

// Runs the scripts of the galaxy.
//
// The engine owns the script-facing state (ScriptFunState) the host builtins
// work on and the list of running scripts.  The turn cycle of the runtime calls
// run_turn_codes() once per day, the way aGalaxy.pas:2316 does.
class ScriptEngine {
 public:
  ScriptEngine();

  ScriptEngine(const ScriptEngine&) = delete;
  ScriptEngine& operator=(const ScriptEngine&) = delete;
  ScriptEngine(ScriptEngine&&) noexcept;
  ScriptEngine& operator=(ScriptEngine&&) noexcept;

  srhd::game::script_fun::ScriptFunState& state() noexcept { return state_; }
  const srhd::game::script_fun::ScriptFunState& state() const noexcept {
    return state_;
  }

  const std::vector<ActiveScript>& scripts() const noexcept { return scripts_; }
  std::vector<ActiveScript>& scripts() noexcept { return scripts_; }

  // Starts a script: the init code runs once, its scope is filled from the
  // container and the script joins the list the turn cycle walks.
  // Returns the index of the new script.
  std::size_t start_script(srhd::game::script::ScriptDefinition definition,
                           std::u16string file_name);

  // Runs the turn code of one script.  The scope of the script survives the
  // call, so the variables the init code set are visible.
  bool run_turn_code(std::size_t index);

  // Runs the turn code of every script, in order, and drops the scripts whose
  // ships are gone (aGalaxy.pas:2319).
  std::size_t run_turn_codes();

  // Drops the scripts without ships.
  std::size_t remove_finished_scripts();

  // The handle of the script whose file name matches, 0 = none.
  std::uint32_t find_script(const std::u16string& file_name) const;

  // D8c: serializes the active scripts, their scopes and the shared scope into
  // a self-contained blob (the containers travel with it), and restores the
  // engine from such a blob.  The blob layout is private to the engine.
  std::vector<std::uint8_t> save() const;
  void load(const std::vector<std::uint8_t>& bytes);

 private:
  // Creates the objects of a container, binds its groups and appends the
  // script without running any code.  start_script() runs init_code on top.
  std::size_t install_script(srhd::game::script::ScriptDefinition definition,
                             std::u16string file_name);

  srhd::game::script_fun::ScriptFunState state_;
  std::vector<ActiveScript> scripts_;
};

} // namespace srhd::game::script_engine
