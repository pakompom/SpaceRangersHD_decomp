#pragma once

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace srhd::game::quests {

using u16string = std::u16string;
using u16string_view = std::u16string_view;

u16string normalize_tokens(const u16string& text);

int get_operator_rank(char16_t token) noexcept;

class RangeRandom {
public:
  virtual ~RangeRandom() = default;
  virtual int next_int(int low, int high) = 0;
};

class SeededRangeRandom : public RangeRandom {
public:
  explicit SeededRangeRandom(std::uint32_t seed) noexcept : seed_(seed) {}

  int next_int(int low, int high) override;

  std::uint32_t seed() const noexcept { return seed_; }

private:
  std::uint32_t seed_;
};

struct CalcParseFlags {
  bool has_error = false;
  bool invalid_parameter_reference = false;
  bool invalid_range_literal = false;
  bool invalid_numeric_literal = false;
  bool unbalanced_parentheses = false;
  bool uses_default_parameter = false;
};

class CalcParseError : public std::runtime_error {
public:
  CalcParseError() : std::runtime_error("invalid quest expression") {}
};

class CalcParse {
public:
  explicit CalcParse(RangeRandom& rng) noexcept : rng_(&rng) {}
  explicit CalcParse(std::uint32_t seed = 1);

  CalcParse(const CalcParse&) = delete;
  CalcParse& operator=(const CalcParse&) = delete;
  CalcParse(CalcParse&&) = delete;
  CalcParse& operator=(CalcParse&&) = delete;

  static u16string normalize_tokens(const u16string& text) {
    return srhd::game::quests::normalize_tokens(text);
  }

  void prepare(u16string source, int default_index);

  int evaluate(const std::vector<int>& values);

  int evaluate_checked(const std::vector<int>& values);

  void reset() noexcept;

  const u16string& expression() const noexcept { return expression_; }
  const u16string& source_text() const noexcept { return source_text_; }
  const CalcParseFlags& flags() const noexcept { return flags_; }
  int result_value() const noexcept { return result_value_; }

private:
  std::unique_ptr<SeededRangeRandom> owned_rng_;
  RangeRandom* rng_ = nullptr;
  u16string source_text_;
  u16string expression_;
  int result_value_ = 0;
  CalcParseFlags flags_;
  bool evaluation_error_ = false;
};

} // namespace srhd::game::quests
