#include "srhd/game/save_manager/save_manager.hpp"

#include "srhd/core/byte_reader.hpp"
#include "srhd/game/save_load.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace srhd::game::save_manager {

SaveManagerError::SaveManagerError(const std::string& message)
    : std::runtime_error(message) {}

namespace {

std::u16string read_wide_string_z(srhd::core::ByteReader& reader) {
  std::u16string result;
  for (;;) {
    const std::uint16_t unit = reader.read_u16();
    if (unit == 0) {
      return result;
    }
    result.push_back(static_cast<char16_t>(unit));
  }
}

std::uint8_t read_u8(srhd::core::ByteReader& reader,
                     const std::uint8_t* bytes) {
  const std::size_t offset = reader.offset();
  reader.skip(1);
  return bytes[offset];
}

void append_u8(std::vector<std::uint8_t>& out, std::uint8_t value) {
  out.push_back(value);
}

void append_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
  out.push_back(static_cast<std::uint8_t>(value));
  out.push_back(static_cast<std::uint8_t>(value >> 8));
  out.push_back(static_cast<std::uint8_t>(value >> 16));
  out.push_back(static_cast<std::uint8_t>(value >> 24));
}

void append_i32(std::vector<std::uint8_t>& out, std::int32_t value) {
  append_u32(out, static_cast<std::uint32_t>(value));
}

void append_wide_string_z(std::vector<std::uint8_t>& out,
                          const std::u16string& value) {
  for (const char16_t unit : value) {
    const auto bits = static_cast<std::uint32_t>(unit);
    out.push_back(static_cast<std::uint8_t>(bits));
    out.push_back(static_cast<std::uint8_t>(bits >> 8));
  }
  out.push_back(0);
  out.push_back(0);
}

std::int32_t parse_version_digits(const std::u16string& text) {
  std::uint64_t value = 0;
  bool found = false;
  for (const char16_t unit : text) {
    if (unit >= u'0' && unit <= u'9') {
      value = value * 10u + static_cast<std::uint64_t>(unit - u'0');
      found = true;
      if (value > std::numeric_limits<std::uint32_t>::max()) {
        throw SaveManagerError("save version is out of range");
      }
    }
  }
  if (!found) {
    throw SaveManagerError("save version has no digits");
  }
  return static_cast<std::int32_t>(static_cast<std::uint32_t>(value));
}

std::u16string with_extension(const std::u16string& base_name,
                              std::u16string_view extension) {
  std::u16string result(base_name);
  result.push_back(u'.');
  result.append(extension);
  return result;
}

std::u16string join_path(const std::u16string& directory,
                         const std::u16string& file_name) {
  std::u16string result(directory);
  result.push_back(kPathSeparator);
  result.append(file_name);
  return result;
}

std::u16string quick_save_base_name(int index) {
  if (index < 1 || index > 3) {
    throw SaveManagerError("quick save index must be in 1..3");
  }
  if (index == 1) {
    return std::u16string(u"QuickSave");
  }
  return std::u16string(u"QuickSave") +
         static_cast<char16_t>(u'0' + static_cast<char16_t>(index));
}

std::u16string slot_base_name(const SaveSlot& slot) {
  switch (slot.kind) {
  case SaveKind::AutoSave:
    return std::u16string(u"AutoSave");
  case SaveKind::TurnSave:
    return std::u16string(u"TurnSave");
  case SaveKind::QuickSave:
    return quick_save_base_name(slot.quick_index);
  case SaveKind::Manual:
    return slot.file_name;
  }
  throw SaveManagerError("unknown save kind");
}

} // namespace

SaveSlot auto_save_slot() {
  SaveSlot slot;
  slot.kind = SaveKind::AutoSave;
  return slot;
}

SaveSlot turn_save_slot() {
  SaveSlot slot;
  slot.kind = SaveKind::TurnSave;
  return slot;
}

SaveSlot quick_save_slot(int index) {
  if (index < 1 || index > 3) {
    throw SaveManagerError("quick save index must be in 1..3");
  }
  SaveSlot slot;
  slot.kind = SaveKind::QuickSave;
  slot.quick_index = index;
  return slot;
}

SaveSlot manual_save_slot(std::u16string file_name) {
  SaveSlot slot;
  slot.kind = SaveKind::Manual;
  slot.file_name = std::move(file_name);
  return slot;
}

std::u16string quick_save_file_name(int index) {
  return with_extension(quick_save_base_name(index), u"sav");
}

