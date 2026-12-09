#include "srhd/game/save_state/save_state.hpp"

#include "srhd/core/byte_reader.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace srhd::game;
using namespace srhd::game::save_state;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void expect_throw(const std::function<void()>& action,
                  const std::string& description) {
  try {
    action();
  } catch (const SaveFormatError&) {
    return;
  } catch (const std::exception& error) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (unexpected %s)\n", description.c_str(),
                 error.what());
    return;
  }
  ++failures;
  std::fprintf(stderr, "FAIL: %s (no exception)\n", description.c_str());
}

void put_u32(std::vector<std::uint8_t>& bytes, std::size_t offset,
             std::uint32_t value) {
  for (std::size_t index = 0; index < 4; ++index) {
    bytes[offset + index] = static_cast<std::uint8_t>(value >> (8 * index));
  }
}

void put_i32(std::vector<std::uint8_t>& bytes, std::size_t offset,
             std::int32_t value) {
  put_u32(bytes, offset, static_cast<std::uint32_t>(value));
}

bool same_ui(const UiState& left, const UiState& right) {
  return left.save_manager_return_screen_id ==
             right.save_manager_return_screen_id &&
         left.map_center_x == right.map_center_x &&
         left.map_center_y == right.map_center_y &&
         left.star_map_weapon_panel_open == right.star_map_weapon_panel_open &&
         left.film_camera_follow == right.film_camera_follow &&
         left.player_star_day_prepared == right.player_star_day_prepared &&
         left.shown_player_tips == right.shown_player_tips;
}

bool same_message(const PersistentPlayerMessage& left,
                  const PersistentPlayerMessage& right) {
  return left.key == right.key && left.kind == right.kind &&
         left.notification_sound_kind == right.notification_sound_kind &&
         left.turn == right.turn && left.text == right.text &&
         left.ship_ids == right.ship_ids &&
         left.planet_ids == right.planet_ids &&
         left.was_read == right.was_read &&
         left.notification_sound_played == right.notification_sound_played &&
         left.image_name_override == right.image_name_override;
}

bool same_hold(const std::vector<HoldEntry>& left,
               const std::vector<HoldEntry>& right) {
  if (left.size() != right.size()) {
    return false;
  }
  for (std::size_t index = 0; index < left.size(); ++index) {
    if (left[index].kind != right[index].kind ||
        left[index].goods_index != right[index].goods_index ||
        left[index].item_id != right[index].item_id) {
      return false;
    }
  }
  return true;
}

PersistentPlayerMessage sample_message() {
  PersistentPlayerMessage message;
  message.key = u"event:test";
  message.kind = 7;
  message.notification_sound_kind = -3;
  message.turn = 12345;
  message.text = u"Привет";
  message.ship_ids = {11u, 22u, 33u};
  message.planet_ids = {111u, 222u, 333u};
  message.was_read = true;
  message.notification_sound_played = false;
  message.image_name_override = u"image_override";
  return message;
}

std::vector<HoldEntry> sample_hold() {
  std::vector<HoldEntry> entries(2);
  entries[0] = {1, 9, 0x11223344u};
  entries[1] = {3, 4, 0xAABBCCDDu};
  return entries;
}

void test_ui_state_prefix() {
  std::vector<std::uint8_t> prefix(32, 0xA5);
  put_i32(prefix, 0, -7);
  put_i32(prefix, 4, 1234);
  put_i32(prefix, 8, -1234);
  prefix[12] = 1;
  prefix[13] = 0;
  prefix[14] = 1;
  prefix[15] = 0;
  prefix[16] = 0;
  prefix[17] = 0;
  prefix[18] = 0;
  prefix[19] = 1;
  put_u32(prefix, 20, 0xDEADBEEFu);
  put_i32(prefix, 24, 0);

  srhd::resources::ByteBuffer reader(prefix.data(), prefix.size());
  const UiState state = read_ui_state(reader);
  check(reader.position() == 28, "UI prefix consumes exactly 28 bytes");
  check(state.save_manager_return_screen_id == -7, "UI offset 0");
  check(state.map_center_x == 1234, "UI offset 4");
  check(state.map_center_y == -1234, "UI offset 8");
  check(state.star_map_weapon_panel_open, "UI offset 12");
  check(state.film_camera_follow, "UI offset 14");
  check(state.player_star_day_prepared, "UI offset 19");
  check(state.shown_player_tips == 0xDEADBEEFu, "UI offset 20");

  srhd::resources::ByteBuffer out;
  write_ui_state(state, out);
  check(out.size() == UiState::kSerializedSize, "UI serialized size is 28");
  check(std::equal(out.bytes().begin(), out.bytes().end(), prefix.begin()),
        "UI write reproduces the synthetic prefix byte for byte");

  out.set_position(0);
  const UiState round_trip = read_ui_state(out);
  check(same_ui(round_trip, state), "UI round-trip");
}

