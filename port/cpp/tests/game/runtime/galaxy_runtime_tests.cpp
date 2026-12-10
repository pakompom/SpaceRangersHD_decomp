#include "srhd/game/runtime/galaxy_runtime.hpp"

#include "srhd/game/save_load.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void check(bool condition, const std::string& message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

srhd::game::runtime::GalaxyRuntime make_runtime() {
  srhd::game::runtime::GalaxyRuntime runtime;
  runtime.galaxy.selected_mods = u"AB";
  runtime.galaxy.generation_seed = 12345;
  runtime.galaxy.random_state = 6789;
  runtime.galaxy.current_turn = 0;
  runtime.galaxy.star_count = 2;
  runtime.galaxy.player_star_id = 1;
  runtime.galaxy.war_delta_win = {0, 0, -1};
  runtime.galaxy.pirate_win_type = 5;
  runtime.galaxy.custom_rules.chaotic_random = false;

  runtime.stars.resize(2);
  runtime.stars[0].days_since_last_npc_ship_spawn = 3;
  runtime.stars[0].planet_count = 2;
  runtime.stars[0].asteroid_count = 1;
  runtime.stars[0].ships.resize(2);
  runtime.stars[0].ships[0].order =
      srhd::game::simulation::ShipOrder::kMove;
  runtime.stars[1].days_since_player_visit = 7;
  runtime.stars[1].player_presence_level = 2;
  runtime.stars[1].ships.resize(1);

  runtime.turn_state.groups.push_back({0, 3});
  runtime.turn_state.turns_between_liberation_groups = 30;
  runtime.turn_state.difficulty_factor = 1.0;
  return runtime;
}

} // namespace

int main() {
  try {
    auto uninterrupted = make_runtime();
    for (int turn = 0; turn < 6; ++turn) {
      uninterrupted.run_turn();
    }
    const auto expected_hash = uninterrupted.state_hash();

    auto saved_runtime = make_runtime();
    for (int turn = 0; turn < 3; ++turn) {
      saved_runtime.run_turn();
    }
    const auto bytes = saved_runtime.save();
    check(bytes.size() > 64, "save is too small");

    srhd::game::runtime::GalaxyRuntime restored;
    restored.load(bytes);
    check(restored.state_hash() == saved_runtime.state_hash(),
          "save/restore changed state");

    for (int turn = 0; turn < 3; ++turn) {
      restored.run_turn();
    }
    check(restored.state_hash() == expected_hash,
          "continue-after-restore diverged from uninterrupted run");
    check(restored.galaxy.current_turn == 6, "turn counter is wrong");
    check(restored.stars.size() == 2, "star count is wrong");

    auto corrupted = bytes;
    corrupted[corrupted.size() / 2] ^= 0x01;
    bool threw = false;
    try {
      srhd::game::runtime::GalaxyRuntime bad;
      bad.load(corrupted);
    } catch (const srhd::game::SaveFormatError&) {
      threw = true;
    }
    check(threw, "corrupted save was accepted");

    // Fail both before and after the runtime tail has started overwriting fields.
    for (const bool missing_metadata : {true, false}) {
      auto document = srhd::game::parse_save(bytes);
      auto films = srhd::game::decode_film_block(
          document.film_block.data(), document.film_block.size());
      if (missing_metadata) {
        films.clear();
      } else {
        films.front().payload.pop_back();
      }
      document.film_block = srhd::game::encode_film_block(films);
      const auto malformed = srhd::game::serialize_save(document);
      const auto before = restored.save();
      bool rejected = false;
      try {
        restored.load(malformed);
      } catch (const std::exception&) {
        rejected = true;
      }
      check(rejected, "incomplete runtime metadata was accepted");
      check(restored.save() == before, "failed load changed the active runtime");
    }

    std::cout << "galaxy_runtime_tests: OK hash=" << expected_hash << "\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "galaxy_runtime_tests: " << error.what() << "\n";
    return 1;
  }
}
