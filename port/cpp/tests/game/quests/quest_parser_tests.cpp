#include "srhd/game/quests/quest_parser.hpp"

#include "srhd/core/crc32.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

namespace {

using namespace srhd::game::quests;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

class Writer {
public:
  void i32(std::int32_t value) {
    const auto bits = static_cast<std::uint32_t>(value);
    for (int shift = 0; shift < 32; shift += 8) {
      bytes.push_back(static_cast<std::uint8_t>(bits >> shift));
    }
  }

  void u8(std::uint8_t value) { bytes.push_back(value); }

  void u16(std::uint16_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value));
    bytes.push_back(static_cast<std::uint8_t>(value >> 8));
  }

  void f64(double value) {
    std::uint64_t bits = 0;
    static_assert(sizeof(bits) == sizeof(value));
    std::memcpy(&bits, &value, sizeof(bits));
    for (int shift = 0; shift < 64; shift += 8) {
      bytes.push_back(static_cast<std::uint8_t>(bits >> shift));
    }
  }

  void boolean(bool value) { u8(value ? 1u : 0u); }

  void text(std::initializer_list<std::u16string> lines) {
    i32(static_cast<std::int32_t>(lines.size()));
    for (const std::u16string& line : lines) {
      i32(static_cast<std::int32_t>(line.size()));
      for (const char16_t unit : line) {
        u16(static_cast<std::uint16_t>(unit));
      }
    }
  }

  void text() { i32(0); }

  void mark(const char* name) { offsets[name] = bytes.size(); }

  std::size_t at(const char* name) const { return offsets.at(name); }

  void set_i32(std::size_t offset, std::int32_t value) {
    const auto bits = static_cast<std::uint32_t>(value);
    for (int shift = 0; shift < 32; shift += 8) {
      bytes[offset + static_cast<std::size_t>(shift / 8)] =
          static_cast<std::uint8_t>(bits >> shift);
    }
  }

  std::vector<std::uint8_t> bytes;

private:
  std::map<std::string, std::size_t> offsets;
};

void write_event(Writer& writer) {
  writer.text({u"event-text"});
  writer.text({u"event-picture"});
  writer.text({u"event-sound"});
  writer.text({u"event-music"});
}

void write_change(Writer& writer, std::int32_t value,
                  std::uint8_t visibility, std::uint8_t kind) {
  writer.i32(value);
  writer.u8(visibility);
  writer.u8(kind);
  writer.text({u"change-expression"});
  write_event(writer);
}

Writer build_quest(std::size_t* header_end = nullptr,
                   bool with_changelog = true) {
  Writer writer;
  writer.i32(with_changelog ? kVersionWithChangelog : kCurrentFormatFloor);
  if (with_changelog) {
    writer.mark("major");
    writer.i32(1);
    writer.i32(0);
    writer.mark("changelog_lines");
    writer.text({u"  v1  "});
  }
  writer.u8(0x1F);
  writer.boolean(true);
  writer.u8(0x40);
  writer.u8(0x07);
  writer.u8(0x1F);
  writer.i32(12);
  writer.i32(800);
  writer.i32(600);
  writer.i32(10);
  writer.i32(8);
  writer.i32(7);
  writer.i32(50);
  writer.mark("parameter_count");
  writer.i32(1);
  writer.i32(-5);
  writer.i32(9);
  writer.i32(2);
  writer.boolean(true);
  writer.boolean(false);
  writer.boolean(true);
  writer.mark("view_string_count");
  writer.i32(1);
  writer.boolean(true);
  writer.text({u"  Money  "});
  writer.i32(0);
  writer.i32(100);
  writer.text({u"small", u" big "});
  write_event(writer);
  writer.text({u"[0h9]"});
  writer.text({u"star"});
  writer.text({u"planet"});
  writer.text({u"date"});
  writer.text({u"money"});
  writer.text({u"from planet"});
  writer.text({u"from star"});
  writer.text({u"ranger"});
  writer.mark("location_count");
  writer.i32(1);
  writer.mark("path_count");
  writer.i32(1);
  writer.text({u"success"});
  writer.text({u"description"});
  if (header_end != nullptr) {
    *header_end = writer.bytes.size();
  }
  writer.i32(3);
  writer.i32(120);
  writer.i32(45);
  writer.i32(77);
  writer.i32(2);
  writer.u8(3);
  writer.i32(1);
  writer.i32(1);
  write_change(writer, 4, 1, 0);
  writer.i32(1);
  write_event(writer);
  writer.boolean(true);
  writer.text({u"1+1"});
  writer.f64(2.5);
  writer.i32(1);
  writer.i32(99);
  writer.i32(77);
  writer.i32(78);
  writer.boolean(true);
  writer.i32(6);
  writer.i32(4);
  writer.i32(1);
  writer.i32(1);
  writer.i32(0);
  writer.i32(100);
  writer.i32(2);
  writer.boolean(true);
  writer.i32(1);
  writer.i32(2);
  writer.i32(1);
  writer.boolean(false);
  writer.i32(5);
  writer.i32(1);
  writer.i32(1);
  write_change(writer, -2, 2, 2);
  writer.text({u"condition"});
  writer.text({u" go "});
  write_event(writer);
  return writer;
}

