#include "srhd/game/quests/calc_parse.hpp"

#include "srhd/core/rng.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <limits>
#include <utility>

namespace srhd::game::quests {
namespace {

constexpr int kSaturationLimit = 2000000000;

constexpr char16_t kSpaceCleanupOperators[] = u"%fg#$|&ecbh*+/-()><=[]{}";
constexpr char16_t kScalarAllowed[] =
    u"^+-*/#%$cbefg=><&|0123456789,() ";
constexpr char16_t kDroppedLetters[] = {u'd', u'm', u'o', u't',
                                        u'i', u'a', u'n'};

u16string replace_all(const u16string& text, u16string_view search,
                      u16string_view replacement) {
  if (search.empty()) {
    return text;
  }
  u16string output;
  output.reserve(text.size());
  std::size_t position = 0;
  while (position < text.size()) {
    const std::size_t found = text.find(search, position);
    if (found == u16string::npos) {
      output.append(text, position, u16string::npos);
      break;
    }
    output.append(text, position, found - position);
    output.append(replacement.data(), replacement.size());
    position = found + search.size();
  }
  return output;
}

void replace_all_in_place(u16string& text, u16string_view search,
                          u16string_view replacement) {
  text = replace_all(text, search, replacement);
}

bool contains_char(u16string_view text, char16_t value) {
  return text.find(value) != u16string_view::npos;
}

bool is_space(char16_t value) {
  return value == u' ' || value == u'\t' || value == u'\r' ||
         value == u'\n' || value == u'\0';
}

u16string trim(const u16string& text) {
  std::size_t first = 0;
  while (first < text.size() && is_space(text[first])) {
    ++first;
  }
  std::size_t last = text.size();
  while (last > first && is_space(text[last - 1])) {
    --last;
  }
  return text.substr(first, last - first);
}

u16string ascii_lower(const u16string& text) {
  u16string result = text;
  for (char16_t& value : result) {
    if (value >= u'A' && value <= u'Z') {
      value = static_cast<char16_t>(value - u'A' + u'a');
    }
  }
  return result;
}

u16string int_to_text(std::int64_t value) {
  const std::string decimal = std::to_string(value);
  u16string result;
  result.reserve(decimal.size());
  for (char digit : decimal) {
    result.push_back(static_cast<char16_t>(digit));
  }
  return result;
}

bool is_digit(char16_t value) { return value >= u'0' && value <= u'9'; }

std::int32_t parse_int_w(u16string_view text) {
  std::uint32_t value = 0;
  for (char16_t c : text) {
    if (is_digit(c)) {
      value = value * 10u + static_cast<std::uint32_t>(c - u'0');
    }
  }
  return static_cast<std::int32_t>(value);
}

std::int32_t parse_signed_int_w(u16string_view text) {
  std::uint32_t value = 0;
  bool negative = false;
  for (char16_t c : text) {
    if (is_digit(c)) {
      value = value * 10u + static_cast<std::uint32_t>(c - u'0');
    } else if (c == u'-' && value == 0) {
      negative = true;
    }
  }
  const std::int64_t signed_value = static_cast<std::int64_t>(value);
  return static_cast<std::int32_t>(negative ? -signed_value : signed_value);
}

float parse_decimal_single_w(u16string_view text) {
  if (text.empty()) {
    return 0.0f;
  }
  float value = 0.0f;
  std::size_t i = 0;
  for (; i < text.size(); ++i) {
    const char16_t c = text[i];
    if (is_digit(c)) {
      value = value * 10.0f + static_cast<float>(c - u'0');
    } else if (c == u'.' || c == u',') {
      break;
    }
  }
  ++i;
  float divisor = 10.0f;
  for (; i < text.size(); ++i) {
    const char16_t c = text[i];
    if (is_digit(c)) {
      value = static_cast<float>(c - u'0') / divisor + value;
      divisor *= 10.0f;
    }
  }
  for (char16_t c : text) {
    if (c == u'-') {
      value = -value;
      break;
    }
  }
  return value;
}

double round_half_even(double value) {
  const double lower = std::floor(value);
  const double fraction = value - lower;
  if (fraction > 0.5) {
    return lower + 1.0;
  }
  if (fraction == 0.5) {
    const auto integral = static_cast<std::int64_t>(lower);
    if (integral % 2 != 0) {
      return lower + 1.0;
    }
  }
  return lower;
}

int saturate_int(std::int64_t value) {
  if (value > kSaturationLimit) {
    return kSaturationLimit;
  }
  if (value < -kSaturationLimit) {
    return -kSaturationLimit;
  }
  return static_cast<int>(value);
}

int sign_of(double value) { return (value > 0.0) - (value < 0.0); }

struct Range {
  std::vector<std::pair<std::int64_t, std::int64_t>> intervals;
};

enum class ValueKind { kRange, kFloat, kInteger };

struct CalcValue {
  ValueKind kind = ValueKind::kInteger;
  double float_value = 0.0;
  int int_value = 0;
  Range range;

