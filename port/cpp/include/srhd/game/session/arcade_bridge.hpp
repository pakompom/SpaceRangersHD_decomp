#pragma once

#include "srhd/game/arcade/map.hpp"
#include "srhd/game/arcade/world.hpp"
#include "srhd/game/script_fun/script_fun.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace srhd::game::session {

// Builds the battle of a queued StartAB entry from the ships the scripts
// staged.  The slice keeps the arcade world and the script galaxy apart: the
// bridge only translates the staged handles into arcade ships, and the outcome
// travels back through the reward delivery.
struct ArcadeBridgeResult {
  bool started = false;
  // True when the real .map of the entry could not be read and the
  // deterministic demo arena is used instead; the HUD shows it.
  bool demo_arena = false;
  std::u16string map_name;
  int player_index = -1;
};

// Maps a staged arcade ship onto an arcade ship.  The health and damage
// percentages the script staged scale the demo values.
arcade::Ship build_arcade_ship(const script_fun::StagedArcadeShip& staged,
                               std::uint32_t seed, int index);

// Fills `world` with the ships of `battle`.  `map` is the parsed .map of the
// entry when the caller could read it; without one the demo arena is used and
// `result.demo_arena` says so.
ArcadeBridgeResult build_battle(arcade::World& world,
                                const script_fun::ScriptFunState& state,
                                const script_fun::QueuedArcadeBattle& battle,
                                const arcade::ArcadeMap* map,
                                std::uint32_t seed);

} // namespace srhd::game::session
