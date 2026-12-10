#pragma once

#include "srhd/game/galaxy/generation.hpp"
#include "srhd/game/script_fun/script_fun.hpp"

namespace srhd::game::script_fun {

// Copies a generated galaxy into the script-facing state: stars with their
// position/random state/control faction, planets with star link/owner/race/orbit/
// economy/invention, and the constellation graph with two-way star membership and
// resolved adjacency handles.  The generator stays pure; this bridge is the only
// place the galaxy meets ScriptFunState, matching how the original hands
// GenerateSystemContents' result to TGalaxy.
void apply_generated_galaxy(ScriptFunState& state,
                            const galaxy::GeneratedGalaxy& galaxy);

} // namespace srhd::game::script_fun