  void reset() { *this = CalcValue{}; }

  double as_extended(RangeRandom& rng) const;
  int as_integer(RangeRandom& rng) const;
};

void add_range(Range& range, std::int64_t minimum, std::int64_t maximum) {
  if (minimum > maximum) {
    std::swap(minimum, maximum);
  }
  range.intervals.emplace_back(minimum, maximum);
}

void add_value(Range& range, double value) {
  const auto truncated = static_cast<std::int64_t>(std::trunc(value));
  add_range(range, truncated, truncated);
}

void append_range(Range& target, const Range& source) {
  for (const auto& interval : source.intervals) {
    target.intervals.push_back(interval);
  }
}

Range parse_range_text(const u16string& text) {
  Range range;
  if (text == u";") {
    return range;
  }
  const u16string normalized = replace_all(text, u"..", u"h");
  u16string number;
  std::int64_t minimum = 200000000;
  std::int64_t maximum = -200000000;
  for (char16_t c : normalized) {
    if (is_digit(c) || c == u'-') {
      number.push_back(c);
    } else if (c == u'h' || c == u';' || c == u']') {
      const std::int32_t value = parse_signed_int_w(number);
      if (value < minimum) {
        minimum = value;
      }
      if (value > maximum) {
        maximum = value;
      }
      number.clear();
      if (c == u';' || c == u']') {
        add_range(range, minimum, maximum);
        minimum = 200000000;
        maximum = -200000000;
      }
    }
  }
  return range;
}

u16string range_to_text(const Range& range) {
  u16string result = u"[";
  for (std::size_t i = 0; i < range.intervals.size(); ++i) {
    const auto [start, end] = range.intervals[i];
    if (start == end) {
      result += int_to_text(start);
    } else {
      result += int_to_text(start) + u"h" + int_to_text(end);
    }
    result += (i + 1 == range.intervals.size()) ? u"]" : u";";
  }
  return result;
}

int sample_range(const Range& range, RangeRandom& rng) {
  if (range.intervals.empty()) {
    return 0;
  }
  std::int64_t total = 0;
  std::vector<std::pair<std::int64_t, std::int64_t>> windows;
  windows.reserve(range.intervals.size());
  for (const auto& [start, end] : range.intervals) {
    const std::int64_t begin = total;
    total += end - start + 1;
    windows.emplace_back(begin, total - 1);
  }
  if (total <= 0) {
    return 0;
  }
  const std::int64_t upper = std::min<std::int64_t>(
      total - 1, static_cast<std::int64_t>(std::numeric_limits<int>::max()));
  const int pick = rng.next_int(0, static_cast<int>(upper));
  for (std::size_t i = 0; i < range.intervals.size(); ++i) {
    if (pick >= windows[i].first && pick <= windows[i].second) {
      const auto [start, end] = range.intervals[i];
      return rng.next_int(static_cast<int>(start), static_cast<int>(end));
    }
  }
  return 0;
}

double CalcValue::as_extended(RangeRandom& rng) const {
  if (kind == ValueKind::kRange) {
    return static_cast<double>(sample_range(range, rng));
  }
  if (kind == ValueKind::kFloat) {
    return float_value;
  }
  return static_cast<double>(int_value);
}

int CalcValue::as_integer(RangeRandom& rng) const {
  if (kind == ValueKind::kRange) {
    return sample_range(range, rng);
  }
  if (kind == ValueKind::kFloat) {
    if (float_value < -kSaturationLimit) {
      return -kSaturationLimit;
    }
    if (float_value > kSaturationLimit) {
      return kSaturationLimit;
    }
    return static_cast<int>(round_half_even(float_value + 1e-11));
  }
  return int_value;
}

bool has_numeric_chars(u16string_view text) {
  for (char16_t c : text) {
    if (!is_digit(c) && c != u',' && c != u'E') {
      return false;
    }
  }
  return true;
}

bool has_integer_chars(u16string_view text) {
  for (char16_t c : text) {
    if (!is_digit(c) && c != u'E') {
      return false;
    }
  }
  return true;
}

bool try_load_from_text(const u16string& original, CalcValue& out) {
  u16string text = original;
  if (text.empty()) {
    text = u"0";
  }
  if (has_numeric_chars(text)) {
    if (has_integer_chars(text)) {
      out.kind = ValueKind::kInteger;
      out.int_value = parse_int_w(text);
      out.float_value = 0.0;
      out.range = Range{};
    } else {
      out.kind = ValueKind::kFloat;
      out.float_value = static_cast<double>(parse_decimal_single_w(text));
      out.int_value = 0;
      out.range = Range{};
    }
    return true;
  }
  if (text.size() > 1 && text.front() == u'[' && text.back() == u']') {
    for (char16_t c : text) {
      if (!is_digit(c) && c != u'[' && c != u']' && c != u'h' && c != u';' &&
          c != u'-') {
        return false;
      }
    }
    out.kind = ValueKind::kRange;
    out.range = parse_range_text(text);
    out.float_value = 0.0;
    out.int_value = 0;
    return true;
  }
  return false;
}

u16string collapse_operator_run(const u16string& text) {
  int minus_count = 0;
  int plus_count = 0;
  for (char16_t c : text) {
    if (c == u'-') {
      ++minus_count;
    }
    if (c == u'+') {
      ++plus_count;
    }
  }
  u16string operators;
  for (char16_t c : text) {
    if (c != u'-' && c != u'+') {
      operators.push_back(c);
    }
  }
  if (minus_count % 2 == 1) {
    operators.push_back(u'-');
  } else if (plus_count > 0 || minus_count > 0) {
    operators.push_back(u'+');
  }
  if (operators.empty()) {
    return u16string();
  }
  int best_rank = 0;
  std::size_t best_index = 0;
  for (std::size_t i = operators.size(); i-- > 0;) {
    const int rank = get_operator_rank(operators[i]);
    if (rank >= best_rank) {
      best_rank = rank;
      best_index = i;
    }
  }
  return u16string(1, operators[best_index]);
}

u16string normalize_scalar_fragment(const u16string& text) {
  u16string current;
  for (char16_t c : text) {
    if (contains_char(kScalarAllowed, c)) {
      current.push_back(c);
    }
  }
  for (int outer = 0; outer < 64; ++outer) {
    const u16string previous = current;
    for (int inner = 0; inner < 64; ++inner) {
      const u16string candidate = current;
      replace_all_in_place(current, u")(", u")*(");
      replace_all_in_place(current, u".", u",");
      replace_all_in_place(current, u",,", u",");
      replace_all_in_place(current, u"(,", u"(0,");
      replace_all_in_place(current, u"),", u")*0,");
      for (char16_t digit = u'0'; digit <= u'9'; ++digit) {
        replace_all_in_place(current, u16string() + u")" + digit,
                             u16string() + u")*" + digit);
      }
      replace_all_in_place(current, u",(", u",*(");
      for (char16_t digit = u'0'; digit <= u'9'; ++digit) {
        replace_all_in_place(current, u16string() + digit + u"(",
                             u16string() + digit + u"*(");
      }
      if (current == candidate) {
        break;
      }
    }

    u16string collapsed;
    collapsed.reserve(current.size());
    std::size_t index = 0;
    while (index < current.size()) {
      const int rank = get_operator_rank(current[index]);
      std::size_t end = index;
      if (rank > 0) {
        while (end < current.size() && get_operator_rank(current[end]) > 0) {
          ++end;
        }
        collapsed += collapse_operator_run(current.substr(index, end - index));
      } else {
        while (end < current.size() && get_operator_rank(current[end]) < 0) {
          ++end;
        }
        collapsed.append(current, index, end - index);
      }
      index = end;
    }
    current = collapsed;

    for (int cleanup = 0; cleanup < 64; ++cleanup) {
      const u16string candidate = current;
      for (u16string_view pair : {u"(+", u"(*", u"(/", u"(&", u"(|", u"(#",
                                  u"($", u"(%", u"(c", u"(b", u"(e", u"(f",
                                  u"(g", u"(<", u"(>", u"(="}) {
        replace_all_in_place(current, pair, u"(");
      }
      for (u16string_view pair : {u"-)", u"+)", u"*)", u"/)", u"&)", u"%)",
                                  u"|)", u"$)", u"#)", u"c)", u"b)", u"e)",
                                  u"f)", u"g)", u">)", u"<)", u"=)"}) {
        replace_all_in_place(current, pair, u")");
      }
      replace_all_in_place(current, u")(", u")*(");
      if (current == candidate) {
        break;
      }
    }
    if (current == previous) {
      break;
    }
  }
  return current;
}

u16string normalize_parameter_reference(const u16string& text,
                                        CalcParseFlags& flags) {
  u16string digits;
  for (char16_t c : text) {
    if (digits.size() > 2) {
      break;
    }
    if (is_digit(c)) {
      digits.push_back(c);
    }
  }
  const std::int32_t value = parse_int_w(u16string() + u'0' + digits);
  if (value > 0) {
    return u"[p" + int_to_text(value) + u"]";
  }
  flags.invalid_parameter_reference = true;
  flags.has_error = true;
  return u"[err]";
}

u16string normalize_range_literal(const u16string& text,
                                  CalcParseFlags& flags) {
  u16string clean;
  for (char16_t c : text) {
    if (c == u'[' || c == u']') {
      continue;
    }
    if (!is_digit(c) && c != u'-' && c != u'h' && c != u';') {
      flags.invalid_range_literal = true;
      flags.has_error = true;
      return u"[err]";
    }
    clean.push_back(c);
  }
  u16string current = u";" + clean + u";";
  for (int pass = 0; pass < 64; ++pass) {
    const u16string candidate = current;
    replace_all_in_place(current, u"--", u"");
    replace_all_in_place(current, u";;", u";");
    replace_all_in_place(current, u"h;", u";");
    replace_all_in_place(current, u";h", u";");
    replace_all_in_place(current, u"-;", u";");
    replace_all_in_place(current, u"-h", u"h");
    replace_all_in_place(current, u"hh", u"h");
    if (current == candidate) {
      break;
    }
  }
  if (current != u";" && !current.empty()) {
    current.front() = u'[';
    current.back() = u']';
    const Range range = parse_range_text(current);
    if (!range.intervals.empty()) {
      return range_to_text(range);
    }
  }
  flags.invalid_range_literal = true;
  flags.has_error = true;
  return u"[err]";
}

u16string normalize_bracket_fragment(const u16string& text,
                                     CalcParseFlags& flags) {
  if (text.find(u'p') != u16string::npos) {
    return normalize_parameter_reference(text, flags);
  }
  return normalize_range_literal(text, flags);
}

u16string normalize_fragments(const u16string& text, CalcParseFlags& flags) {
  u16string output;
  u16string fragment;
  bool outside = true;
  std::size_t index = 0;
  const std::size_t count = text.size();
  while (index <= count) {
    if (outside) {
      if (index == count) {
        output += normalize_scalar_fragment(fragment);
        fragment.clear();
        break;
      }
      if (text[index] == u'[') {
        output += normalize_scalar_fragment(fragment);
        fragment = u"[";
        outside = false;
        ++index;
        continue;
      }
      fragment.push_back(text[index]);
      ++index;
      continue;
    }
    if (index >= count || text[index] == u']') {
      output += normalize_bracket_fragment(fragment + u"]", flags);
      fragment.clear();
      outside = true;
    } else {
      fragment.push_back(text[index]);
    }
    ++index;
  }
  return output;
}

u16string insert_implicit_multiplication(const u16string& text) {
  u16string current = text;
  for (int pass = 0; pass < 64; ++pass) {
    const u16string candidate = current;
    replace_all_in_place(current, u"-,", u"-0,");
    replace_all_in_place(current, u")[", u")*[");
    replace_all_in_place(current, u"](", u"]*(");
    replace_all_in_place(current, u")(", u")*(");
    replace_all_in_place(current, u"][", u"]*[");
    replace_all_in_place(current, u"],", u"]*0,");
    for (char16_t digit = u'0'; digit <= u'9'; ++digit) {
      replace_all_in_place(current, u16string() + u']' + digit,
                           u16string() + u"]*" + digit);
    }
    replace_all_in_place(current, u",[", u",*[");
    for (char16_t digit = u'0'; digit <= u'9'; ++digit) {
      replace_all_in_place(current, u16string() + digit + u'[',
                           u16string() + digit + u"*[");
    }
    if (current == candidate) {
      break;
    }
  }
  return current;
}

u16string clamp_numeric_literals(const u16string& text, CalcParseFlags& flags) {
  u16string output;
  u16string digits;
  for (char16_t c : text) {
    if (is_digit(c) || c == u',') {
      digits.push_back(c);
      continue;
    }
    if (!digits.empty()) {
      u16string test = digits;
      std::replace(test.begin(), test.end(), u',', u'.');
      const std::string decimal(test.begin(), test.end());
      double value = 0.0;
      std::size_t consumed = 0;
      try {
        value = std::stod(decimal, &consumed);
      } catch (const std::exception&) {
        flags.invalid_numeric_literal = true;
        flags.has_error = true;
        return text;
      }
      if (consumed != decimal.size()) {
        flags.invalid_numeric_literal = true;
        flags.has_error = true;
        return text;
      }
      if (value > 999999999.0) {
        digits = u"999999999";
      } else if (value > 0.0 && value < 0.0001) {
        digits = u"0.0001";
      }
      output += digits;
      digits.clear();
    }
    output.push_back(c);
  }
  return output;
}

bool has_balanced_parentheses_in_slice(const u16string& text, std::size_t first,
                                       std::size_t last) {
  int depth = 0;
  if (text.empty() || first > last) {
    return true;
  }
  last = std::min(last, text.size() - 1);
  for (std::size_t i = first; i <= last; ++i) {
    if (text[i] == u'(') {
      ++depth;
    }
    if (text[i] == u')') {
      --depth;
    }
    if (depth < 0) {
      return false;
    }
  }
  return depth == 0;
}

bool has_balanced_parentheses(const u16string& text) {
  return has_balanced_parentheses_in_slice(
      text, 0, text.empty() ? 0 : text.size() - 1);
}

int find_top_level_operator(const u16string& text) {
  int best_rank = 0;
  int best_index = -1;
  int parenthesis_depth = 0;
  int bracket_depth = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char16_t c = text[i];
    if (c == u'(') {
      ++parenthesis_depth;
    }
    if (c == u'[') {
      ++bracket_depth;
    }
    if (c == u')') {
      --parenthesis_depth;
    }
    if (c == u']') {
      --bracket_depth;
    }
    if (parenthesis_depth != 0 || bracket_depth != 0) {
      continue;
    }
    const int rank = get_operator_rank(c);
    if (best_rank <= rank) {
      best_rank = rank;
      best_index = static_cast<int>(i);
    }
  }
  return best_index;
}

bool range_contains(const Range& range, double value) {
  const auto rounded = static_cast<std::int64_t>(round_half_even(value));
  for (const auto& [start, end] : range.intervals) {
    if (start <= rounded && rounded <= end) {
      return true;
    }
  }
  return false;
}

void apply_operator(char16_t op, const CalcValue& left, const CalcValue& right,
                    CalcValue& out, RangeRandom& rng) {
  const bool left_float = left.kind == ValueKind::kFloat;
  const bool right_float = right.kind == ValueKind::kFloat;
  const bool left_range = left.kind == ValueKind::kRange;
  const bool right_range = right.kind == ValueKind::kRange;

  if (op == u'^') {
    out.reset();
    if (left_float && right_float) {
      const double base = left.float_value;
      out.kind = ValueKind::kFloat;
      out.float_value = sign_of(base) * std::pow(std::fabs(base), right.float_value);
    } else if (left_float) {
      const double base = left.float_value;
      out.kind = ValueKind::kFloat;
      out.float_value = sign_of(base) * std::pow(std::fabs(base), right.int_value);
    } else if (right_float) {
      const double base = static_cast<double>(left.int_value);
      out.kind = ValueKind::kFloat;
      out.float_value = sign_of(base) * std::pow(std::fabs(base), right.float_value);
    } else {
      const double base = static_cast<double>(left.int_value);
      const double magnitude = std::pow(std::fabs(base), right.int_value);
      out.kind = ValueKind::kInteger;
      if (magnitude > kSaturationLimit) {
        out.int_value = sign_of(base) * kSaturationLimit;
      } else {
        out.int_value = static_cast<int>(
            static_cast<std::int64_t>(round_half_even(magnitude)) *
            sign_of(base));
      }
    }
    return;
  }
  if (op == u'+' || op == u'-' || op == u'*') {
    out.reset();
    if (left_float || right_float) {
      const double a = left.as_extended(rng);
      const double b = right.as_extended(rng);
      if (op == u'+') {
        out.float_value = a + b;
      } else if (op == u'-') {
        out.float_value = a - b;
      } else {
        out.float_value = a * b;
      }
      out.kind = ValueKind::kFloat;
    } else {
      const std::int64_t a = left.as_integer(rng);
      const std::int64_t b = right.as_integer(rng);
      std::int64_t value = 0;
      if (op == u'+') {
        value = a + b;
      } else if (op == u'-') {
        value = a - b;
      } else {
        value = a * b;
      }
      out.kind = ValueKind::kInteger;
      out.int_value = saturate_int(value);
    }
    return;
  }
  if (op == u'%') {
    out.reset();
    out.kind = ValueKind::kFloat;
    out.float_value = left.as_extended(rng) * (1.0 + right.as_extended(rng) * 0.01);
    return;
  }
  if (op == u'/') {
    out.reset();
    if (!left_float && !right_float) {
      const std::int64_t a = left.as_integer(rng);
      const std::int64_t b = right.as_integer(rng);
      if (b == 0) {
        out.kind = ValueKind::kInteger;
        out.int_value = a < 0 ? -kSaturationLimit : kSaturationLimit;
      } else if (a % b == 0) {
        out.kind = ValueKind::kInteger;
        out.int_value = static_cast<int>(a / b);
      } else {
        out.kind = ValueKind::kFloat;
        out.float_value = static_cast<double>(a) / static_cast<double>(b);
      }
    } else {
      const double a = left.as_extended(rng);
      const double b = right.as_extended(rng);
      if (b == 0.0) {
        out.float_value = a < 0.0 ? -kSaturationLimit : kSaturationLimit;
      } else {
        out.kind = ValueKind::kFloat;
        out.float_value = a / b;
      }
    }
    return;
  }
  if (op == u'f') {
    out.reset();
    out.kind = ValueKind::kInteger;
    if (!left_float && !right_float) {
      const std::int64_t a = left.as_integer(rng);
      const std::int64_t b = right.as_integer(rng);
      out.int_value = b == 0 ? (a < 0 ? -kSaturationLimit : kSaturationLimit)
                             : static_cast<int>(a / b);
    } else {
      const double a = left.as_extended(rng);
      const double b = right.as_extended(rng);
      if (b == 0.0) {
        out.float_value = a < 0.0 ? -kSaturationLimit : kSaturationLimit;
      } else {
        out.int_value = static_cast<int>(std::trunc(a / b));
      }
    }
    return;
  }
  if (op == u'g') {
    out.reset();
    if (!left_float && !right_float) {
      const std::int64_t a = left.as_integer(rng);
      const std::int64_t b = right.as_integer(rng);
      out.kind = ValueKind::kInteger;
      if (b == 0) {
        out.int_value = a < 0 ? -kSaturationLimit : kSaturationLimit;
      } else {
        out.int_value = static_cast<int>((a < 0 ? -1 : 1) *
                                         (std::llabs(a) % std::llabs(b)));
      }
    } else {
      double a = left.as_extended(rng);
      double b = std::trunc(right.as_extended(rng));
      if (b == 0.0) {
        out.float_value = a < 0.0 ? -kSaturationLimit : kSaturationLimit;
      } else {
        const bool negative = a < 0.0;
        if (b < 0.0) {
          b = -b;
        }
        if (negative) {
          a = -a;
        }
        const double remainder = std::trunc(a - std::trunc(a / b) * b);
        out.kind = ValueKind::kFloat;
        out.float_value = negative ? -remainder : remainder;
      }
    }
    return;
  }
  if (op == u'$') {
    out.reset();
    out.kind = ValueKind::kRange;
    std::int64_t minimum = 0;
    std::int64_t maximum = 0;
    if (left_float) {
      minimum = static_cast<std::int64_t>(round_half_even(left.float_value));
    } else if (left_range) {
      minimum = left.range.intervals.empty()
                    ? 0
                    : left.range.intervals.front().first;
      for (const auto& [start, end] : left.range.intervals) {
        (void)end;
        if (start < minimum) {
          minimum = start;
        }
      }
    } else {
      minimum = left.int_value;
    }
    if (right_float) {
      maximum = static_cast<std::int64_t>(round_half_even(right.float_value));
    } else if (right_range) {
      maximum = right.range.intervals.empty()
                    ? 0
                    : right.range.intervals.front().second;
      for (const auto& [start, end] : right.range.intervals) {
        (void)start;
        if (end > maximum) {
          maximum = end;
        }
      }
    } else {
      maximum = right.int_value;
    }
    add_range(out.range, minimum, maximum);
    return;
  }
  if (op == u'#') {
    out.reset();
    out.kind = ValueKind::kInteger;
    if (!left_range && !right_range) {
      out.int_value = left.as_extended(rng) == right.as_extended(rng) ? 1 : 0;
    } else if (left_range && !right_range) {
      out.int_value = range_contains(left.range, right.as_extended(rng)) ? 1 : 0;
    } else if (!left_range && right_range) {
      out.int_value = range_contains(right.range, left.as_extended(rng)) ? 1 : 0;
    } else {
      out.int_value = range_contains(right.range, left.as_integer(rng)) ? 1 : 0;
    }
    return;
  }
  if (op == u'<' || op == u'>' || op == u'c' || op == u'b' || op == u'e' ||
      op == u'=') {
    out.reset();
    out.kind = ValueKind::kInteger;
    const double a = left.as_extended(rng);
    const double b = right.as_extended(rng);
    bool result = false;
    if (op == u'<') {
      result = a < b;
    } else if (op == u'>') {
      result = a > b;
    } else if (op == u'c') {
      result = a >= b;
    } else if (op == u'b') {
      result = a <= b;
    } else if (op == u'e') {
      result = a != b;
    } else {
      result = a == b;
    }
    out.int_value = result ? 1 : 0;
    return;
  }
  if (op == u'&' || op == u'|') {
    out.reset();
    if (!left_range && !right_range) {
      const double a = left.as_extended(rng);
      const double b = right.as_extended(rng);
      out.kind = ValueKind::kInteger;
      out.int_value = (op == u'&' ? (a != 0.0 && b != 0.0)
                                  : (a != 0.0 || b != 0.0))
                          ? 1
                          : 0;
    } else if (left_range && right_range) {
      out.kind = ValueKind::kRange;
      out.range = left.range;
      append_range(out.range, right.range);
    } else if (right_range) {
      out.kind = ValueKind::kRange;
      out.range = right.range;
      if (left.kind == ValueKind::kInteger) {
        add_range(out.range, left.int_value, left.int_value);
      } else {
        add_value(out.range, left.float_value);
      }
    } else {
      out.kind = ValueKind::kRange;
      out.range = left.range;
      if (right.kind == ValueKind::kInteger) {
        add_range(out.range, right.int_value, right.int_value);
      } else {
        add_value(out.range, right.float_value);
      }
    }
  }
}

struct EvalContext {
  RangeRandom& rng;
  bool& evaluation_error;
  CalcParseFlags& flags;
};

CalcValue evaluate_expression(const u16string& text, EvalContext& context) {
  if (context.evaluation_error) {
    return CalcValue{};
  }
  CalcValue value;
  if (try_load_from_text(text, value)) {
    return value;
  }
  const std::size_t count = text.size();
  if (count >= 2 && text.front() == u'(' && text.back() == u')' &&
      has_balanced_parentheses_in_slice(text, 1, count - 2)) {
    const u16string inner = text.substr(1, count - 2);
    if (inner.empty()) {
      context.flags.has_error = true;
      return CalcValue{};
    }
    return evaluate_expression(inner, context);
  }
  const int index = find_top_level_operator(text);
  if (index < 0) {
    context.evaluation_error = true;
    return CalcValue{};
  }
  const auto position = static_cast<std::size_t>(index);
  const u16string left_text = text.substr(0, position);
  const u16string right_text = text.substr(position + 1);
  const CalcValue right = evaluate_expression(right_text, context);
  if (context.evaluation_error) {
    return CalcValue{};
  }
  const CalcValue left = evaluate_expression(left_text, context);
  if (context.evaluation_error) {
    return CalcValue{};
  }
  CalcValue result;
  apply_operator(text[position], left, right, result, context.rng);
  if (result.kind == ValueKind::kFloat && !std::isfinite(result.float_value)) {
    context.evaluation_error = true;
    context.flags.has_error = true;
    return CalcValue{};
  }
  return result;
}

} // namespace

