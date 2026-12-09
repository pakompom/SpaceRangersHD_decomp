#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace srhd::game::save_manager {

inline constexpr std::int32_t kMinScannableVersion = 13;
inline constexpr std::size_t kMaxJournalEntries = 10000;
inline constexpr std::size_t kBaseSkillCount = 6;
inline constexpr char16_t kPathSeparator = u'\\';

inline constexpr std::u16string_view kAutoSaveFileName = u"AutoSave.sav";
inline constexpr std::u16string_view kTurnSaveFileName = u"TurnSave.sav";

class SaveManagerError : public std::runtime_error {
public:
  explicit SaveManagerError(const std::string& message);
};

enum class SaveKind : std::uint8_t {
  AutoSave,
  TurnSave,
  QuickSave,
  Manual,
};

struct SaveSlot {
  SaveKind kind = SaveKind::Manual;
  int quick_index = 0;
  std::u16string file_name;
};

SaveSlot auto_save_slot();
SaveSlot turn_save_slot();
SaveSlot quick_save_slot(int index);
SaveSlot manual_save_slot(std::u16string file_name);

std::u16string quick_save_file_name(int index);
std::u16string save_file_name(const SaveSlot& slot);
std::u16string sidecar_file_name(const SaveSlot& slot);
std::u16string save_path(const std::u16string& directory, const SaveSlot& slot);
std::u16string sidecar_path(const std::u16string& directory,
                            const SaveSlot& slot);

std::int32_t read_save_version(const std::uint8_t* bytes, std::size_t size);
std::int32_t read_save_version(const std::vector<std::uint8_t>& bytes);

bool is_scannable_version(std::int32_t version);
bool is_loadable_version(std::int32_t version);

struct JournalEntry {
  std::int32_t turn = 0;
  std::u16string text;
};

void write_journal(std::vector<std::uint8_t>& out,
                   const std::vector<JournalEntry>& entries);
std::vector<JournalEntry> read_journal(const std::uint8_t* bytes,
                                       std::size_t size);
std::vector<JournalEntry> read_journal(const std::vector<std::uint8_t>& bytes);

struct PlayerCore {
  std::uint32_t money = 0;
  std::u16string name;
  std::uint8_t owner_id = 0;
  std::uint8_t pilot_race = 0;
  std::array<std::uint8_t, kBaseSkillCount> base_skills{};
};

void write_player_core(std::vector<std::uint8_t>& out,
                       const PlayerCore& player);
PlayerCore read_player_core(const std::uint8_t* bytes, std::size_t size);
PlayerCore read_player_core(const std::vector<std::uint8_t>& bytes);

} // namespace srhd::game::save_manager
