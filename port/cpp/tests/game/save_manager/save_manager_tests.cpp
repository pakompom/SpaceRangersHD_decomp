#include "srhd/game/save_manager/save_manager.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace srhd::game::save_manager;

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
  } catch (const SaveManagerError&) {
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

void append_string(std::vector<std::uint8_t>& out,
                   const std::u16string& value) {
  for (const char16_t unit : value) {
    const auto bits = static_cast<std::uint32_t>(unit);
    out.push_back(static_cast<std::uint8_t>(bits));
    out.push_back(static_cast<std::uint8_t>(bits >> 8));
  }
  out.push_back(0);
  out.push_back(0);
}

std::vector<std::uint8_t> version_bytes(const std::u16string& magic,
                                        const std::u16string& version) {
  std::vector<std::uint8_t> out;
  append_string(out, magic);
  append_string(out, version);
  return out;
}

void test_paths() {
  check(kAutoSaveFileName == u"AutoSave.sav", "AutoSaveFileName constant");
  check(kTurnSaveFileName == u"TurnSave.sav", "TurnSaveFileName constant");
  check(save_file_name(auto_save_slot()) == u"AutoSave.sav", "AutoSave name");
  check(save_file_name(turn_save_slot()) == u"TurnSave.sav", "TurnSave name");
  check(save_file_name(quick_save_slot(1)) == u"QuickSave.sav",
        "QuickSave[1] name");
  check(save_file_name(quick_save_slot(2)) == u"QuickSave2.sav",
        "QuickSave[2] name");
  check(save_file_name(quick_save_slot(3)) == u"QuickSave3.sav",
        "QuickSave[3] name");
  check(quick_save_file_name(1) == u"QuickSave.sav", "quick name helper 1");
  check(quick_save_file_name(2) == u"QuickSave2.sav", "quick name helper 2");
  check(quick_save_file_name(3) == u"QuickSave3.sav", "quick name helper 3");
  check(save_file_name(manual_save_slot(u"Hero")) == u"Hero.sav",
        "manual save name");

  check(sidecar_file_name(auto_save_slot()) == u"AutoSave.txt",
        "AutoSave sidecar");
  check(sidecar_file_name(turn_save_slot()) == u"TurnSave.txt",
        "TurnSave sidecar");
  check(sidecar_file_name(quick_save_slot(1)) == u"QuickSave.txt",
        "QuickSave[1] sidecar");
  check(sidecar_file_name(quick_save_slot(2)) == u"QuickSave2.txt",
        "QuickSave[2] sidecar");
  check(sidecar_file_name(quick_save_slot(3)) == u"QuickSave3.txt",
        "QuickSave[3] sidecar");
  check(sidecar_file_name(manual_save_slot(u"Hero")) == u"Hero.txt",
        "manual sidecar");

  const std::u16string directory = u"C:\\Games\\Rangers\\save";
  check(save_path(directory, auto_save_slot()) ==
            u"C:\\Games\\Rangers\\save\\AutoSave.sav",
        "AutoSave path");
  check(sidecar_path(directory, quick_save_slot(2)) ==
            u"C:\\Games\\Rangers\\save\\QuickSave2.txt",
        "QuickSave[2] sidecar path");
  check(save_path(directory, manual_save_slot(u"Hero")) ==
            u"C:\\Games\\Rangers\\save\\Hero.sav",
        "manual save path");

  expect_throw([] { quick_save_slot(0); }, "quick slot index 0 rejected");
  expect_throw([] { quick_save_slot(4); }, "quick slot index 4 rejected");
  expect_throw([] { quick_save_file_name(0); }, "quick name index 0 rejected");
}

void test_version() {
  check(read_save_version(version_bytes(u"RSG", u"v167")) == 167,
        "read version 167");
  check(read_save_version(version_bytes(u"RSX", u"v167")) == 167,
        "read version ignores RSG magic");
  check(read_save_version(version_bytes(u"RSG", u"v44 beta")) == 44,
        "read version extracts embedded digits");
  expect_throw([] { read_save_version(std::vector<std::uint8_t>{}); },
               "empty version buffer rejected");
  expect_throw([] { read_save_version(version_bytes(u"RSG", u"none")); },
               "version without digits rejected");
  std::vector<std::uint8_t> truncated = version_bytes(u"RSG", u"v167");
  truncated.resize(truncated.size() - 1);
  expect_throw([&] { read_save_version(truncated); },
               "truncated second string rejected");

  check(!is_scannable_version(12), "scanner rejects version 12");
  check(is_scannable_version(13), "scanner accepts version 13");
  check(is_scannable_version(44), "scanner accepts version 44");
  check(is_scannable_version(167), "scanner accepts version 167");
  check(!is_scannable_version(168), "scanner rejects version 168");
  check(!is_loadable_version(12), "loader rejects version 12");
  check(!is_loadable_version(13), "loader rejects version 13");
  check(is_loadable_version(44), "loader accepts version 44");
  check(is_loadable_version(167), "loader accepts version 167");
  check(!is_loadable_version(168), "loader rejects version 168");
}

void test_journal() {
  const std::vector<JournalEntry> entries = {
      {7, u"First"}, {-3, u""}, {12345, u"\u0414\u043d\u0435\u0432\u043d\u0438\u043a"}};
  std::vector<std::uint8_t> bytes;
  write_journal(bytes, entries);
  check(bytes.size() >= 4 && bytes[0] == 3 && bytes[1] == 0 && bytes[2] == 0 &&
            bytes[3] == 0,
        "journal count is u32 LE");

  const std::vector<JournalEntry> decoded = read_journal(bytes);
  check(decoded.size() == entries.size(), "journal round-trip count");
  bool same = true;
  for (std::size_t i = 0; i < entries.size(); ++i) {
    same = same && decoded[i].turn == entries[i].turn &&
           decoded[i].text == entries[i].text;
  }
  check(same, "journal round-trip fields");

  check(read_journal(std::vector<std::uint8_t>{0, 0, 0, 0}).empty(),
        "empty journal");
  expect_throw([] { read_journal(std::vector<std::uint8_t>{}); },
               "empty journal buffer rejected");
  expect_throw([&] { read_journal(bytes.data(), bytes.size() - 1); },
               "truncated journal rejected");

  std::vector<JournalEntry> at_cap(kMaxJournalEntries);
  std::vector<std::uint8_t> cap_bytes;
  write_journal(cap_bytes, at_cap);
  check(read_journal(cap_bytes).size() == kMaxJournalEntries,
        "journal cap 10000 accepted");
  at_cap.emplace_back();
  expect_throw([&] { write_journal(bytes, at_cap); },
               "journal cap 10001 rejected by writer");

  std::vector<std::uint8_t> bad_count = {0x11, 0x27, 0x00, 0x00};
  expect_throw([&] { read_journal(bad_count); },
               "journal cap 10001 rejected by reader");
}

void test_player_core() {
  PlayerCore player;
  player.money = 0x89ABCDEFu;
  player.name = u"\u041a\u0430\u043f\u0438\u0442\u0430\u043d";
  player.owner_id = 0x05;
  player.pilot_race = 0x03;
  player.base_skills = {0, 1, 2, 3, 4, 5};

  std::vector<std::uint8_t> bytes;
  write_player_core(bytes, player);
  const std::size_t name_bytes = (player.name.size() + 1) * 2;
  check(bytes.size() == 4 + name_bytes + 1 + 1 + kBaseSkillCount,
        "player core serialized size");
  check(bytes[0] == 0xEF && bytes[1] == 0xCD && bytes[2] == 0xAB &&
            bytes[3] == 0x89,
        "player money is u32 LE");
  const std::size_t tail = 4 + name_bytes;
  check(bytes[tail] == 0x05, "player owner id is one byte");
  check(bytes[tail + 1] == 0x03, "player race is one byte");
  for (std::size_t i = 0; i < kBaseSkillCount; ++i) {
    check(bytes[tail + 2 + i] == i, "player base skill byte");
  }

  const PlayerCore decoded = read_player_core(bytes);
  check(decoded.money == player.money, "player money round-trip");
  check(decoded.name == player.name, "player name round-trip");
  check(decoded.owner_id == player.owner_id, "player owner id round-trip");
  check(decoded.pilot_race == player.pilot_race, "player race round-trip");
  check(decoded.base_skills == player.base_skills,
        "player base skills round-trip");

  std::vector<std::uint8_t> with_tail = bytes;
  with_tail.push_back(0x99);
  check(read_player_core(with_tail).money == player.money,
        "player reader accepts trailing bytes");
  expect_throw([] { read_player_core(std::vector<std::uint8_t>{}); },
               "empty player core rejected");
  expect_throw([&] { read_player_core(bytes.data(), bytes.size() - 1); },
               "truncated player core rejected");
}

} // namespace

int main() {
  test_paths();
  test_version();
  test_journal();
  test_player_core();
  if (failures != 0) {
    std::fprintf(stderr, "%d save manager test(s) failed\n", failures);
    return 1;
  }
  std::fprintf(stdout, "save manager tests passed\n");
  return 0;
}