int get_operator_rank(char16_t token) noexcept {
  switch (token) {
  case u'^':
  case u'/':
  case u'f':
  case u'g':
    return 1;
  case u'*':
  case u'%':
    return 2;
  case u'-':
    return 3;
  case u'+':
    return 4;
  case u'$':
    return 5;
  case u'#':
    return 6;
  case u'c':
  case u'b':
  case u'e':
  case u'>':
  case u'<':
  case u'=':
    return 7;
  case u'&':
    return 8;
  case u'|':
    return 9;
  default:
    return -1;
  }
}

u16string normalize_tokens(const u16string& text) {
  u16string current = ascii_lower(trim(text));
  for (int pass = 0; pass < 64; ++pass) {
    const u16string previous = current;
    replace_all_in_place(current, u"pct", u"%");
    replace_all_in_place(current, u"div", u"f");
    replace_all_in_place(current, u"mod", u"g");
    replace_all_in_place(current, u"in", u"#");
    replace_all_in_place(current, u"to", u"$");
    replace_all_in_place(current, u"or", u"|");
    replace_all_in_place(current, u"and", u"&");
    replace_all_in_place(current, u"<>", u"e");
    replace_all_in_place(current, u">=", u"c");
    replace_all_in_place(current, u"<=", u"b");
    replace_all_in_place(current, u"..", u"h");
    replace_all_in_place(current, u".", u",");
    replace_all_in_place(current, u"  ", u" ");
    for (char16_t letter : kDroppedLetters) {
      replace_all_in_place(current, u16string(1, letter), u"");
    }
    if (current == previous) {
      break;
    }
  }
  for (int pass = 0; pass < 64; ++pass) {
    const u16string previous = current;
    u16string cleaned;
    cleaned.reserve(current.size());
    for (std::size_t i = 0; i < current.size(); ++i) {
      if (current[i] == u' ') {
        const char16_t before = i > 0 ? current[i - 1] : u' ';
        const char16_t after = i + 1 < current.size() ? current[i + 1] : u' ';
        if (contains_char(kSpaceCleanupOperators, before) ||
            contains_char(kSpaceCleanupOperators, after)) {
          continue;
        }
      }
      cleaned.push_back(current[i]);
    }
    current = cleaned;
    if (current == previous) {
      break;
    }
  }
  return u"(" + current + u")";
}

