#include "srhd/game/runtime/galaxy_runtime.hpp"

#include "srhd/core/byte_reader.hpp"
#include "srhd/core/crc32.hpp"
#include "srhd/game/galaxy/galaxy_serialization.hpp"
#include "srhd/game/save_load.hpp"
#include "srhd/game/save_state/save_state.hpp"
#include "srhd/game/turn_extra/turn_extra.hpp"
#include "srhd/resources/byte_buffer.hpp"

#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace srhd::game::runtime {
namespace {

constexpr std::int32_t kRuntimeFilmTurn = -1;

void append_scalars(srhd::resources::ByteBuffer& out,
                    const turn::GalaxyTurnState& state) {
  out.add_i32(state.current_turn);
  out.add_u32(state.generation_seed);
  out.add_u32(state.random_state);
  for (const auto delta : state.war_delta_win) {
    out.add_i32(delta);
  }
  out.add_i32(state.pirate_win_type);
  out.add_i32(state.coalition_defeated_turn);
  out.add_i32(state.turns_between_liberation_groups);
  out.add_f32(static_cast<float>(state.difficulty_factor));
  out.add_u32(state.tech_level);
  out.add_u32(state.reserved_message_counter);
  out.add_u32(state.turns_since_last_ship_message);
  out.add_u32(state.stasis ? 1u : 0u);
  out.add_u32(state.godmode ? 1u : 0u);
  out.add_u32(state.special_simulation ? 1u : 0u);
  out.add_u32(state.chaotic ? 1u : 0u);
}

void read_scalars(srhd::core::ByteReader& reader,
                  turn::GalaxyTurnState& state) {
  state.current_turn = reader.read_i32();
  state.generation_seed = reader.read_u32();
  state.random_state = reader.read_u32();
  for (auto& delta : state.war_delta_win) {
    delta = reader.read_i32();
  }
  state.pirate_win_type = reader.read_i32();
  state.coalition_defeated_turn = reader.read_i32();
  state.turns_between_liberation_groups = reader.read_i32();
  state.difficulty_factor = reader.read_f32();
  state.tech_level = static_cast<std::uint8_t>(reader.read_u32());
  state.reserved_message_counter = reader.read_u32();
  state.turns_since_last_ship_message = reader.read_u32();
  state.stasis = reader.read_u32() != 0;
  state.godmode = reader.read_u32() != 0;
  state.special_simulation = reader.read_u32() != 0;
  state.chaotic = reader.read_u32() != 0;
}

void append_star(srhd::resources::ByteBuffer& out,
                 const turn::StarTurnState& star) {
  out.add_i32(star.days_since_player_visit);
  out.add_i32(star.player_presence_level);
  out.add_i32(star.days_since_last_npc_ship_spawn);
  out.add_u32(static_cast<std::uint32_t>(star.planet_count));
  out.add_u32(static_cast<std::uint32_t>(star.asteroid_count));
  out.add_u32(static_cast<std::uint32_t>(star.planets_processed));
  out.add_u32(static_cast<std::uint32_t>(star.asteroids_processed));
  out.add_u32(static_cast<std::uint32_t>(star.ships_processed));
  out.add_u32(static_cast<std::uint32_t>(star.orders_cleared));
  out.add_u32(static_cast<std::uint32_t>(star.ships.size()));
  for (const auto& ship : star.ships) {
    out.add_u32(static_cast<std::uint32_t>(ship.order));
    out.add_u32(ship.land_target_index.has_value() ? 1u : 0u);
    out.add_u32(static_cast<std::uint32_t>(ship.land_target_index.value_or(0)));
    out.add_u32(ship.docked_to_index.has_value() ? 1u : 0u);
    out.add_u32(static_cast<std::uint32_t>(ship.docked_to_index.value_or(0)));
  }
}

void read_star(srhd::core::ByteReader& reader, turn::StarTurnState& star) {
  star.days_since_player_visit = reader.read_i32();
  star.player_presence_level = reader.read_i32();
  star.days_since_last_npc_ship_spawn = reader.read_i32();
  star.planet_count = reader.read_u32();
  star.asteroid_count = reader.read_u32();
  star.planets_processed = reader.read_u32();
  star.asteroids_processed = reader.read_u32();
  star.ships_processed = reader.read_u32();
  star.orders_cleared = reader.read_u32();
  const auto ship_count = reader.read_u32();
  star.ships.clear();
  star.ships.reserve(ship_count);
  for (std::uint32_t index = 0; index < ship_count; ++index) {
    turn::StarShip ship;
    ship.order = static_cast<decltype(ship.order)>(reader.read_u32());
    const bool has_land = reader.read_u32() != 0;
    const auto land = reader.read_u32();
    const bool has_dock = reader.read_u32() != 0;
    const auto dock = reader.read_u32();
    if (has_land) {
      ship.land_target_index = land;
    }
    if (has_dock) {
      ship.docked_to_index = dock;
    }
    star.ships.push_back(ship);
  }
}

std::vector<std::uint8_t> runtime_tail(
    const turn::GalaxyTurnState& state,
    const std::vector<turn::StarTurnState>& stars,
    const std::vector<std::uint8_t>& script_bytes,
    const turn_extra::RemainingTurnState& remaining,
    const save_state::UiState& ui) {
  srhd::resources::ByteBuffer tail;
  append_scalars(tail, state);
  tail.add_u32(static_cast<std::uint32_t>(state.groups.size()));
  for (const auto& group : state.groups) {
    tail.add_i32(group.created_turn);
    tail.add_u32(static_cast<std::uint32_t>(group.ship_count));
  }
  tail.add_u32(static_cast<std::uint32_t>(stars.size()));
  for (const auto& star : stars) {
    append_star(tail, star);
  }
  // D8c: the scripts of the galaxy travel with the runtime tail.
  tail.add_u32(static_cast<std::uint32_t>(script_bytes.size()));
  if (!script_bytes.empty()) {
    tail.add_bytes(script_bytes.data(), script_bytes.size());
  }
  // The remaining-turn state and the interface state of the game travel with
  // the tail too, so a save/load round trip keeps the turn the runtime is on
  // and the flag of the prepared player star.
  srhd::resources::ByteBuffer extra;
  turn_extra::write_remaining_state(remaining, extra);
  save_state::write_ui_state(ui, extra);
  tail.add_u32(static_cast<std::uint32_t>(extra.size()));
  if (!extra.empty()) {
    tail.add_bytes(extra.data(), extra.size());
  }
  return tail.bytes();
}

} // namespace

