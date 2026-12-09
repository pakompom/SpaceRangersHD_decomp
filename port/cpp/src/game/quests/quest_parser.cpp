#include "srhd/game/quests/quest_parser.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace srhd::game::quests {
namespace {

class Cursor {
public:
  explicit Cursor(srhd::resources::ByteBuffer& buffer) : buffer_(buffer) {}

  std::int32_t i32(const char* field) {
    require(4, field);
    return buffer_.get_i32();
  }

  std::uint8_t u8(const char* field) {
    require(1, field);
    return buffer_.get_byte();
  }

  std::uint16_t u16(const char* field) {
    require(2, field);
    return buffer_.get_u16();
  }

  double f64(const char* field) {
    require(8, field);
    const double value = buffer_.get_f64();
    return std::isnan(value) ? 0.0 : value;
  }

  bool boolean(const char* field) { return u8(field) != 0; }

  std::int32_t count(const char* field, std::size_t min_bytes_per_item) {
    const std::int32_t value = i32(field);
    if (value < 0) {
      throw QuestParseError(std::string("negative ") + field);
    }
    if (min_bytes_per_item != 0 &&
        static_cast<std::size_t>(value) >
            remaining() / min_bytes_per_item) {
      throw QuestParseError(std::string("implausible ") + field);
    }
    return value;
  }

  std::size_t remaining() const noexcept {
    return buffer_.size() - buffer_.position();
  }

private:
  void require(std::size_t bytes, const char* field) const {
    if (remaining() < bytes) {
      throw QuestParseError(std::string("quest truncated while reading ") +
                            field);
    }
  }