std::u16string save_file_name(const SaveSlot& slot) {
  return with_extension(slot_base_name(slot), u"sav");
}

std::u16string sidecar_file_name(const SaveSlot& slot) {
  return with_extension(slot_base_name(slot), u"txt");
}

std::u16string save_path(const std::u16string& directory,
                         const SaveSlot& slot) {
  return join_path(directory, save_file_name(slot));
}

std::u16string sidecar_path(const std::u16string& directory,
                            const SaveSlot& slot) {
  return join_path(directory, sidecar_file_name(slot));
}

std::int32_t read_save_version(const std::uint8_t* bytes, std::size_t size) {
  if (bytes == nullptr || size == 0) {
    throw SaveManagerError("empty save buffer");
  }
  try {
    srhd::core::ByteReader reader(bytes, size);
    (void)read_wide_string_z(reader);
    return parse_version_digits(read_wide_string_z(reader));
  } catch (const SaveManagerError&) {
    throw;
  } catch (const std::exception& error) {
    throw SaveManagerError(std::string("truncated save version: ") +
                           error.what());
  }
}

std::int32_t read_save_version(const std::vector<std::uint8_t>& bytes) {
  return read_save_version(bytes.data(), bytes.size());
}

bool is_scannable_version(std::int32_t version) {
  return version >= kMinScannableVersion &&
         version <= static_cast<std::int32_t>(kCurrentSaveVersion);
}

bool is_loadable_version(std::int32_t version) {
  return version >= static_cast<std::int32_t>(kMinimumLoadableSaveVersion) &&
         version <= static_cast<std::int32_t>(kCurrentSaveVersion);
}

void write_journal(std::vector<std::uint8_t>& out,
                   const std::vector<JournalEntry>& entries) {
  if (entries.size() > kMaxJournalEntries) {
    throw SaveManagerError("journal entry count exceeds 10000");
  }
  append_u32(out, static_cast<std::uint32_t>(entries.size()));
  for (const JournalEntry& entry : entries) {
    append_i32(out, entry.turn);
    append_wide_string_z(out, entry.text);
  }
}

std::vector<JournalEntry> read_journal(const std::uint8_t* bytes,
                                       std::size_t size) {
  if (bytes == nullptr || size == 0) {
    throw SaveManagerError("empty journal buffer");
  }
  try {
    srhd::core::ByteReader reader(bytes, size);
    const std::uint32_t raw_count = reader.read_u32();
    if (raw_count > kMaxJournalEntries) {
      throw SaveManagerError("journal entry count exceeds 10000");
    }
    std::vector<JournalEntry> entries;
    entries.reserve(raw_count);
    for (std::uint32_t i = 0; i < raw_count; ++i) {
      JournalEntry entry;
      entry.turn = reader.read_i32();
      entry.text = read_wide_string_z(reader);
      entries.push_back(std::move(entry));
    }
    return entries;
  } catch (const SaveManagerError&) {
    throw;
  } catch (const std::exception& error) {
    throw SaveManagerError(std::string("corrupted journal: ") + error.what());
  }
}

std::vector<JournalEntry> read_journal(const std::vector<std::uint8_t>& bytes) {
  return read_journal(bytes.data(), bytes.size());
}

void write_player_core(std::vector<std::uint8_t>& out,
                       const PlayerCore& player) {
  append_u32(out, player.money);
  append_wide_string_z(out, player.name);
  append_u8(out, player.owner_id);
  append_u8(out, player.pilot_race);
  for (const std::uint8_t skill : player.base_skills) {
    append_u8(out, skill);
  }
}

PlayerCore read_player_core(const std::uint8_t* bytes, std::size_t size) {
  if (bytes == nullptr || size == 0) {
    throw SaveManagerError("empty player core buffer");
  }
  try {
    srhd::core::ByteReader reader(bytes, size);
    PlayerCore player;
    player.money = reader.read_u32();
    player.name = read_wide_string_z(reader);
    player.owner_id = read_u8(reader, bytes);
    player.pilot_race = read_u8(reader, bytes);
    for (std::size_t i = 0; i < kBaseSkillCount; ++i) {
      player.base_skills[i] = read_u8(reader, bytes);
    }
    return player;
  } catch (const SaveManagerError&) {
    throw;
  } catch (const std::exception& error) {
    throw SaveManagerError(std::string("corrupted player core: ") +
                           error.what());
  }
}

PlayerCore read_player_core(const std::vector<std::uint8_t>& bytes) {
  return read_player_core(bytes.data(), bytes.size());
}

} // namespace srhd::game::save_manager