void test_full_parse() {
  const Quest quest = QuestParser::parse(build_quest().bytes, false);
  check(quest.format_version == kVersionWithChangelog, "format version");
  check(quest.major_version == 1 && quest.minor_version == 0, "major/minor");
  check(quest.change_log_text.text == u"v1", "changelog trimmed");
  check(quest.issuer_race_mask == 0x1F && quest.complete_on_finish,
        "issuer mask and complete-on-finish");
  check(quest.target_owner_mask == 0x40 && quest.player_career_mask == 0x07 &&
            quest.player_race_mask == 0x1F,
        "masks");
  check(quest.success_relation_delta == 12 && quest.editor_screen_width == 800 &&
            quest.editor_screen_height == 600 && quest.editor_grid_width == 10 &&
            quest.editor_grid_height == 8,
        "editor fields");
  check(quest.default_traversal_limit == 7 && quest.difficulty == 50,
        "traversal and difficulty");
  check(quest.parameters.size() == 1, "parameter count");
  const Parameter& parameter = quest.parameters[0];
  check(parameter.min_value == -5 && parameter.max_value == 9 &&
            parameter.critical_outcome == 2,
        "parameter bounds");
  check(parameter.show_when_zero && !parameter.critical_at_minimum &&
            parameter.enabled && parameter.is_money,
        "parameter flags");
  check(parameter.name_text.text == u"Money", "parameter name trimmed");
  check(parameter.view_strings.size() == 1 &&
            parameter.view_strings[0].min_value == 0 &&
            parameter.view_strings[0].max_value == 100 &&
            parameter.view_strings[0].text.text == u"small\r\nbig",
        "view strings joined with CRLF");
  check(parameter.critical_event.text.text == u"event-text" &&
            parameter.critical_event.picture.text == u"event-picture" &&
            parameter.critical_event.sound.text == u"event-sound" &&
            parameter.critical_event.music.text == u"event-music",
        "parameter critical event");
  check(parameter.initial_range.text == u"[0h9]", "initial range text");
  check(quest.to_star_text.text == u"star" &&
            quest.to_planet_text.text == u"planet" &&
            quest.date_text.text == u"date" && quest.money_text.text == u"money" &&
            quest.from_planet_text.text == u"from planet" &&
            quest.from_star_text.text == u"from star" &&
            quest.ranger_text.text == u"ranger",
        "quest texts");
  check(quest.location_count == 1 && quest.path_count == 1, "counts");
  check(quest.quest_success_gov_message_text.text == u"success" &&
            quest.quest_description_text.text == u"description",
        "government message and description");
  check(!quest.header_only, "header_only flag false");
  check(quest.locations.size() == 1 && quest.paths.size() == 1,
        "locations loaded before paths");
  const Location& location = quest.locations[0];
  check(location.days == 3 && location.editor_x == 120 &&
            location.editor_y == 45 && location.id == 77 &&
            location.visit_limit == 2,
        "location header");
  check(location.location_type == 3 && location.is_success &&
            !location.is_start && !location.is_empty && !location.is_failure &&
            !location.is_death,
        "location type flags");
  check(location.parameter_changes.size() == 1 &&
            location.parameter_changes[0].parameter_index == 1 &&
            location.parameter_changes[0].change_value == 4 &&
            location.parameter_changes[0].set_value &&
            location.parameter_changes[0].visibility_change == 1,
        "location change");
  check(location.events.size() == 1 && location.events[0].text.text == u"event-text",
        "location event");
  check(location.use_event_expression &&
            location.event_expression.text == u"1+1",
        "location event expression");
  const Path& path = quest.paths[0];
  check(path.priority == 2.5 && path.days == 1 && path.id == 99 &&
            path.from_location_id == 77 && path.to_location_id == 78 &&
            path.always_show && path.traversal_limit == 6 &&
            path.display_order == 4,
        "path header");
  check(path.value_constraints.size() == 1 &&
            path.value_constraints[0].parameter_index == 1 &&
            path.value_constraints[0].min_value == 0 &&
            path.value_constraints[0].max_value == 100 &&
            path.value_constraints[0].value_constraint.values ==
                std::vector<std::int32_t>{1, 2} &&
            path.value_constraints[0].value_constraint.accept_listed &&
            path.value_constraints[0].multiple_constraint.values ==
                std::vector<std::int32_t>{5} &&
            !path.value_constraints[0].multiple_constraint.accept_listed,
        "path value constraints");
  check(path.changes.size() == 1 && path.changes[0].change_value == -2 &&
            path.changes[0].change_by_percent &&
            path.changes[0].visibility_change == 2,
        "path change");
  check(path.condition_expression.text == u"condition" &&
            path.caption.text == u"go" && !path.is_automatic &&
            path.event.text.text == u"event-text",
        "path texts");
}

