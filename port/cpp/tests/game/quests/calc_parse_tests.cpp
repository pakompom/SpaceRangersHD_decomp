#include "srhd/game/quests/calc_parse.hpp"

#include "srhd/core/rng.hpp"

#include <cstdio>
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

void check_equal(int actual, int expected, const std::string& description) {
  if (actual != expected) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (got %d, expected %d)\n",
                 description.c_str(), actual, expected);
  }
}

int evaluate_source(const u16string& source, const std::vector<int>& values,
                    std::uint32_t seed = 1) {
  CalcParse calc(seed);
  calc.prepare(source, 0);
  return calc.evaluate(values);
}

void test_normalize_tokens() {
  check(normalize_tokens(u"  10 Pct  50 ") == u"(10%50)",
        "pct -> % with trim and lowercase");
  check(normalize_tokens(u"7 div 2") == u"(7f2)", "div -> f");
  check(normalize_tokens(u"7 mod 2") == u"(7g2)", "mod -> g");
  check(normalize_tokens(u"3 in 5") == u"(3#5)", "in -> #");
  check(normalize_tokens(u"1 to 5") == u"(1$5)", "to -> $");
  check(normalize_tokens(u"1 or 0") == u"(1|0)", "or -> |");
  check(normalize_tokens(u"1 and 0") == u"(1&0)", "and -> &");
  check(normalize_tokens(u"3 <> 4") == u"(3e4)", "<> -> e");
  check(normalize_tokens(u"3 >= 4") == u"(3c4)", ">= -> c");
  check(normalize_tokens(u"3 <= 4") == u"(3b4)", "<= -> b");
  check(normalize_tokens(u"[1..5]") == u"([1h5])", ".. -> h");
  check(normalize_tokens(u"1.5") == u"(1,5)", "decimal dot -> comma");
  check(normalize_tokens(u"") == u"()", "empty input still wrapped");
}

void test_operator_ranks() {
  check_equal(get_operator_rank(u'^'), 1, "power rank");
  check_equal(get_operator_rank(u'f'), 1, "int divide rank");
  check_equal(get_operator_rank(u'%'), 2, "percent rank");
  check_equal(get_operator_rank(u'-'), 3, "subtract rank");
  check_equal(get_operator_rank(u'+'), 4, "add rank");
  check_equal(get_operator_rank(u'$'), 5, "range rank");
  check_equal(get_operator_rank(u'#'), 6, "membership rank");
  check_equal(get_operator_rank(u'='), 7, "comparison rank");
  check_equal(get_operator_rank(u'&'), 8, "and rank");
  check_equal(get_operator_rank(u'|'), 9, "or rank");
  check_equal(get_operator_rank(u'z'), -1, "unknown rank");
}

void test_arithmetic() {
  check_equal(evaluate_source(u"2+3*4", {}), 14, "2+3*4 -> 14");
  check_equal(evaluate_source(u"1 f 2", {}), 0, "1 div 2 -> 0");
  check_equal(evaluate_source(u"7 g 3", {}), 1, "7 mod 3 -> 1");
  check_equal(evaluate_source(u"10 pct 50", {}), 15, "10 pct 50 -> 15");
  check_equal(evaluate_source(u"3 e 4", {}), 1, "3 <> 4 -> 1");
  check_equal(evaluate_source(u"1 and 0", {}), 0, "1 and 0 -> 0");
  check_equal(evaluate_source(u"1 or 0", {}), 1, "1 or 0 -> 1");
  check_equal(evaluate_source(u"(1+2)(3+4)", {}), 21,
              "implicit multiplication");
  check_equal(evaluate_source(u"8/2", {}), 4, "exact integer division");
  check_equal(evaluate_source(u"1/0", {}), 2000000000,
              "integer divide by zero saturates");
  check_equal(evaluate_source(u"[p1]+[p2]", {2000000000, 1}), 2000000000,
              "integer addition saturates");
}

void test_ranges() {
  check_equal(evaluate_source(u"(1 to 5) # 3", {}), 1,
              "range membership 3 in 1..5");
  check_equal(evaluate_source(u"(1 to 5) # 9", {}), 0,
              "range membership 9 not in 1..5");
  check_equal(evaluate_source(u"[5..1] # 3", {}), 1,
              "reversed range literal bounds swap");
  check_equal(evaluate_source(u"[1..3;7..9] # 8", {}), 1,
              "multi-interval range literal");

  SeededRangeRandom rng(7);
  std::uint32_t expected_seed = 7;
  check_equal(rng.next_int(1, 10),
              srhd::core::random_int_range(1, 10, expected_seed),
              "seeded sampler delegates to core RNG");
  check_equal(static_cast<int>(rng.seed()), static_cast<int>(expected_seed),
              "seeded sampler advances seed identically");
  SeededRangeRandom fresh(7);
  CalcParse calc(fresh);
  calc.prepare(u"(1 to 10)$(20 to 30)", 0);
  const int first = calc.evaluate({});
  CalcParse replay(7);
  replay.prepare(u"(1 to 10)$(20 to 30)", 0);
  check_equal(replay.evaluate({}), first, "range sampling is reproducible");
}

void test_default_parameter() {
  CalcParse empty;
  empty.prepare(u"", 2);
  check(empty.flags().uses_default_parameter,
        "empty source sets UsesDefaultParameter");
  check_equal(empty.expression().compare(u"[p2]"), 0,
              "empty source falls back to [p2]");

  CalcParse reference;
  reference.prepare(u"[p2]", 2);
  check(reference.flags().uses_default_parameter,
        "[p2] with default 2 sets UsesDefaultParameter");
  check(!reference.flags().has_error, "[p2] is not an error");
  check_equal(reference.evaluate({0, 7}), 7, "default parameter substitutes p2");

  CalcParse explicit_value;
  explicit_value.prepare(u"[p1]", 0);
  check_equal(explicit_value.evaluate({-5}), -5,
              "negative parameter parenthesized and preserved");
  check_equal(explicit_value.evaluate({-5}) + 1, -4, "negative parameter usable");
}

void test_errors() {
  CalcParse unbalanced;
  unbalanced.prepare(u"(1+2", 0);
  check(unbalanced.flags().unbalanced_parentheses,
        "unbalanced parentheses flag");
  check(unbalanced.flags().has_error, "unbalanced parentheses sets HasError");
  bool threw = false;
  try {
    unbalanced.evaluate_checked({});
  } catch (const CalcParseError&) {
    threw = true;
  }
  check(threw, "unbalanced parentheses throws via evaluate_checked");

  CalcParse bad_reference;
  bad_reference.prepare(u"[p0]", 0);
  check(bad_reference.flags().invalid_parameter_reference,
        "[p0] sets InvalidParameterReference");
  check(bad_reference.flags().has_error, "[p0] sets HasError");
  threw = false;
  try {
    bad_reference.evaluate_checked({});
  } catch (const CalcParseError&) {
    threw = true;
  }
  check(threw, "[p0] throws via evaluate_checked");
}

} // namespace

int main() {
  test_normalize_tokens();
  test_operator_ranks();
  test_arithmetic();
  test_ranges();
  test_default_parameter();
  test_errors();
  if (failures == 0) {
    std::printf("calc_parse_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
