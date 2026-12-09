#include "srhd/game/save_state/save_state.hpp"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace srhd::game::save_state {
namespace {

constexpr std::uint8_t kZeroByte = 0;
constexpr std::size_t kTargetCount = 3;
constexpr std::size_t kSnapshotTailSize = 12;

void require_room(const srhd::resources::ByteBuffer& buffer,
                  std::size_t count, const char* field) {
  if (count > buffer.size() - buffer.position()) {
    throw SaveFormatError(std::string("truncated save state at ") + field);
  }
}

template <typename Operation>
decltype(auto) as_save_format_error(Operation&& operation) {
  try {
    return operation();
  } catch (const SaveFormatError&) {
    throw;
  } catch (const std::exception& error) {
    throw SaveFormatError(error.what());
  }
}

std::vector<std::uint8_t> read_bytes(srhd::resources::ByteBuffer& buffer,
                                     std::size_t count, const char* field) {
  require_room(buffer, count, field);
  if (count == 0) {
    return {};
  }
  const std::size_t begin = buffer.position();
  std::vector<std::uint8_t> result(buffer.data() + begin,
                                   buffer.data() + begin + count);
  buffer.set_position(begin + count);
  return result;
}

std::vector<std::uint8_t> read_remaining(srhd::resources::ByteBuffer& buffer,
                                         const char* field) {
  return read_bytes(buffer, buffer.size() - buffer.position(), field);
}

std::vector<std::uint32_t> read_targets(srhd::resources::ByteBuffer& reader,
                                        const char* field) {
  require_room(reader, kTargetCount * 4, field);
  std::vector<std::uint32_t> values;
  values.reserve(kTargetCount);
  for (std::size_t index = 0; index < kTargetCount; ++index) {
    values.push_back(reader.get_u32());
  }
  return values;
}

} // namespace

void write_ui_state(const UiState& state, srhd::resources::ByteBuffer& out) {
  out.add_i32(state.save_manager_return_screen_id);
  out.add_i32(state.map_center_x);
  out.add_i32(state.map_center_y);
  out.add_bool(state.star_map_weapon_panel_open);
  out.add_byte(kZeroByte);
  out.add_bool(state.film_camera_follow);
  out.add_byte(kZeroByte);
  out.add_byte(kZeroByte);
  out.add_byte(kZeroByte);
  out.add_byte(kZeroByte);
  out.add_bool(state.player_star_day_prepared);
  out.add_u32(state.shown_player_tips);
  out.add_i32(0);
}

UiState read_ui_state(srhd::resources::ByteBuffer& reader) {
  return as_save_format_error([&] {
    require_room(reader, UiState::kSerializedSize, "ui state");
    UiState state;
    state.save_manager_return_screen_id = reader.get_i32();
    state.map_center_x = reader.get_i32();
    state.map_center_y = reader.get_i32();
    state.star_map_weapon_panel_open = reader.get_bool();
    reader.get_byte();
    state.film_camera_follow = reader.get_bool();
    reader.get_byte();
    reader.get_byte();
    reader.get_byte();
    reader.get_byte();
    state.player_star_day_prepared = reader.get_bool();
    state.shown_player_tips = reader.get_u32();
    reader.get_i32();
    return state;
  });
}

void write_message(const PersistentPlayerMessage& message,
                   srhd::resources::ByteBuffer& out, std::uint32_t version) {
  out.add_wide_string_z(message.key);
  out.add_byte(message.kind);
  out.add_i32(message.notification_sound_kind);
  out.add_i32(message.turn);
  out.add_wide_string_z(message.text);
  out.add_byte(kZeroByte);
  for (const std::uint32_t ship_id : message.ship_ids) {
    out.add_u32(ship_id);
  }
  for (const std::uint32_t planet_id : message.planet_ids) {
    out.add_u32(planet_id);
  }
  out.add_bool(message.was_read);
  out.add_bool(message.notification_sound_played);
  if (version >= kMessageImageOverrideVersion) {
    out.add_wide_string_z(message.image_name_override);
  }
}

PersistentPlayerMessage read_message(srhd::resources::ByteBuffer& reader,
                                      std::uint32_t version) {
  return as_save_format_error([&] {
    PersistentPlayerMessage message;
    message.key = reader.read_wide_string();
    message.kind = reader.get_byte();
    message.notification_sound_kind = reader.get_i32();
    message.turn = reader.get_i32();
    message.text = reader.read_wide_string();
    reader.get_byte();
    const std::vector<std::uint32_t> ship_ids =
        read_targets(reader, "ship ids");
    const std::vector<std::uint32_t> planet_ids =
        read_targets(reader, "planet ids");
    for (std::size_t index = 0; index < kTargetCount; ++index) {
      message.ship_ids[index] = ship_ids[index];
      message.planet_ids[index] = planet_ids[index];
    }
    message.was_read = reader.get_bool();
    message.notification_sound_played = reader.get_bool();
    if (version >= kMessageImageOverrideVersion) {
      message.image_name_override = reader.read_wide_string();
    }
    return message;
  });
}

void write_hold(const std::vector<HoldEntry>& entries,
                srhd::resources::ByteBuffer& out) {
  if (entries.size() > 0xFFFFu) {
    throw SaveFormatError("hold entry count exceeds 65535");
  }
  out.add_u16(static_cast<std::uint16_t>(entries.size()));
  for (const HoldEntry& entry : entries) {
    out.add_byte(entry.kind);
    out.add_byte(entry.goods_index);
    out.add_u32(entry.item_id);
  }
}