void GalaxyRuntime::sync_from_galaxy() {
  turn_state.current_turn = galaxy.current_turn;
  turn_state.generation_seed = galaxy.generation_seed;
  turn_state.random_state = galaxy.random_state;
  turn_state.war_delta_win = galaxy.war_delta_win;
  turn_state.pirate_win_type = galaxy.pirate_win_type;
  turn_state.coalition_defeated_turn = galaxy.coalition_defeated_turn;
  turn_state.reserved_message_counter = galaxy.reserved_message_counter;
  turn_state.turns_since_last_ship_message = galaxy.turns_since_last_ship_message;
  turn_state.stasis = galaxy.stasis_mod_enabled != 0;
  turn_state.godmode = galaxy.god_mod_enabled != 0;
  turn_state.chaotic = galaxy.custom_rules.chaotic_random;
  if (stars.empty() && galaxy.star_count != 0) {
    stars.resize(galaxy.star_count);
  }
}

void GalaxyRuntime::sync_to_galaxy() {
  galaxy.current_turn = turn_state.current_turn;
  galaxy.generation_seed = turn_state.generation_seed;
  galaxy.random_state = turn_state.random_state;
  galaxy.war_delta_win = turn_state.war_delta_win;
  galaxy.pirate_win_type = turn_state.pirate_win_type;
  galaxy.coalition_defeated_turn = turn_state.coalition_defeated_turn;
  galaxy.reserved_message_counter = turn_state.reserved_message_counter;
  galaxy.turns_since_last_ship_message = turn_state.turns_since_last_ship_message;
  galaxy.stasis_mod_enabled = static_cast<std::uint8_t>(turn_state.stasis ? 1 : 0);
  galaxy.god_mod_enabled = static_cast<std::uint8_t>(turn_state.godmode ? 1 : 0);
  galaxy.custom_rules.chaotic_random = turn_state.chaotic;
  galaxy.star_count = static_cast<std::uint16_t>(stars.size());
}

