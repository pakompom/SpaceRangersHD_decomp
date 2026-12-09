#include "srhd/script/script.hpp"

#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <utility>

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

void check_close(double actual, double expected,
                 const std::string& description) {
  if (std::fabs(actual - expected) > 1e-9) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (got %.17g, expected %.17g)\n",
                 description.c_str(), actual, expected);
  }
}

Value eval(const std::string& source,
           const BuiltinRegistry& builtins = make_default_builtins()) {
  std::map<std::string, Value> variables;
  return evaluate_expression(source, variables, builtins);
}

bool eval_int(const std::string& source, int expected) {
  return eval(source).kind() == ValueKind::Int &&
         eval(source).as_int() == expected;
}

void test_scenario() {
  BuiltinRegistry registry = make_default_builtins();
  registry.add("twice", [](BuiltinArgumentList& av) {
    if (av.size() > 1) {
      av[0].set_int(av[1].as_int() * 2);
    }
  });

  const std::string source = R"code(
    int a = 7, b = 8;
    float f = 3.5;
    str s = "ok";
    a = twice(a);
    int c = twice(b);
  )code";

  Program program(source, std::move(registry));
  program.run();

  check_equal(program.variable("a").as_int(), 14, "twice(a) -> 14");
  check_equal(program.variable("b").as_int(), 8, "b unchanged");
  check_equal(program.variable("c").as_int(), 16, "twice(b) -> 16");
  check(program.variable("f").kind() == ValueKind::Float, "f is float");
  check_close(program.variable("f").as_float(), 3.5, "f == 3.5");
  check_equal(program.variable("s").as_string(), "ok", "s == ok");
}

void test_division_by_zero() {
  bool threw = false;
  try {
    Program program("int a = 1 / 0;");
    program.run();
  } catch (const ScriptError&) {
    threw = true;
  }
  check(threw, "integer division by zero throws ScriptError");

  threw = false;
  try {
    eval("1.0 / 0.0");
  } catch (const ScriptError&) {
    threw = true;
  }
  check(threw, "float division by zero throws ScriptError");

  threw = false;
  try {
    eval("1 % 0");
  } catch (const ScriptError&) {
    threw = true;
  }
  check(threw, "modulo by zero throws ScriptError");

  threw = false;
  try {
    eval("0 && (1 / 0)");
  } catch (const ScriptError&) {
    threw = true;
  }
  check(threw, "&& evaluates both operands");

  threw = false;
  try {
    eval("1 || (1 / 0)");
  } catch (const ScriptError&) {
    threw = true;
  }
  check(threw, "|| evaluates both operands");
}

void test_string_concatenation() {
  const Value plus = eval(R"("x" + "y")");
  const Value minus = eval(R"("x" - "y")");
  const Value star = eval(R"("x" * "y")");
  const Value slash = eval(R"("x" / "y")");

  check(plus.kind() == ValueKind::String &&
            plus.as_string() == "xy",
        "\"x\" + \"y\" == \"xy\"");
  check(minus.kind() == ValueKind::String &&
            minus.as_string() == "xy",
        "\"x\" - \"y\" == \"xy\"");
  check(star.kind() == ValueKind::String && star.as_string() == "xy",
        "\"x\" * \"y\" == \"xy\"");
  check(slash.kind() == ValueKind::String && slash.as_string() == "xy",
        "\"x\" / \"y\" == \"xy\"");
}

void test_comparisons() {
  const Value less = eval("1.5 < 2.5");
  const Value equal = eval("3.5 == 3.5");
  const Value greater = eval("3.5 > 4.0");
  const Value not_equal = eval("3.5 != 4.0");

  check(less.kind() == ValueKind::Int && less.as_int() == 1,
        "float less comparison yields int 1");
  check(equal.kind() == ValueKind::Int && equal.as_int() == 1,
        "float equality yields int 1");
  check(greater.kind() == ValueKind::Int && greater.as_int() == 0,
        "float greater comparison yields int 0");
  check(not_equal.kind() == ValueKind::Int && not_equal.as_int() == 1,
        "float inequality yields int 1");
}

void test_precedence() {
  check(eval_int("2 + 3 * 4", 14), "multiplication before addition");
  check(eval_int("(2 + 3) * 4", 20), "parentheses override");
  check(eval_int("2 + 3 << 1", 10), "addition before shift");
  check(eval_int("1 | 2 ^ 3 & 4", 3), "bitwise precedence");
  check(eval_int("1 || 0 && 0", 1), "&& before ||");
  check(eval_int("2 < 3 && 4 > 1", 1), "comparison before &&");
  check(eval_int("-2 * 3 + 10", 4), "unary before multiply");
  check(eval_int("~0", -1), "bitwise not");
  check(eval_int("!0", 1), "logical not false");
  check(eval_int("!5", 0), "logical not true");
  check(eval_int("10 % 3", 1), "modulo");
  check(eval_int("1 == 1", 1), "equality is int");
  check(eval_int("7 - 2 - 1", 4), "subtraction is left associative");

  std::map<std::string, Value> variables;
  variables.emplace("a", Value::from_int(1));
  BuiltinRegistry builtins = make_default_builtins();
  const Value assigned = evaluate_expression("a = 2 + 3 * 4", variables, builtins);
  check(assigned.as_int() == 14 && variables["a"].as_int() == 14,
        "assignment has lowest precedence");
}

