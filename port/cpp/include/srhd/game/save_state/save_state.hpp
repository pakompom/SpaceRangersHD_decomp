#pragma once

#include "srhd/game/save_load.hpp"
#include "srhd/resources/byte_buffer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace srhd::game::save_state {

inline constexpr std::uint32_t kMessageImageOverrideVersion = 109;

struct UiState {
  static constexpr std::size_t kSerializedSize = 28;

  std::int32_t save_manager_return_screen_id = 0;
  std::int32_t map_center_x = 0;
  std::int32_t map_center_y = 0;
  bool star_map_weapon_panel_open = false;
  bool film_camera_follow = false;
  bool player_star_day_prepared = false;
  std::uint32_t shown_player_tips = 0;
};

void write_ui_state(const UiState& state, srhd::resources::ByteBuffer& out);
UiState read_ui_state(srhd::resources::ByteBuffer& reader);

struct PersistentPlayerMessage {
  std::u16string key;
  std::uint8_t kind = 0;
  std::int32_t notification_sound_kind = 0;
  std::int32_t turn = 0;
  std::u16string text;
  std::array<std::uint32_t, 3> ship_ids{};
  std::array<std::uint32_t, 3> planet_ids{};
  bool was_read = false;
  bool notification_sound_played = false;
  std::u16string image_name_override;
};

void write_message(const PersistentPlayerMessage& message,
                   srhd::resources::ByteBuffer& out,
                   std::uint32_t version = kCurrentSaveVersion);
PersistentPlayerMessage read_message(
    srhd::resources::ByteBuffer& reader,
    std::uint32_t version = kCurrentSaveVersion);

struct HoldEntry {
  static constexpr std::size_t kSerializedSize = 6;

  std::uint8_t kind = 0;
  std::uint8_t goods_index = 0;
  std::uint32_t item_id = 0;
};

void write_hold(const std::vector<HoldEntry>& entries,
                srhd::resources::ByteBuffer& out);
std::vector<HoldEntry> read_hold(srhd::resources::ByteBuffer& reader);

struct GameStateBlock {
  std::uint32_t version = kCurrentSaveVersion;
  UiState ui;
  std::vector<PersistentPlayerMessage> messages;
  std::vector<HoldEntry> hold;
  std::vector<std::uint8_t> galaxy_bytes;
};

void write_game_state(const GameStateBlock& block,
                      srhd::resources::ByteBuffer& out);
GameStateBlock read_game_state(srhd::resources::ByteBuffer& reader,
                               std::uint32_t version = kCurrentSaveVersion);

struct MemorySnapshot {
  std::uint32_t version = kCurrentSaveVersion;
  std::vector<PersistentPlayerMessage> messages;
  std::uint32_t shown_player_tips = 0;
  std::vector<HoldEntry> hold;
  std::vector<std::uint8_t> galaxy_bytes;
  std::uint32_t talk_ship_id = 0;
  std::uint32_t talk_planet_id = 0;
  std::uint32_t inspected_ship_id = 0;
};

std::vector<std::uint8_t> apply_snapshot_xor(
    const std::vector<std::uint8_t>& data, std::int32_t seed);

void write_snapshot(const MemorySnapshot& snapshot,
                    srhd::resources::ByteBuffer& out, std::int32_t xor_seed);
MemorySnapshot read_snapshot(const std::uint8_t* data, std::size_t size,
                             std::int32_t xor_seed,
                             std::uint32_t version = kCurrentSaveVersion);

} // namespace srhd::game::save_state