void test_ui_state_defaults() {
  UiState state;
  state.save_manager_return_screen_id = 41;
  state.map_center_x = -100;
  state.map_center_y = 200;
  state.star_map_weapon_panel_open = true;
  state.film_camera_follow = true;
  state.player_star_day_prepared = true;
  state.shown_player_tips = 0x01020304u;

  srhd::resources::ByteBuffer out;
  write_ui_state(state, out);
  std::vector<std::uint8_t> bytes(out.data(), out.data() + out.size());
  check(bytes[13] == 0 && bytes[15] == 0 && bytes[16] == 0 &&
            bytes[17] == 0 && bytes[18] == 0,
        "reserved UI bytes and constant false byte are zero");
  check(srhd::core::decode_i32_le(bytes.data() + 24) == 0,
        "UI offset 24 is always zero");
  out.set_position(0);
  check(same_ui(read_ui_state(out), state), "UI defaults round-trip");
}

void test_message_versions() {
  const PersistentPlayerMessage message = sample_message();

  srhd::resources::ByteBuffer v108;
  write_message(message, v108, 108);
  v108.set_position(0);
  const PersistentPlayerMessage decoded108 = read_message(v108, 108);
  PersistentPlayerMessage without_override = message;
  without_override.image_name_override.clear();
  check(same_message(decoded108, without_override), "v108 message round-trip");
  const std::size_t fixed_bytes = 1 + 4 + 4 + 1 + 12 + 12 + 1 + 1;
  check(v108.size() == 2 * (message.key.size() + 1) + fixed_bytes +
                           2 * (message.text.size() + 1),
        "v108 message omits ImageNameOverride");

  srhd::resources::ByteBuffer v109;
  write_message(message, v109, 109);
  v109.set_position(0);
  const PersistentPlayerMessage decoded109 = read_message(v109, 109);
  check(same_message(decoded109, message), "v109 message round-trip");
  check(v109.size() - v108.size() ==
            2 * (message.image_name_override.size() + 1),
        "v109 message appends UTF-16Z ImageNameOverride");

  const std::vector<std::uint8_t>& bytes = v109.bytes();
  const std::size_t key_bytes = 2 * (message.key.size() + 1);
  const std::size_t text_bytes = 2 * (message.text.size() + 1);
  const std::size_t ids_offset = key_bytes + 1 + 4 + 4 + text_bytes + 1;
  check(bytes[key_bytes] == message.kind, "message kind after UTF-16Z key");
  check(bytes[ids_offset - 1] == 0, "message constant false byte is zero");
  check(srhd::core::decode_u32_le(bytes.data() + ids_offset) == 11u &&
            srhd::core::decode_u32_le(bytes.data() + ids_offset + 4) == 22u &&
            srhd::core::decode_u32_le(bytes.data() + ids_offset + 8) == 33u,
        "three ship ids precede planet ids");
  check(srhd::core::decode_u32_le(bytes.data() + ids_offset + 12) == 111u &&
            srhd::core::decode_u32_le(bytes.data() + ids_offset + 16) == 222u &&
            srhd::core::decode_u32_le(bytes.data() + ids_offset + 20) == 333u,
        "three planet ids follow ship ids");

  expect_throw([&] {
    srhd::resources::ByteBuffer truncated(v109.bytes());
    truncated.set_size(4);
    truncated.set_position(0);
    read_message(truncated, 109);
  }, "truncated message is rejected");
}

void test_hold_stride() {
  const std::vector<HoldEntry> entries = sample_hold();
  srhd::resources::ByteBuffer out;
  write_hold(entries, out);
  check(out.size() == 2 + entries.size() * HoldEntry::kSerializedSize,
        "hold stride is 6 bytes per entry");

  const std::vector<std::uint8_t>& bytes = out.bytes();
  check(srhd::core::decode_u16_le(bytes.data()) == 2, "hold count is u16");
  check(bytes[2] == 1 && bytes[3] == 9 &&
            srhd::core::decode_u32_le(bytes.data() + 4) == 0x11223344u,
        "first hold entry layout");
  check(bytes[8] == 3 && bytes[9] == 4 &&
            srhd::core::decode_u32_le(bytes.data() + 10) == 0xAABBCCDDu,
        "second hold entry layout");

  out.set_position(0);
  check(same_hold(read_hold(out), entries), "hold round-trip");

  std::vector<HoldEntry> huge(65536);
  expect_throw([&] {
    srhd::resources::ByteBuffer buffer;
    write_hold(huge, buffer);
  }, "hold count above u16 is rejected");
}

