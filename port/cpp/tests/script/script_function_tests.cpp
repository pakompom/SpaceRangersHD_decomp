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

void test_function_parameters_and_result() {
  const std::string source = R"code(
    function add(int a, int b) {
      result = a + b;
    }
    int sum = add(2, 3);
    int other = add(sum, 10);
    function concat(str left, str right) {
      result = left + right;
    }
    str text = concat("ab", "cd");
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("sum").as_int(), 5, "function returns result");
  check_equal(program.variable("other").as_int(), 15,
              "function call with result of another call");
  check_equal(program.variable("text").as_string(), "abcd",
              "string parameters and result");
}

void test_recursion() {
  const std::string source = R"code(
    function fact(int n) {
      if (n <= 1) {
        result = 1;
      } else {
        result = n * fact(n - 1);
      }
    }
    function fib(int n) {
      if (n < 2) {
        result = n;
      } else {
        result = fib(n - 1) + fib(n - 2);
      }
    }
    int fact5 = fact(5);
    int fib10 = fib(10);
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("fact5").as_int(), 120, "recursive factorial");
  check_equal(program.variable("fib10").as_int(), 55, "recursive fibonacci");
}

void test_ref_parameter() {
  const std::string source = R"code(
    function bump(ref value, int amount) {
      value = value + amount;
    }
    int a = 5;
    bump(a, 10);
    int b = a;
    function set_first(ref target) {
      target[0] = 99;
    }
    array items;
    newarray(items, 2);
    set_first(items);
    int first = items[0];
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("a").as_int(), 15,
              "ref parameter updates caller");
  check_equal(program.variable("b").as_int(), 15,
              "value snapshot after ref update");
  check_equal(program.variable("first").as_int(), 99,
              "ref parameter can bind to array element");
}

void test_local_scope() {
  const std::string source = R"code(
    function only_local(int seed) {
      int hidden = seed + 1;
      array scratch;
      newarray(scratch, 2);
      scratch[0] = hidden;
      result = scratch[0];
    }
    int value = only_local(4);
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("value").as_int(), 5,
              "function local arrays work");
  check(!program.has_variable("hidden"), "local variable does not leak");
  check(!program.has_variable("scratch"), "local array does not leak");
  check(!program.has_variable("seed"), "parameter does not leak");
}

void test_try_catch_throw() {
  const std::string source = R"code(
    int caught = 0;
    try {
      throw 42;
    } catch (error) {
      caught = error;
    }
    int no_variable = 0;
    try {
      throw 7;
    } catch {
      no_variable = 1;
    }
    int skipped = 0;
    try {
      skipped = 1;
      throw 3;
      skipped = 2;
    } catch (error) {
      skipped = skipped + error;
    }
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("caught").as_int(), 42,
              "catch receives thrown value");
  check_equal(program.variable("no_variable").as_int(), 1,
              "catch without variable runs");
  check_equal(program.variable("skipped").as_int(), 4,
              "throw stops protected block and catch continues");
}

void test_finally() {
  const std::string source = R"code(
    int normal = 0;
    try {
      normal = 1;
    } finally {
      normal = normal + 10;
    }
    int combined = 0;
    try {
      try {
        throw 5;
      } finally {
        combined = 100;
      }
    } catch (error) {
      combined = combined + error;
    }
    int bare = 0;
    try {
      throw;
    } catch (error) {
      if (error == 0) {
        bare = 1;
      }
    }
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("normal").as_int(), 11,
              "finally runs after normal completion");
  check_equal(program.variable("combined").as_int(), 105,
              "finally runs before throw propagates");
  check_equal(program.variable("bare").as_int(), 1,
              "bare throw carries Empty");
}

void test_nested_functions() {
  const std::string source = R"code(
    function inc(int value) {
      result = value + 1;
    }
    function twice_inc(int value) {
      result = inc(inc(value));
    }
    int nested = twice_inc(10);
  )code";
  Program program(source);
  program.run();
  check_equal(program.variable("nested").as_int(), 12,
              "nested function call");
}

void test_function_errors() {
  check(throws_script_error(R"code(
    function f(int a) { result = a; }
    int x = f(1, 2);
  )code"),
        "too many arguments throws ScriptError");
  check(throws_script_error(R"code(
    function f(int a, int b) { result = a + b; }
    int x = f(1);
  )code"),
        "too few arguments throws ScriptError");
  check(throws_script_error(R"code(
    function f() { result = 1; }
    int x = missing_function();
  )code"),
        "unknown function throws ScriptError");
  check(throws_script_error("throw 5;"),
        "uncaught throw becomes ScriptError");
  check(throws_script_error(R"code(
    function boom() { throw "boom"; }
    boom();
  )code"),
        "uncaught throw inside function becomes ScriptError");
}

} // namespace

int main() {
  test_function_parameters_and_result();
  test_recursion();
  test_ref_parameter();
  test_local_scope();
  test_try_catch_throw();
  test_finally();
  test_nested_functions();
  test_function_errors();

  if (failures == 0) {
    std::printf("script function tests passed\n");
  } else {
    std::fprintf(stderr, "%d script function test(s) failed\n", failures);
  }
  return failures == 0 ? 0 : 1;
}