turn::TurnAdvanceResult GalaxyRuntime::run_turn() {
  sync_from_galaxy();
  // The order of the original TGalaxy.NextDay (aGalaxy.pas:2316-2400): the
  // preparation phases run first, the scripts of the galaxy see the number of
  // the day they close, and only then does the counter grow.
  auto result = turn::prepare_galaxy_turn(turn_state);

  // D8b: the scripts of the galaxy run their turn code once per day, before
  // the turn counter grows (source/game/aGalaxy.pas:2316).
  sync_script_clock();
  scripts.run_turn_codes();
  // D10b: the custom-rules chaotic flag the seeded script helpers honor
  // (TGalaxy.IsChaoticRandomEnabled, aGalaxy.pas:9829).
  scripts.state().chaotic_random =
      galaxy.custom_rules.enabled && galaxy.custom_rules.chaotic_random;
  // D10b: the daily equipment cache rebuild of the player ship
  // (aGalaxy.pas:2344).  The port keeps no cached equipment table, so the
  // rebuild only applies the unequip pass.
  if (scripts.state().player_ship != 0) {
    if (auto* ship = scripts.state().ShipFor(scripts.state().player_ship)) {
      scripts.state().rebuild_equipment_cache(*ship);
    }
  }
  // A script that wrote the turn moved the canonical counter; the state of
  // the scripts follows it again before the increment.
  sync_script_clock();
  const auto post = turn::advance_galaxy_turn(turn_state);
  turn::merge_turn_results(result, post);
  sync_to_galaxy();
  // The counter grew; the scripts see the new number from now on.
  sync_script_clock();

  for (std::size_t index = 0; index < stars.size(); ++index) {
    const bool is_player_star = index == galaxy.player_star_id;
    turn::prepare_star_next_day(stars[index], is_player_star);
  }

  remaining.current_turn = galaxy.current_turn;
  remaining.generation_seed = galaxy.generation_seed;
  remaining.random_state = galaxy.random_state;
  remaining.tech_level = turn_state.tech_level;
  remaining.coalition_defeated_turn = galaxy.coalition_defeated_turn;
  remaining.special_simulation = turn_state.special_simulation;
  turn_extra::apply_remaining_turn_steps(remaining);

  galaxy.random_state = remaining.random_state;
  turn_state.random_state = galaxy.random_state;
  galaxy.ranger_spawn_quotas = remaining.ranger_quotas;
  galaxy.average_ranger_capital =
      static_cast<std::int32_t>(remaining.wealth_stats.average_capital);
  galaxy.max_ranger_wealth =
      static_cast<std::int32_t>(remaining.wealth_stats.max_wealth);
  galaxy.average_ranger_strength =
      static_cast<float>(remaining.strength_stats.average_strength);
  galaxy.best_ranger_strength =
      static_cast<float>(remaining.strength_stats.best_strength);
  return result;
}

void GalaxyRuntime::sync_script_clock() {
  // One source of truth: the canonical counter of the galaxy is mirrored into
  // the script state, and a script that writes the turn writes it back there.
  scripts.state().turn = galaxy.current_turn;
  scripts.state().current_turn = galaxy.current_turn;
  scripts.state().economy.current_turn = galaxy.current_turn;
  scripts.state().turn_writer = [this](std::int32_t turn) {
    galaxy.current_turn = turn;
    turn_state.current_turn = turn;
    // The mirror follows the owner right away, so a script that reads the
    // turn after writing it sees what it wrote.
    scripts.state().turn = turn;
    scripts.state().current_turn = turn;
    scripts.state().economy.current_turn = turn;
  };
}

std::vector<std::uint8_t> GalaxyRuntime::save() const {
  const auto galaxy_bytes = galaxy::write_galaxy(galaxy);
  save_state::GameStateBlock block;
  block.version = kCurrentSaveVersion;
  block.galaxy_bytes = galaxy_bytes.bytes();
  srhd::resources::ByteBuffer state_out;
  save_state::write_game_state(block, state_out);

  SaveDocument document;
  document.header.fields = {u"RSG", u"v167", u"runtime", u"0", u"0",
                            u"Pilot", u"Race", u"EZ"};
  document.compressed_game_state = compress_save_payload(state_out.bytes());
  document.envelope.xor_seed = 12345;
  document.film_block =
      encode_film_block({FilmEntry{kRuntimeFilmTurn,
                                   runtime_tail(turn_state, stars, scripts.save(),
                                                remaining, ui)}});
  return serialize_save(document);
}