std::vector<HoldEntry> read_hold(srhd::resources::ByteBuffer& reader) {
  return as_save_format_error([&] {
    const std::uint16_t count = reader.get_u16();
    require_room(reader, static_cast<std::size_t>(count) *
                             HoldEntry::kSerializedSize,
                 "hold entries");
    std::vector<HoldEntry> entries;
    entries.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
      HoldEntry entry;
      entry.kind = reader.get_byte();
      entry.goods_index = reader.get_byte();
      entry.item_id = reader.get_u32();
      entries.push_back(entry);
    }
    return entries;
  });
}

void write_game_state(const GameStateBlock& block,
                      srhd::resources::ByteBuffer& out) {
  write_ui_state(block.ui, out);
  out.add_i32(static_cast<std::int32_t>(block.messages.size()));
  for (const PersistentPlayerMessage& message : block.messages) {
    write_message(message, out, block.version);
  }
  write_hold(block.hold, out);
  if (!block.galaxy_bytes.empty()) {
    out.add_bytes(block.galaxy_bytes.data(), block.galaxy_bytes.size());
  }
}

GameStateBlock read_game_state(srhd::resources::ByteBuffer& reader,
                                std::uint32_t version) {
  return as_save_format_error([&] {
    GameStateBlock block;
    block.version = version;
    block.ui = read_ui_state(reader);
    const std::int32_t count = reader.get_i32();
    if (count < 0) {
      throw SaveFormatError("negative persistent message count");
    }
    const auto message_count = static_cast<std::size_t>(count);
    require_room(reader, message_count * 2u, "persistent messages");
    block.messages.reserve(message_count);
    for (std::size_t index = 0; index < message_count; ++index) {
      block.messages.push_back(read_message(reader, version));
    }
    block.hold = read_hold(reader);
    block.galaxy_bytes = read_remaining(reader, "galaxy state");
    return block;
  });
}

std::vector<std::uint8_t> apply_snapshot_xor(
    const std::vector<std::uint8_t>& data, std::int32_t seed) {
  std::uint32_t state = static_cast<std::uint32_t>(seed);
  std::vector<std::uint8_t> result = data;
  for (std::uint8_t& byte : result) {
    const std::uint32_t high = state / 127773u;
    const std::uint32_t low = state % 127773u;
    std::int64_t next = 16807ll * low - 2836ll * high;
    if (next <= 0) {
      next += 2147483647ll;
    }
    state = static_cast<std::uint32_t>(next);
    byte ^= static_cast<std::uint8_t>(state - 1u);
  }
  return result;
}

void write_snapshot(const MemorySnapshot& snapshot,
                    srhd::resources::ByteBuffer& out, std::int32_t xor_seed) {
  srhd::resources::ByteBuffer plain;
  plain.add_i32(static_cast<std::int32_t>(snapshot.messages.size()));
  for (const PersistentPlayerMessage& message : snapshot.messages) {
    write_message(message, plain, snapshot.version);
  }
  plain.add_u32(snapshot.shown_player_tips);
  write_hold(snapshot.hold, plain);
  if (!snapshot.galaxy_bytes.empty()) {
    plain.add_bytes(snapshot.galaxy_bytes.data(), snapshot.galaxy_bytes.size());
  }
  plain.add_u32(snapshot.talk_ship_id);
  plain.add_u32(snapshot.talk_planet_id);
  plain.add_u32(snapshot.inspected_ship_id);
  const std::vector<std::uint8_t> encrypted =
      apply_snapshot_xor(plain.bytes(), xor_seed);
  out.add_bytes(encrypted.data(), encrypted.size());
}

MemorySnapshot read_snapshot(const std::uint8_t* data, std::size_t size,
                             std::int32_t xor_seed, std::uint32_t version) {
  return as_save_format_error([&] {
    if (size != 0 && data == nullptr) {
      throw SaveFormatError("null memory snapshot payload");
    }
    std::vector<std::uint8_t> encrypted;
    if (size != 0) {
      encrypted.assign(data, data + size);
    }
    const std::vector<std::uint8_t> plain =
        apply_snapshot_xor(encrypted, xor_seed);
    srhd::resources::ByteBuffer reader(plain.data(), plain.size());

    MemorySnapshot snapshot;
    snapshot.version = version;
    const std::int32_t count = reader.get_i32();
    if (count < 0) {
      throw SaveFormatError("negative snapshot message count");
    }
    const auto message_count = static_cast<std::size_t>(count);
    require_room(reader, message_count * 2u, "snapshot messages");
    snapshot.messages.reserve(message_count);
    for (std::size_t index = 0; index < message_count; ++index) {
      snapshot.messages.push_back(read_message(reader, version));
    }
    snapshot.shown_player_tips = reader.get_u32();
    snapshot.hold = read_hold(reader);
    const std::size_t left = reader.size() - reader.position();
    if (left < kSnapshotTailSize) {
      throw SaveFormatError("truncated memory snapshot tail");
    }
    snapshot.galaxy_bytes =
        read_bytes(reader, left - kSnapshotTailSize, "snapshot galaxy state");
    snapshot.talk_ship_id = reader.get_u32();
    snapshot.talk_planet_id = reader.get_u32();
    snapshot.inspected_ship_id = reader.get_u32();
    return snapshot;
  });
}

} // namespace srhd::game::save_state
