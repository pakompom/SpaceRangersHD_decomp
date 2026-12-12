#pragma once

#include "srhd/game/script_fun/script_fun.hpp"

#include <cstdint>
#include <vector>

namespace srhd::game::script_fun {

// D8d: serializes the script-facing state - ships, planets, stars, holes,
// constellations, places, item objects, script items, the queues, the scalar
// fields and the object handle table - so a save carries the world the
// scripts mutated, not only their scopes.
//
// The blob is self-contained; the version is private to this module.
std::vector<std::uint8_t> save_script_fun_state(const ScriptFunState& state);

// Restores the state in place.  A wrong version or truncated data throws
// SaveFormatError.
void load_script_fun_state(ScriptFunState& state,
                           const std::vector<std::uint8_t>& bytes);

} // namespace srhd::game::script_fun
