#include "srhd/script/script.hpp"

#include <cstdio>
#include <string>

namespace {

using namespace srhd::script;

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

void check_equal(const std::string& actual, const std::string& expected,
                 const std::string& description) {
  if (actual != expected) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (got '%s', expected '%s')\n",
                 description.c_str(), actual.c_str(), expected.c_str());
  }
}

bool throws_script_error(const std::string& source) {
  try {
    Program program(source);
    program.run();
  } catch (const ScriptError&) {
    return true;
  }
  return false;
}

void test_integer_array() {
  const std::string source = R"code(
    array a;
    newarray(a, 5);
    for (int i = 0; i < count(a); i = i + 1) {
      a[i] = i * 10;
    }
    int total = 0;
    for (int j = 0; j < count(a); j = j + 1) {
      total = total + a[j];
    }
    int first = a[0];
    int last = a[4];
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("total").as_int(), 100,
              "integer array fill/read sum");
  check_equal(program.variable("first").as_int(), 0, "a[0] creation value");
  check_equal(program.variable("last").as_int(), 40, "a[4] filled value");
  check(program.variable("a").kind() == ValueKind::Array, "a is array");
}

void test_string_key() {
  const std::string source = R"code(
    array a;
    newarray(a, 2);
    a[0] = 7;
    a["name"] = "hello";
    a["other"] = 3;
    int zero = a[0];
    str name = a["name"];
    int other = a["other"];
    int total = count(a);
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("zero").as_int(), 7, "integer index read");
  check_equal(program.variable("name").as_string(), "hello",
              "string index read");
  check_equal(program.variable("other").as_int(), 3,
              "new string key write/read");
  check_equal(program.variable("total").as_int(), 4,
              "count includes integer and named elements");
}

void test_bounds_and_type_errors() {
  check(throws_script_error("array a; newarray(a, 2); int x = a[2];"),
        "read past end throws ScriptError");
  check(throws_script_error("array a; newarray(a, 2); a[2] = 1;"),
        "write past end throws ScriptError");
  check(throws_script_error("array a; newarray(a, 2); int x = a[-1];"),
        "negative index throws ScriptError");
  check(throws_script_error("array a; newarray(a, 2); int x = a[\"no\"];"),
        "missing string key throws ScriptError");
  check(throws_script_error("int x = 1; int y = x[0];"),
        "indexing a non-array throws ScriptError");
  check(throws_script_error("array a; newarray(a, 0);"),
        "non-positive array size throws ScriptError");
}

void test_for_break_continue() {
  const std::string source = R"code(
    int sum = 0;
    for (int i = 0; i < 10; i = i + 1) {
      if (i == 2) continue;
      if (i == 6) break;
      sum = sum + i;
    }
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("sum").as_int(), 13,
              "for loop continue/break sum");
  check_equal(program.variable("i").as_int(), 6, "for loop index at break");
}

void test_for_expression_lists() {
  const std::string source = R"code(
    int i = 0, j = 0, sum = 0;
    for (i = 0, j = 1; i < 3; i = i + 1, j = j + 1) {
      sum = sum + j;
    }
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("sum").as_int(), 6,
              "for expression-list init and step");
  check_equal(program.variable("i").as_int(), 3, "for init index");
  check_equal(program.variable("j").as_int(), 4, "for step list index");
}

void test_for_empty_clauses() {
  const std::string source = R"code(
    int n = 0;
    for (;;) {
      n = n + 1;
      if (n >= 3) break;
    }
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("n").as_int(), 3, "for with empty clauses");
}

void test_nested_array() {
  const std::string source = R"code(
    array grid;
    newarray(grid, 2, 2);
    for (int i = 0; i < count(grid); i = i + 1) {
      for (int j = 0; j < count(grid[i]); j = j + 1) {
        grid[i][j] = i * 2 + j;
      }
    }
    int corner = grid[1][1];
    int comma_index = grid[1, 0];
    int rows = count(grid);
    int columns = count(grid[0]);
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("corner").as_int(), 3, "nested array value");
  check_equal(program.variable("comma_index").as_int(), 2,
              "comma indices address nested dimensions");
  check_equal(program.variable("rows").as_int(), 2, "outer array count");
  check_equal(program.variable("columns").as_int(), 2,
              "inner array count");
}

void test_copy_and_free() {
  const std::string source = R"code(
    array a;
    newarray(a, 3);
    a[0] = 5;
    array b;
    copy(b, a);
    b[0] = 9;
    int original = a[0];
    int copied = b[0];
    free(a);
    int remaining = count(a);
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("original").as_int(), 5,
              "copy is independent of source");
  check_equal(program.variable("copied").as_int(), 9, "copy target updated");
  check_equal(program.variable("remaining").as_int(), 0,
              "free clears the array");
}

void test_d11_scenario_still_works() {
  const std::string source = R"code(
    int a = 7, b = 8;
    float f = 3.5;
    str s = "ok";
    a = a + b;
    str joined = "x" + "y";
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("a").as_int(), 15, "D11 arithmetic intact");
  check_equal(program.variable("s").as_string(), "ok", "D11 string intact");
  check_equal(program.variable("joined").as_string(), "xy",
              "D11 concatenation intact");
  check(program.variable("f").kind() == ValueKind::Float,
        "D11 float intact");
}

} // namespace

int main() {
  test_integer_array();
  test_string_key();
  test_bounds_and_type_errors();
  test_for_break_continue();
  test_for_expression_lists();
  test_for_empty_clauses();
  test_nested_array();
  test_copy_and_free();
  test_d11_scenario_still_works();

  if (failures == 0) {
    std::printf("script array tests passed\n");
  } else {
    std::fprintf(stderr, "%d script array test(s) failed\n", failures);
  }
  return failures == 0 ? 0 : 1;
}
