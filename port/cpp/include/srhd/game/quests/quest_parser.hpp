#pragma once

#include "srhd/resources/byte_buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace srhd::game::quests {

inline constexpr std::int32_t kCurrentFormatFloor = 1111111126;
inline constexpr std::int32_t kVersionWithChangelog = 1111111127;

class QuestParseError : public std::runtime_error {
public:
  explicit QuestParseError(const std::string& message);
};

struct TextLines {
  std::u16string text;
};

struct ValuesList {
  std::int32_t count = 0;
  bool accept_listed = true;
  std::vector<std::int32_t> values;
};

struct ViewString {
  std::int32_t min_value = 0;
  std::int32_t max_value = 0;
  TextLines text;
};

struct QuestEvent {
  TextLines text;
  TextLines picture;
  TextLines sound;
  TextLines music;
};

struct Parameter {
  std::int32_t min_value = 0;
  std::int32_t max_value = 0;
  std::int32_t critical_outcome = 0;
  bool show_when_zero = false;
  bool critical_at_minimum = false;
  bool enabled = false;
  std::int32_t view_string_count = 0;
  bool is_money = false;
  TextLines name_text;
  std::vector<ViewString> view_strings;
  QuestEvent critical_event;
  TextLines initial_range;
};

struct ParameterDelta {
  std::int32_t parameter_index = 0;
  std::int32_t min_value = 0;
  std::int32_t max_value = 0;
  ValuesList value_constraint;
  ValuesList multiple_constraint;
  std::int32_t change_value = 0;
  std::uint8_t visibility_change = 0;
  bool set_value = false;
  bool change_by_percent = false;
  bool use_expression = false;
  TextLines expression_text;
  QuestEvent critical_event;
};

struct Location {
  std::int32_t days = 0;
  std::int32_t editor_x = 0;
  std::int32_t editor_y = 0;
  std::int32_t id = 0;
  std::int32_t visit_limit = 0;
  std::uint8_t location_type = 0;
  bool is_start = false;
  bool is_empty = false;
  bool is_success = false;
  bool is_failure = false;
  bool is_death = false;
  std::vector<ParameterDelta> parameter_changes;
  std::vector<QuestEvent> events;
  bool use_event_expression = false;
  TextLines event_expression;
};

struct Path {
  double priority = 0.0;
  std::int32_t days = 0;
  std::int32_t id = 0;
  std::int32_t from_location_id = 0;
  std::int32_t to_location_id = 0;
  bool always_show = false;
  std::int32_t traversal_limit = 0;
  std::int32_t display_order = 0;
  std::vector<ParameterDelta> value_constraints;
  std::vector<ParameterDelta> changes;
  TextLines condition_expression;
  TextLines caption;
  QuestEvent event;
  bool is_automatic = false;
};

struct Quest {
  std::int32_t format_version = 0;
  std::int32_t major_version = 1;
  std::int32_t minor_version = 0;
  TextLines change_log_text;
  std::uint8_t issuer_race_mask = 0;
  bool complete_on_finish = false;
  std::uint8_t target_owner_mask = 0;
  std::uint8_t player_career_mask = 0;
  std::uint8_t player_race_mask = 0;
  std::int32_t success_relation_delta = 0;
  std::int32_t editor_screen_width = 0;
  std::int32_t editor_screen_height = 0;
  std::int32_t editor_grid_width = 0;
  std::int32_t editor_grid_height = 0;
  std::int32_t default_traversal_limit = 0;
  std::int32_t difficulty = 0;
  std::vector<Parameter> parameters;
  TextLines to_star_text;
  TextLines to_planet_text;
  TextLines date_text;
  TextLines money_text;
  TextLines from_planet_text;
  TextLines from_star_text;
  TextLines ranger_text;
  std::int32_t location_count = 0;
  std::int32_t path_count = 0;
  TextLines quest_success_gov_message_text;
  TextLines quest_description_text;
  std::vector<Location> locations;
  std::vector<Path> paths;
  bool header_only = false;
};

class QuestParser {
public:
  static Quest parse(const std::uint8_t* bytes, std::size_t size,
                     bool header_only);
  static Quest parse(const std::vector<std::uint8_t>& bytes,
                     bool header_only);
  static Quest parse(srhd::resources::ByteBuffer buffer, bool header_only);
};

} // namespace srhd::game::quests
