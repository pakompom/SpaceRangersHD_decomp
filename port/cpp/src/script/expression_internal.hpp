#pragma once

#include "srhd/script/builtins.hpp"
#include "srhd/script/lexer.hpp"
#include "srhd/script/value.hpp"

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace srhd::script::detail {

enum class ExprKind {
  Literal,
  Variable,
  Unary,
  Binary,
  Assign,
  Call,
  Index,
};

struct Expr {
  ExprKind kind = ExprKind::Literal;
  std::size_t position = 0;
  Value literal;
  std::string name;
  TokenKind op = TokenKind::End;
  std::unique_ptr<Expr> left;
  std::unique_ptr<Expr> right;
  std::vector<std::unique_ptr<Expr>> arguments;
  std::vector<std::unique_ptr<Expr>> indices;
};

using ExprPtr = std::unique_ptr<Expr>;

struct FunctionParameter {
  std::string name;
  ValueKind kind = ValueKind::Empty;
  bool is_ref = false;
};

struct ArgumentSlot {
  Value value;
  Value* reference = nullptr;
};

struct FunctionDefinition;
using FunctionTable = std::map<std::string, std::shared_ptr<FunctionDefinition>>;

struct FunctionCallContext {
  std::vector<ArgumentSlot>& arguments;
  std::map<std::string, Value>& globals;
  const BuiltinRegistry& builtins;
  const FunctionTable& functions;
  int depth = 0;
  // D58: the shared scope of the mission scripts (SharedScriptVariables).
  std::map<std::string, Value>* shared = nullptr;
};

struct FunctionDefinition {
  std::string name;
  std::vector<FunctionParameter> parameters;
  std::function<Value(FunctionCallContext&)> invoke;
};

struct Environment {
  std::map<std::string, Value>* globals = nullptr;
  std::map<std::string, Value>* locals = nullptr;
  std::map<std::string, Value*>* refs = nullptr;
  const FunctionTable* functions = nullptr;
  const BuiltinRegistry* builtins = nullptr;
  int depth = 0;

  // D58: the shared scope of the mission scripts (SharedScriptVariables,
  // source/script/aScript.pas:2807).  A variable the script does not declare
  // is looked up here, and writing one creates the cell, exactly like the
  // original's NamedItems.
  std::map<std::string, Value>* shared = nullptr;

  // D58: the scope constants resolve to their own slot, so the evaluator can
  // hand out a stable reference without a lookup table per name.
  Value& constant_slot(std::int32_t value) {
    constant_storage = Value::from_int(value);
    return constant_storage;
  }
  Value constant_storage;
};

ExprPtr parse_expression(const std::vector<Token>& tokens, std::size_t& index);

Value evaluate(const Expr& expr, Environment& environment);

} // namespace srhd::script::detail