int SeededRangeRandom::next_int(int low, int high) {
  return core::random_int_range(low, high, seed_);
}

CalcParse::CalcParse(std::uint32_t seed)
    : owned_rng_(std::make_unique<SeededRangeRandom>(seed)),
      rng_(owned_rng_.get()) {}

void CalcParse::reset() noexcept {
  source_text_.clear();
  expression_.clear();
  result_value_ = 0;
  flags_ = CalcParseFlags{};
  evaluation_error_ = false;
}

void CalcParse::prepare(u16string source, int default_index) {
  reset();
  source_text_ = std::move(source);
  u16string text = normalize_tokens(source_text_);
  text = normalize_fragments(text, flags_);
  text = insert_implicit_multiplication(text);
  text = clamp_numeric_literals(text, flags_);
  flags_.unbalanced_parentheses = !has_balanced_parentheses(text);
  if (flags_.unbalanced_parentheses) {
    flags_.has_error = true;
  }

  u16string candidate = text;
  if (candidate.size() >= 2 && candidate.front() == u'(' &&
      candidate.back() == u')' &&
      has_balanced_parentheses_in_slice(candidate, 1, candidate.size() - 2)) {
    candidate = candidate.substr(1, candidate.size() - 2);
  }
  const u16string default_reference =
      u"[p" + int_to_text(default_index) + u"]";
  if (candidate.empty() || candidate == u"()" || candidate == default_reference) {
    flags_.uses_default_parameter = true;
    text = default_reference;
  }
  expression_ = std::move(text);
}

int CalcParse::evaluate(const std::vector<int>& values) {
  result_value_ = 0;
  if (flags_.has_error || evaluation_error_) {
    return 0;
  }
  u16string text = expression_;
  for (std::size_t i = 0; i < values.size(); ++i) {
    const u16string reference = u"[p" + int_to_text(i + 1) + u"]";
    const u16string replacement =
        values[i] < 0 ? u"(0" + int_to_text(values[i]) + u")"
                      : int_to_text(values[i]);
    replace_all_in_place(text, reference, replacement);
  }
  EvalContext context{*rng_, evaluation_error_, flags_};
  const CalcValue value = evaluate_expression(u"(" + text + u")", context);
  if (!evaluation_error_) {
    result_value_ = value.as_integer(*rng_);
  }
  if (evaluation_error_) {
    flags_.has_error = true;
  }
  return result_value_;
}

int CalcParse::evaluate_checked(const std::vector<int>& values) {
  if (flags_.has_error || evaluation_error_) {
    throw CalcParseError();
  }
  const int value = evaluate(values);
  if (flags_.has_error || evaluation_error_) {
    throw CalcParseError();
  }
  return value;
}

} // namespace srhd::game::quests
