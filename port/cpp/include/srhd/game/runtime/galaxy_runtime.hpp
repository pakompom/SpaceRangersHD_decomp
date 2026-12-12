#pragma once

#include "srhd/game/galaxy/galaxy_state.hpp"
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
  // D8b: the scripts of the galaxy (TGalaxy.Scripts).  Their turn code runs
  // once per day, the way aGalaxy.pas:2316 does.
  script_engine::ScriptEngine scripts;

  void sync_from_galaxy();
  turn::TurnAdvanceResult run_turn();
  std::vector<std::uint8_t> save() const;
  void load(const std::vector<std::uint8_t>& bytes);
  std::uint64_t state_hash() const;

 private:
  void sync_to_galaxy();
};

} // namespace srhd::game::runtime