  srhd::resources::ByteBuffer& buffer_;
};

bool is_trim_unit(char16_t unit) noexcept {
  return unit == u' ' || unit == u'\t' || unit == u'\r' || unit == u'\n' ||
         unit == u'\0';
}

std::u16string trim(std::u16string_view text) {
  std::size_t begin = 0;
  std::size_t end = text.size();
  while (begin < end && is_trim_unit(text[begin])) {
    ++begin;
  }
  while (end > begin && is_trim_unit(text[end - 1])) {
    --end;
  }
  return std::u16string(text.substr(begin, end - begin));
}

TextLines read_text_lines(Cursor& cursor, const char* field) {
  const std::int32_t line_count = cursor.count(field, 4);
  std::u16string result;
  for (std::int32_t line = 0; line < line_count; ++line) {
    const std::int32_t char_count = cursor.count(field, 2);
    std::u16string current;
    for (std::int32_t index = 0; index < char_count; ++index) {
      current.push_back(static_cast<char16_t>(cursor.u16(field)));
    }
    current = trim(current);
    if (!result.empty()) {
      result += u"\r\n";
      result += current;
    } else {
      result = current;
    }
  }
  return TextLines{trim(result)};
}

QuestEvent read_event(Cursor& cursor, const char* field) {
  QuestEvent event;
  event.text = read_text_lines(cursor, field);
  event.picture = read_text_lines(cursor, field);
  event.sound = read_text_lines(cursor, field);
  event.music = read_text_lines(cursor, field);
  return event;
}

ValuesList read_values_list(Cursor& cursor, const char* field) {
  ValuesList list;
  list.count = cursor.count(field, 4);
  list.accept_listed = cursor.boolean(field);
  for (std::int32_t index = 0; index < list.count; ++index) {
    list.values.push_back(cursor.i32(field));
  }
  return list;
}

Parameter read_parameter(Cursor& cursor, const char* field) {
  Parameter parameter;
  parameter.min_value = cursor.i32(field);
  parameter.max_value = cursor.i32(field);
  parameter.critical_outcome = cursor.i32(field);
  parameter.show_when_zero = cursor.boolean(field);
  parameter.critical_at_minimum = cursor.boolean(field);
  parameter.enabled = cursor.boolean(field);
  parameter.view_string_count = cursor.count(field, 12);
  parameter.is_money = cursor.boolean(field);
  parameter.name_text = read_text_lines(cursor, field);
  for (std::int32_t index = 0; index < parameter.view_string_count; ++index) {
    ViewString view;
    view.min_value = cursor.i32(field);
    view.max_value = cursor.i32(field);
    view.text = read_text_lines(cursor, field);
    parameter.view_strings.push_back(std::move(view));
  }
  if (parameter.view_string_count <= 0) {
    parameter.view_string_count = 1;
    ViewString view;
    view.min_value = parameter.min_value;
    view.max_value = parameter.max_value;
    parameter.view_strings.push_back(std::move(view));
  }
  parameter.critical_event = read_event(cursor, field);
  parameter.initial_range = read_text_lines(cursor, field);
  return parameter;
}

void read_value_constraints(Cursor& cursor, ParameterDelta& delta,
                            const char* field) {
  delta.min_value = cursor.i32(field);
  delta.max_value = cursor.i32(field);
  delta.value_constraint = read_values_list(cursor, field);
  delta.multiple_constraint = read_values_list(cursor, field);
}

void read_change(Cursor& cursor, ParameterDelta& delta, const char* field) {
  delta.change_value = cursor.i32(field);
  delta.visibility_change = cursor.u8(field);
  const std::uint8_t change_kind = cursor.u8(field);
  delta.set_value = change_kind == 0;
  delta.change_by_percent = change_kind == 2;
  delta.use_expression = change_kind == 3;
  delta.expression_text = read_text_lines(cursor, field);
  delta.critical_event = read_event(cursor, field);
}

ParameterDelta& find_or_add_change(std::vector<ParameterDelta>& changes,
                                   std::int32_t parameter_index) {
  for (ParameterDelta& change : changes) {
    if (change.parameter_index == parameter_index) {
      return change;
    }
  }
  changes.push_back(ParameterDelta{});
  changes.back().parameter_index = parameter_index;
  return changes.back();
}

void validate_parameter_index(std::int32_t parameter_index,
                              std::size_t parameter_count) {
  if (parameter_index <= 0 ||
      static_cast<std::size_t>(parameter_index) > parameter_count + 1) {
    throw QuestParseError("parameter change index is out of range");
  }
}

Location read_location(Cursor& cursor, const char* field) {
  Location location;
  location.days = cursor.i32(field);
  location.editor_x = cursor.i32(field);
  location.editor_y = cursor.i32(field);
  location.id = cursor.i32(field);
  location.visit_limit = cursor.i32(field);
  location.location_type = cursor.u8(field);
  location.is_start = location.location_type == 1;
  location.is_empty = location.location_type == 2;
  location.is_success = location.location_type == 3;
  location.is_failure =
      location.location_type == 4 || location.location_type == 5;
  location.is_death = location.location_type == 5;
  const std::int32_t change_count = cursor.count(field, 12);
  for (std::int32_t index = 0; index < change_count; ++index) {
    const std::int32_t parameter_index = cursor.i32(field);
    ParameterDelta& change =
        find_or_add_change(location.parameter_changes, parameter_index);
    read_change(cursor, change, field);
  }
  const std::int32_t event_count = cursor.count(field, 16);
  for (std::int32_t index = 0; index < event_count; ++index) {
    location.events.push_back(read_event(cursor, field));
  }
  location.use_event_expression = cursor.boolean(field);
  location.event_expression = read_text_lines(cursor, field);
  return location;
}

Path read_path(Cursor& cursor, std::size_t parameter_count,
               const char* field) {
  Path path;
  path.priority = cursor.f64(field);
  path.days = cursor.i32(field);
  path.id = cursor.i32(field);
  path.from_location_id = cursor.i32(field);
  path.to_location_id = cursor.i32(field);
  path.always_show = cursor.boolean(field);
  path.traversal_limit = cursor.i32(field);
  path.display_order = cursor.i32(field);
  const std::int32_t constraint_count = cursor.count("path constraint count", 8);
  for (std::int32_t index = 0; index < constraint_count; ++index) {
    const std::int32_t parameter_index = cursor.i32(field);
    validate_parameter_index(parameter_index, parameter_count);
    ParameterDelta& change =
        find_or_add_change(path.value_constraints, parameter_index);
    read_value_constraints(cursor, change, field);
  }
  const std::int32_t change_count = cursor.count("path change count", 12);
  for (std::int32_t index = 0; index < change_count; ++index) {
    const std::int32_t parameter_index = cursor.i32(field);
    validate_parameter_index(parameter_index, parameter_count);
    ParameterDelta& change = find_or_add_change(path.changes, parameter_index);
    read_change(cursor, change, field);
  }
  path.condition_expression = read_text_lines(cursor, field);
  path.caption = read_text_lines(cursor, field);
  path.event = read_event(cursor, field);
  path.is_automatic = trim(path.caption.text).empty();
  return path;
}

Quest parse_quest(Cursor& cursor, bool header_only) {
  Quest quest;
  quest.format_version = cursor.i32("format version");
  if (quest.format_version < kCurrentFormatFloor) {
    throw QuestParseError("unsupported quest format version " +
                          std::to_string(quest.format_version));
  }
  if (quest.format_version >= kVersionWithChangelog) {
    quest.major_version = cursor.i32("major version");
    quest.minor_version = cursor.i32("minor version");
    quest.change_log_text = read_text_lines(cursor, "change log text");
  }
  quest.issuer_race_mask = cursor.u8("issuer race mask");
  quest.complete_on_finish = cursor.boolean("complete on finish");
  quest.target_owner_mask = cursor.u8("target owner mask");
  quest.player_career_mask = cursor.u8("player career mask");
  quest.player_race_mask = cursor.u8("player race mask");
  quest.success_relation_delta = cursor.i32("success relation delta");
  quest.editor_screen_width = cursor.i32("editor screen width");
  quest.editor_screen_height = cursor.i32("editor screen height");
  quest.editor_grid_width = cursor.i32("editor grid width");
  quest.editor_grid_height = cursor.i32("editor grid height");
  quest.default_traversal_limit = cursor.i32("default traversal limit");
  quest.difficulty = cursor.i32("difficulty");
  const std::int32_t parameter_count = cursor.count("parameter count", 12);
  for (std::int32_t index = 0; index < parameter_count; ++index) {
    quest.parameters.push_back(read_parameter(cursor, "parameter"));
  }
  quest.to_star_text = read_text_lines(cursor, "to star text");
  quest.to_planet_text = read_text_lines(cursor, "to planet text");
  quest.date_text = read_text_lines(cursor, "date text");
  quest.money_text = read_text_lines(cursor, "money text");
  quest.from_planet_text = read_text_lines(cursor, "from planet text");
  quest.from_star_text = read_text_lines(cursor, "from star text");
  quest.ranger_text = read_text_lines(cursor, "ranger text");
  quest.location_count = cursor.count("location count", 0);
  quest.path_count = cursor.count("path count", 0);
  quest.quest_success_gov_message_text =
      read_text_lines(cursor, "quest success government message text");
  quest.quest_description_text =
      read_text_lines(cursor, "quest description text");
  quest.header_only = header_only;
  if (header_only) {
    return quest;
  }
  for (std::int32_t index = 0; index < quest.location_count; ++index) {
    quest.locations.push_back(read_location(cursor, "location"));
  }
  for (std::int32_t index = 0; index < quest.path_count; ++index) {
    quest.paths.push_back(
        read_path(cursor, quest.parameters.size(), "path"));
  }
  return quest;
}

} // namespace

QuestParseError::QuestParseError(const std::string& message)
    : std::runtime_error(message) {}

Quest QuestParser::parse(const std::uint8_t* bytes, std::size_t size,
                         bool header_only) {
  if (size != 0 && bytes == nullptr) {
    throw QuestParseError("quest buffer is null");
  }
  srhd::resources::ByteBuffer buffer(bytes, size);
  Cursor cursor(buffer);
  return parse_quest(cursor, header_only);
}

Quest QuestParser::parse(const std::vector<std::uint8_t>& bytes,
                         bool header_only) {
  return parse(bytes.data(), bytes.size(), header_only);
}

Quest QuestParser::parse(srhd::resources::ByteBuffer buffer,
                         bool header_only) {
  Cursor cursor(buffer);
  return parse_quest(cursor, header_only);
}

} // namespace srhd::game::quests