void test_comments_and_escapes() {
  const std::string source = R"code(
    /* outer /* nested */ still comment */
    int a = 5; // trailing comment
    str s = "line\nnext";
    str q = 'single';
    str d = "quote\"ok";
    str h = "\x41\x42";
    str e = "\\";
  )code";

  Program program(source);
  program.run();

  check_equal(program.variable("a").as_int(), 5, "nested comments ignored");
  check_equal(program.variable("s").as_string(), "line\r\nnext",
              "\\n escape matches source CRLF");
  check_equal(program.variable("q").as_string(), "single",
              "single quotes open strings");
  check_equal(program.variable("d").as_string(), "quote\"ok",
              "escaped quote");
  check_equal(program.variable("h").as_string(), "AB", "hex escapes");
  check_equal(program.variable("e").as_string(), "\\", "escaped backslash");
}

void test_control_flow() {
  const std::string loop = R"code(
    int i = 0, sum = 0;
    while (i < 10) {
      i = i + 1;
      if (i == 3) continue;
      if (i == 6) break;
      sum = sum + i;
    }
  )code";
  Program loop_program(loop);
  loop_program.run();
  check_equal(loop_program.variable("sum").as_int(), 12,
              "continue and break control the loop");
  check_equal(loop_program.variable("i").as_int(), 6,
              "loop index at break");

  const std::string exit_source = R"code(
    int a = 1;
    while (1) {
      a = 2;
      exit;
      a = 3;
    }
  )code";
  Program exit_program(exit_source);
  exit_program.run();
  check_equal(exit_program.variable("a").as_int(), 2, "exit stops execution");

  const std::string branch = R"code(
    int a = 0;
    if (1) { a = 1; } else { a = 2; }
    if (0) { a = 3; } else { a = 4; }
  )code";
  Program branch_program(branch);
  branch_program.run();
  check_equal(branch_program.variable("a").as_int(), 4, "if/else branches");
}

void test_literals() {
  const std::string source = R"code(
    dword h = FFh;
    int hh = FFh;
    dword bin = 101b;
    float exponent = 1.5e2;
    float negative = -2.5;
    int decimal = 42;
  )code";
  Program program(source);
  program.run();

  check(program.variable("h").kind() == ValueKind::Dword &&
            program.variable("h").as_dword() == 255,
        "hex literal is dword");
  check(program.variable("hh").kind() == ValueKind::Int &&
            program.variable("hh").as_int() == 255,
        "hex literal converts to int");
  check(program.variable("bin").as_dword() == 5, "binary literal");
  check(program.variable("exponent").kind() == ValueKind::Float &&
            program.variable("exponent").as_float() == 150.0,
        "float exponent literal");
  check(program.variable("negative").as_float() == -2.5,
        "negative float literal");
  check_equal(program.variable("decimal").as_int(), 42, "decimal literal");
}

void test_builtins() {
  check(eval_int("min(5, 2, 9)", 2), "min");
  check(eval_int("max(5, 2, 9)", 9), "max");
  check(eval_int("abs(-7)", 7), "abs");
  check(eval_int("round(3.7)", 4), "round");
  check_equal(eval(std::string("trim(\"  hi \t\")")).as_string(), "hi",
              "trim");
  check_equal(eval(R"(substr("abcdef", 2, 3))").as_string(), "cde",
              "substr is zero based");
  check_equal(eval(R"(lowercase("ABC"))").as_string(), "abc", "lowercase");
  check_equal(eval(R"(uppercase("abc"))").as_string(), "ABC", "uppercase");
  check_close(eval("sin(0)").as_float(), 0.0, "sin");
  check_close(eval("cos(0)").as_float(), 1.0, "cos");
  check_close(eval("sqrt(9)").as_float(), 3.0, "sqrt");
  check_close(eval("frac(3.25)").as_float(), 0.25, "frac");
  check(eval_int("int(3.9)", 3), "int truncates");
  check(eval_int(R"(ord("A"))", 65), "ord of first character");
}

void test_errors() {
  bool threw = false;
  try {
    eval("bogus(1)");
  } catch (const ScriptError& error) {
    threw = std::string(error.what()).rfind("Not fun:", 0) == 0;
  }
  check(threw, "unknown builtin reports Not fun:");

  threw = false;
  try {
    Program program("int a = missing;");
    program.run();
  } catch (const ScriptError&) {
    threw = true;
  }
  check(threw, "unknown variable throws ScriptError");

  threw = false;
  try {
    Program program("break;");
  } catch (const ScriptError&) {
    threw = true;
  }
  check(threw, "break outside loop is rejected");
}

} // namespace

int main() {
  test_scenario();
  test_division_by_zero();
  test_string_concatenation();
  test_comparisons();
  test_precedence();
  test_comments_and_escapes();
  test_control_flow();
  test_literals();
  test_builtins();
  test_errors();

  if (failures == 0) {
    std::printf("script tests passed\n");
  } else {
    std::fprintf(stderr, "%d script test(s) failed\n", failures);
  }
  return failures == 0 ? 0 : 1;
}