void test_legacy_free_floor_version() {
  const Quest quest = QuestParser::parse(build_quest(nullptr, false).bytes, true);
  check(quest.format_version == kCurrentFormatFloor, "1126 format version");
  check(quest.major_version == 1 && quest.minor_version == 0 &&
            quest.change_log_text.text.empty(),
        "1126 has no major/minor/changelog fields");
  check(quest.quest_description_text.text == u"description",
        "1126 description still parsed");
}

void test_header_only() {
  std::size_t header_end = 0;
  const std::vector<std::uint8_t> bytes = build_quest(&header_end).bytes;
  const Quest quest = QuestParser::parse(bytes, true);
  check(quest.header_only && quest.locations.empty() && quest.paths.empty(),
        "header_only stops before locations");
  check(quest.quest_description_text.text == u"description",
        "header reads description");
  const Quest truncated = QuestParser::parse(
      std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + header_end),
      true);
  check(truncated.locations.empty() && truncated.paths.empty(),
        "header_only succeeds on header-only bytes");
  bool threw = false;
  try {
    (void)QuestParser::parse(
        std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + header_end),
        false);
  } catch (const QuestParseError&) {
    threw = true;
  }
  check(threw, "full parse rejects header-only bytes");
}

void expect_error(const std::vector<std::uint8_t>& bytes, bool header_only,
                  const std::string& description) {
  bool threw = false;
  try {
    (void)QuestParser::parse(bytes, header_only);
  } catch (const QuestParseError&) {
    threw = true;
  }
  check(threw, description);
}

void test_corruption() {
  Writer writer = build_quest();
  const std::vector<std::uint8_t> valid = writer.bytes;
  writer.set_i32(0, 1111111100);
  expect_error(writer.bytes, false, "unknown format version rejected");
  writer.bytes = valid;
  writer.set_i32(writer.at("changelog_lines"), -1);
  expect_error(writer.bytes, true, "negative text line count rejected");
  writer.bytes = valid;
  writer.set_i32(writer.at("parameter_count"), -1);
  expect_error(writer.bytes, true, "negative parameter count rejected");
  writer.bytes = valid;
  writer.set_i32(writer.at("view_string_count"), 1000000);
  expect_error(writer.bytes, true, "implausible view string count rejected");
  writer.bytes = valid;
  writer.set_i32(writer.at("location_count"), -1);
  expect_error(writer.bytes, true, "negative location count rejected");
  writer.bytes = valid;
  writer.set_i32(writer.at("path_count"), -1);
  expect_error(writer.bytes, true, "negative path count rejected");
  expect_error(std::vector<std::uint8_t>(valid.begin(), valid.end() - 1), false,
               "truncated path rejected");
  expect_error({}, true, "empty buffer rejected");
  bool threw = false;
  try {
    (void)QuestParser::parse(nullptr, 0, true);
  } catch (const QuestParseError&) {
    threw = true;
  }
  check(threw, "null buffer rejected");
}

} // namespace

int main() {
  test_full_parse();
  test_legacy_free_floor_version();
  test_header_only();
  test_corruption();
  return failures == 0 ? 0 : 1;
}
