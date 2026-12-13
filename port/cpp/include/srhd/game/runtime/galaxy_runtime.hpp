#pragma once

#include "srhd/game/galaxy/galaxy_state.hpp"
#include "srhd/game/save_state/save_state.hpp"
#include "srhd/game/script_engine/script_engine.hpp"
#include "srhd/game/turn/galaxy_turn.hpp"
#include "srhd/game/turn/star_turn.hpp"
#include "srhd/game/turn_extra/turn_extra.hpp"

#include <cstdint>
#include <vector>

namespace srhd::game::runtime {

class GalaxyRuntime {
 public:
  galaxy::GalaxyState galaxy;
  turn::GalaxyTurnState turn_state;
  std::vector<turn::StarTurnState> stars;
  turn_extra::RemainingTurnState remaining;
  // The interface state of the running game.  player_star_day_prepared says
  // whether the day of the player's star is already prepared
  // (Globals.PlayerStarDayPrepared, ThreadCalc.pas:177).
  save_state::UiState ui;
  // D8b: the scripts of the galaxy (TGalaxy.Scripts).  Their turn code runs
  // once per day, the way aGalaxy.pas:2316 does.
  script_engine::ScriptEngine scripts;

  void sync_from_galaxy();
  turn::TurnAdvanceResult run_turn();
  std::vector<std::uint8_t> save() const;
  void load(const std::vector<std::uint8_t>& bytes);
  // The state hash of the runtime as the existing srhd_vita_slice harness pins
  // it: the galaxy, the turn state, the stars and the script scopes.  Its
  // value is part of the accepted slice log, so it keeps exactly that
  // coverage.
  std::uint64_t state_hash() const;
  // The state hash of the whole runtime, including the remaining-turn state and
  // the interface state that travel in the save.  The slice save proves its
  // round trip with this one.
  std::uint64_t full_state_hash() const;
  // Mirrors the canonical counter of the galaxy into the script state and
  // routes the writes of a script back into it.  A host that steps the script
  // world outside run_turn() calls it first, so the clock has one owner.
  void sync_script_clock();

 private:
  void sync_to_galaxy();
};

} // namespace srhd::game::runtime