void GalaxyRuntime::load(const std::vector<std::uint8_t>& bytes) {
  const auto document = parse_save(bytes);
  const auto raw_state = decode_save_payload(document);
  srhd::resources::ByteBuffer reader(raw_state.data(), raw_state.size());
  const auto block =
      save_state::read_game_state(reader, kCurrentSaveVersion);
  GalaxyRuntime pending;
  pending.galaxy = galaxy::read_galaxy(
      block.galaxy_bytes.data(), block.galaxy_bytes.size(), kCurrentSaveVersion);

  const auto films = decode_film_block(document.film_block.data(),
                                       document.film_block.size());
  if (films.empty()) {
    throw SaveFormatError("runtime save has no film metadata entry");
  }
  srhd::core::ByteReader tail(films.front().payload.data(),
                              films.front().payload.size());
  pending.turn_state = turn_state;
  read_scalars(tail, pending.turn_state);
  pending.turn_state.groups.clear();
  const auto group_count = tail.read_u32();
  for (std::uint32_t index = 0; index < group_count; ++index) {
    turn::TurnGroup group;
    group.created_turn = tail.read_i32();
    group.ship_count = tail.read_u32();
    pending.turn_state.groups.push_back(group);
  }
  const auto star_count = tail.read_u32();
  pending.stars.reserve(star_count);
  for (std::uint32_t index = 0; index < star_count; ++index) {
    turn::StarTurnState star;
    read_star(tail, star);
    pending.stars.push_back(std::move(star));
  }
  // D8c: the scripts of the galaxy ride in the tail; a save without the block
  // is a runtime save from before the script engine, so it loads as empty.
  if (tail.remaining() >= 4) {
    const auto script_bytes_size = tail.read_u32();
    if (script_bytes_size > tail.remaining()) {
      throw SaveFormatError("truncated script state in runtime save");
    }
    std::vector<std::uint8_t> script_bytes(script_bytes_size);
    if (script_bytes_size != 0) {
      tail.read_bytes(script_bytes.data(), script_bytes.size());
    }
    pending.scripts.load(script_bytes);
  }
  // The remaining-turn state and the interface state ride in the same tail;
  // a save from before the block loads with the defaults of a fresh state.
  if (tail.remaining() >= 4) {
    const auto extra_size = tail.read_u32();
    if (extra_size > tail.remaining()) {
      throw SaveFormatError("truncated remaining turn state in runtime save");
    }
    std::vector<std::uint8_t> extra_bytes(extra_size);
    if (extra_size != 0) {
      tail.read_bytes(extra_bytes.data(), extra_bytes.size());
    }
    srhd::resources::ByteBuffer extra(extra_bytes.data(), extra_bytes.size());
    pending.remaining = turn_extra::read_remaining_state(extra);
    pending.ui = save_state::read_ui_state(extra);
  }
  pending.sync_from_galaxy();
  // Commit only after every parser and allocation has succeeded.
  static_assert(std::is_nothrow_move_assignable_v<decltype(galaxy)>);
  static_assert(std::is_nothrow_move_assignable_v<decltype(turn_state)>);
  static_assert(std::is_nothrow_move_assignable_v<decltype(stars)>);
  static_assert(std::is_nothrow_move_assignable_v<decltype(scripts)>);
  static_assert(std::is_nothrow_move_assignable_v<decltype(remaining)>);
  static_assert(std::is_nothrow_move_assignable_v<decltype(ui)>);
  galaxy = std::move(pending.galaxy);
  turn_state = std::move(pending.turn_state);
  stars = std::move(pending.stars);
  scripts = std::move(pending.scripts);
  remaining = std::move(pending.remaining);
  ui = std::move(pending.ui);
}

std::uint64_t GalaxyRuntime::state_hash() const {
  srhd::resources::ByteBuffer buffer;
  const auto galaxy_bytes = galaxy::write_galaxy(galaxy);
  buffer.add_buffer(galaxy_bytes);
  append_scalars(buffer, turn_state);
  buffer.add_u32(static_cast<std::uint32_t>(stars.size()));
  for (const auto& star : stars) {
    append_star(buffer, star);
  }
  // D8c: the script scopes are part of the state.
  const auto script_bytes = scripts.save();
  buffer.add_u32(static_cast<std::uint32_t>(script_bytes.size()));
  if (!script_bytes.empty()) {
    buffer.add_bytes(script_bytes.data(), script_bytes.size());
  }
  return srhd::core::crc32_compute(buffer.data(), buffer.size());
}

std::uint64_t GalaxyRuntime::full_state_hash() const {
  srhd::resources::ByteBuffer buffer;
  const auto galaxy_bytes = galaxy::write_galaxy(galaxy);
  buffer.add_buffer(galaxy_bytes);
  append_scalars(buffer, turn_state);
  buffer.add_u32(static_cast<std::uint32_t>(stars.size()));
  for (const auto& star : stars) {
    append_star(buffer, star);
  }
  const auto script_bytes = scripts.save();
  buffer.add_u32(static_cast<std::uint32_t>(script_bytes.size()));
  if (!script_bytes.empty()) {
    buffer.add_bytes(script_bytes.data(), script_bytes.size());
  }
  // The remaining-turn state and the interface state belong to the hash too, so
  // a save/load round trip of the slice can be proven.
  turn_extra::write_remaining_state(remaining, buffer);
  save_state::write_ui_state(ui, buffer);
  return srhd::core::crc32_compute(buffer.data(), buffer.size());
}

} // namespace srhd::game::runtime