void test_game_state() {
  GameStateBlock block;
  block.ui.save_manager_return_screen_id = 16;
  block.ui.map_center_x = -50;
  block.ui.map_center_y = 75;
  block.ui.star_map_weapon_panel_open = true;
  block.ui.film_camera_follow = true;
  block.ui.player_star_day_prepared = true;
  block.ui.shown_player_tips = 0xFEEDFACEu;
  block.messages.push_back(sample_message());
  block.messages.push_back(sample_message());
  block.messages[1].key = u"second";
  block.hold = sample_hold();
  block.galaxy_bytes = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02};

  srhd::resources::ByteBuffer out;
  write_game_state(block, out);
  const std::vector<std::uint8_t>& bytes = out.bytes();
  check(srhd::core::decode_i32_le(bytes.data() + 28) == 2,
        "game state message count is i32 at offset 28");
  check(bytes[32] == static_cast<std::uint8_t>(u'e') &&
            bytes[33] == 0,
        "game state first message starts at offset 32");

  out.set_position(0);
  const GameStateBlock decoded = read_game_state(out, block.version);
  check(same_ui(decoded.ui, block.ui), "game state UI round-trip");
  check(decoded.messages.size() == block.messages.size(),
        "game state message count round-trip");
  check(same_message(decoded.messages[0], block.messages[0]) &&
            same_message(decoded.messages[1], block.messages[1]),
        "game state messages round-trip");
  check(same_hold(decoded.hold, block.hold), "game state hold round-trip");
  check(decoded.galaxy_bytes == block.galaxy_bytes,
        "game state opaque galaxy bytes round-trip");

  srhd::resources::ByteBuffer legacy;
  GameStateBlock legacy_block = block;
  legacy_block.version = 108;
  write_game_state(legacy_block, legacy);
  legacy.set_position(0);
  const GameStateBlock decoded_legacy = read_game_state(legacy, 108);
  check(decoded_legacy.messages[0].image_name_override.empty(),
        "legacy game state omits ImageNameOverride");
}

void test_snapshot_xor() {
  MemorySnapshot snapshot;
  snapshot.messages.push_back(sample_message());
  snapshot.shown_player_tips = 0x12345678u;
  snapshot.hold = sample_hold();
  snapshot.galaxy_bytes = {0x01, 0x02, 0x03, 0x04, 0x05};
  snapshot.talk_ship_id = 42u;
  snapshot.talk_planet_id = 43u;
  snapshot.inspected_ship_id = 44u;

  const std::int32_t seed = 12345;
  srhd::resources::ByteBuffer out;
  write_snapshot(snapshot, out, seed);

  srhd::resources::ByteBuffer plain;
  plain.add_i32(static_cast<std::int32_t>(snapshot.messages.size()));
  write_message(snapshot.messages[0], plain, snapshot.version);
  plain.add_u32(snapshot.shown_player_tips);
  write_hold(snapshot.hold, plain);
  plain.add_bytes(snapshot.galaxy_bytes.data(), snapshot.galaxy_bytes.size());
  plain.add_u32(snapshot.talk_ship_id);
  plain.add_u32(snapshot.talk_planet_id);
  plain.add_u32(snapshot.inspected_ship_id);
  check(out.size() == plain.size(),
        "snapshot has no header, CRC or compression overhead");
  check(out.bytes() != plain.bytes(), "snapshot payload is XOR encrypted");
  check(out.bytes() == apply_snapshot_xor(plain.bytes(), seed),
        "snapshot XOR keystream matches the seed");
  check(apply_snapshot_xor(out.bytes(), 54321) != plain.bytes(),
        "a different seed does not decrypt the snapshot");
  check(apply_snapshot_xor(out.bytes(), seed) == plain.bytes(),
        "snapshot XOR is its own inverse");

  const MemorySnapshot decoded = read_snapshot(out.data(), out.size(), seed);
  check(decoded.messages.size() == 1 &&
            same_message(decoded.messages[0], snapshot.messages[0]),
        "snapshot messages round-trip");
  check(decoded.shown_player_tips == snapshot.shown_player_tips,
        "snapshot tips round-trip");
  check(same_hold(decoded.hold, snapshot.hold), "snapshot hold round-trip");
  check(decoded.galaxy_bytes == snapshot.galaxy_bytes,
        "snapshot galaxy bytes round-trip");
  check(decoded.talk_ship_id == snapshot.talk_ship_id &&
            decoded.talk_planet_id == snapshot.talk_planet_id &&
            decoded.inspected_ship_id == snapshot.inspected_ship_id,
        "snapshot target ids round-trip");

  expect_throw([&] { read_snapshot(nullptr, 8, seed); },
               "null snapshot payload is rejected");
  expect_throw([&] { read_snapshot(out.data(), 4, seed); },
               "truncated snapshot is rejected");
}

} // namespace

int main() {
  test_ui_state_prefix();
  test_ui_state_defaults();
  test_message_versions();
  test_hold_stride();
  test_game_state();
  test_snapshot_xor();
  if (failures == 0) {
    std::printf("save_state_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
