#pragma once

#include "srhd/game/runtime/galaxy_runtime.hpp"
#include "srhd/script/builtins.hpp"

#include <string>

namespace srhd::game::script_host {

// Bridges the script engine (D11/D13) to the game runtime (D9).
//
// The host owns its own copy of the default script builtins extended with
// game-facing builtins that read and write a GalaxyRuntime.  All mutations
// made by a script are applied to both the galaxy and turn state so they are
// immediately observable and are preserved by GalaxyRuntime::save()/load().
class ScriptHost {
 public:
  explicit ScriptHost(runtime::GalaxyRuntime& runtime);

  ScriptHost(const ScriptHost&) = delete;
  ScriptHost& operator=(const ScriptHost&) = delete;

  runtime::GalaxyRuntime& runtime() noexcept { return runtime_; }
  const runtime::GalaxyRuntime& runtime() const noexcept { return runtime_; }

  const srhd::script::BuiltinRegistry& builtins() const noexcept { return builtins_; }

  void run(std::string source);
  void run(std::string source, srhd::script::BuiltinRegistry registry_extra);

 private:
  runtime::GalaxyRuntime& runtime_;
  srhd::script::BuiltinRegistry builtins_;
};

// Creates the default script builtins extended with the GalaxyRuntime host
// builtins.  The returned registry captures a reference to `runtime`, so the
// runtime must outlive it.
srhd::script::BuiltinRegistry make_host_builtins(runtime::GalaxyRuntime& runtime);

} // namespace srhd::game::script_host
