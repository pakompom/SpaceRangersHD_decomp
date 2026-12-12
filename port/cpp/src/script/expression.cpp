#include "srhd/script/expression.hpp"

#include "expression_internal.hpp"
#include "srhd/script/error.hpp"
#include "srhd/script/lexer.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <utility>

namespace srhd::script::detail {
namespace {

int wrap_add(int left, int right) {
  return static_cast<int>(static_cast<std::uint32_t>(left) +
                          static_cast<std::uint32_t>(right));
}

int wrap_sub(int left, int right) {
  return static_cast<int>(static_cast<std::uint32_t>(left) -
                          static_cast<std::uint32_t>(right));
}

int wrap_mul(int left, int right) {
  return static_cast<int>(static_cast<std::uint32_t>(left) *
                          static_cast<std::uint32_t>(right));
}

int wrap_neg(int value) {
  return static_cast<int>(0u - static_cast<std::uint32_t>(value));
}

int int_divide(int left, int right, std::size_t position) {
  if (right == 0) {
    throw ScriptError("Division by zero", position);
  }
  if (left == std::numeric_limits<int>::min() && right == -1) {
    return std::numeric_limits<int>::min();
  }
  return left / right;
}

int int_modulo(int left, int right, std::size_t position) {
  if (right == 0) {
    throw ScriptError("Division by zero", position);
  }
  if (left == std::numeric_limits<int>::min() && right == -1) {
    return 0;
  }
  return left % right;
}

int precedence_of(TokenKind kind) {
  switch (kind) {
  case TokenKind::Assign:
    return 1;
  case TokenKind::OrOr:
    return 2;
  case TokenKind::AndAnd:
    return 3;
  case TokenKind::Pipe:
    return 4;
  case TokenKind::Caret:
    return 5;
  case TokenKind::Amp:
    return 6;
  case TokenKind::Equal:
  case TokenKind::NotEqual:
  case TokenKind::Less:
  case TokenKind::Greater:
  case TokenKind::LessEqual:
  case TokenKind::GreaterEqual:
    return 7;
  case TokenKind::ShiftLeft:
  case TokenKind::ShiftRight:
    return 8;
  case TokenKind::Plus:
  case TokenKind::Minus:
    return 9;
  case TokenKind::Star:
  case TokenKind::Slash:
  case TokenKind::Percent:
    return 10;
  default:
    return 0;
  }
}

std::uint32_t parse_hex(const std::string& text) {
  std::uint32_t value = 0;
  for (std::size_t i = 0; i + 1 < text.size(); ++i) {
    const char c = text[i];
    std::uint32_t digit = 0;
    if (c >= '0' && c <= '9') {
      digit = static_cast<std::uint32_t>(c - '0');
    } else if (c >= 'a' && c <= 'f') {
      digit = static_cast<std::uint32_t>(c - 'a' + 10);
    } else if (c >= 'A' && c <= 'F') {
      digit = static_cast<std::uint32_t>(c - 'A' + 10);
    }
    value = value * 16u + digit;
  }
  return value;
}

std::uint32_t parse_binary(const std::string& text) {
  std::uint32_t value = 0;
  for (std::size_t i = 0; i + 1 < text.size(); ++i) {
    value = value * 2u + static_cast<std::uint32_t>(text[i] - '0');
  }
  return value;
}

int parse_decimal_int(const std::string& text) {
  std::uint32_t value = 0;
  for (char c : text) {
    value = value * 10u + static_cast<std::uint32_t>(c - '0');
  }
  return static_cast<int>(value);
}

Value literal_from_token(const Token& token) {
  if (token.kind == TokenKind::String) {
    return Value::from_string(token.text);
  }
  if (token.kind != TokenKind::Number) {
    throw ScriptError(std::string("Expected literal, got ") +
                          token_kind_name(token.kind),
                      token.position);
  }

  const std::string& text = token.text;
  if (!text.empty() && (text.back() == 'h' || text.back() == 'H')) {
    return Value::from_dword(parse_hex(text));
  }
  if (!text.empty() && (text.back() == 'b' || text.back() == 'B')) {
    return Value::from_dword(parse_binary(text));
  }

  const bool is_float = text.find('.') != std::string::npos ||
                        text.find('e') != std::string::npos ||
                        text.find('E') != std::string::npos;
  if (is_float) {
    char* end = nullptr;
    const double value = std::strtod(text.c_str(), &end);
    return Value::from_float(value);
  }
  return Value::from_int(parse_decimal_int(text));
}

ExprPtr parse_binary(const std::vector<Token>& tokens, std::size_t& index,
                     int minimum_precedence);

ExprPtr parse_primary(const std::vector<Token>& tokens, std::size_t& index) {
  const Token& token = tokens[index];

  if (token.kind == TokenKind::Number || token.kind == TokenKind::String) {
    auto node = std::make_unique<Expr>();
    node->kind = ExprKind::Literal;
    node->position = token.position;
    node->literal = literal_from_token(token);
    ++index;
    return node;
  }

  if (token.kind == TokenKind::Identifier) {
    auto node = std::make_unique<Expr>();
    node->position = token.position;
    node->name = token.text;
    ++index;

    if (tokens[index].kind == TokenKind::LParen) {
      node->kind = ExprKind::Call;
      ++index;
      if (tokens[index].kind != TokenKind::RParen) {
        while (true) {
          node->arguments.push_back(parse_binary(tokens, index, 1));
          if (tokens[index].kind == TokenKind::Comma) {
            ++index;
            continue;
          }
          break;
        }
      }
      if (tokens[index].kind != TokenKind::RParen) {
        throw ScriptError(
            std::string("Expected ')', got ") +
                token_kind_name(tokens[index].kind),
            tokens[index].position);
      }
      ++index;
      return node;
    }

    if (tokens[index].kind == TokenKind::Dot) {
      throw ScriptError("Member access is not supported",
                        tokens[index].position);
    }

    node->kind = ExprKind::Variable;
    return node;
  }

  if (token.kind == TokenKind::LParen) {
    ++index;
    ExprPtr inner = parse_binary(tokens, index, 1);
    if (tokens[index].kind != TokenKind::RParen) {
      throw ScriptError(
          std::string("Expected ')', got ") +
              token_kind_name(tokens[index].kind),
          tokens[index].position);
    }
    ++index;
    return inner;
  }

  throw ScriptError(std::string("Unexpected token: ") +
                        token_kind_name(token.kind),
                    token.position);
}

ExprPtr parse_postfix(const std::vector<Token>& tokens, std::size_t& index) {
  ExprPtr node = parse_primary(tokens, index);
  while (tokens[index].kind == TokenKind::LBracket) {
    auto node_index = std::make_unique<Expr>();
    node_index->kind = ExprKind::Index;
    node_index->position = tokens[index].position;
    ++index;
    if (tokens[index].kind == TokenKind::RBracket) {
      throw ScriptError("Expected array index", tokens[index].position);
    }
    while (true) {
      node_index->indices.push_back(parse_binary(tokens, index, 1));
      if (tokens[index].kind == TokenKind::Comma) {
        ++index;
        continue;
      }
      break;
    }
    if (tokens[index].kind != TokenKind::RBracket) {
      throw ScriptError(
          std::string("Expected ']', got ") +
              token_kind_name(tokens[index].kind),
          tokens[index].position);
    }
    ++index;
    node_index->left = std::move(node);
    node = std::move(node_index);
  }
  return node;
}

ExprPtr parse_unary(const std::vector<Token>& tokens, std::size_t& index) {
  const TokenKind kind = tokens[index].kind;
  if (kind == TokenKind::Minus || kind == TokenKind::Bang ||
      kind == TokenKind::Tilde || kind == TokenKind::Plus) {
    auto node = std::make_unique<Expr>();
    node->kind = kind == TokenKind::Plus ? ExprKind::Unary : ExprKind::Unary;
    node->position = tokens[index].position;
    node->op = kind;
    ++index;
    node->left = parse_unary(tokens, index);
    return node;
  }
  return parse_postfix(tokens, index);
}

ExprPtr parse_binary(const std::vector<Token>& tokens, std::size_t& index,
                     int minimum_precedence) {
  ExprPtr left = parse_unary(tokens, index);
  while (true) {
    const TokenKind op = tokens[index].kind;
    const int precedence = precedence_of(op);
    if (precedence == 0 || precedence < minimum_precedence) {
      break;
    }
    const std::size_t position = tokens[index].position;
    ++index;

    if (op == TokenKind::Assign) {
      if (left->kind != ExprKind::Variable && left->kind != ExprKind::Index) {
        throw ScriptError("Invalid assignment target", position);
      }
      ExprPtr right = parse_binary(tokens, index, precedence);
      auto node = std::make_unique<Expr>();
      node->kind = ExprKind::Assign;
      node->position = position;
      node->op = op;
      node->name = left->name;
      node->left = std::move(left);
      node->right = std::move(right);
      left = std::move(node);
      continue;
    }

    ExprPtr right = parse_binary(tokens, index, precedence + 1);
    auto node = std::make_unique<Expr>();
    node->kind = ExprKind::Binary;
    node->position = position;
    node->op = op;
    node->left = std::move(left);
    node->right = std::move(right);
    left = std::move(node);
  }
  return left;
}

Value arithmetic(TokenKind op, const Value& left, const Value& right,
                 std::size_t position) {
  switch (left.kind()) {
  case ValueKind::Empty:
    return Value::empty();
  case ValueKind::Array:
    return Value::empty();
  case ValueKind::String:
    return Value::from_string(left.as_string() + right.as_string());
  case ValueKind::Int: {
    const int a = left.as_int();
    const int b = right.as_int();
    switch (op) {
    case TokenKind::Plus:
      return Value::from_int(wrap_add(a, b));
    case TokenKind::Minus:
      return Value::from_int(wrap_sub(a, b));
    case TokenKind::Star:
      return Value::from_int(wrap_mul(a, b));
    case TokenKind::Slash:
      return Value::from_int(int_divide(a, b, position));
    default:
      break;
    }
    break;
  }
  case ValueKind::Dword: {
    const std::uint32_t a = left.as_dword();
    const std::uint32_t b = right.as_dword();
    switch (op) {
    case TokenKind::Plus:
      return Value::from_dword(a + b);
    case TokenKind::Minus:
      return Value::from_dword(a - b);
    case TokenKind::Star:
      return Value::from_dword(a * b);
    case TokenKind::Slash:
      if (b == 0) {
        throw ScriptError("Division by zero", position);
      }
      return Value::from_dword(a / b);
    default:
      break;
    }
    break;
  }
  case ValueKind::Float: {
    const double a = left.as_float();
    const double b = right.as_float();
    switch (op) {
    case TokenKind::Plus:
      return Value::from_float(a + b);
    case TokenKind::Minus:
      return Value::from_float(a - b);
    case TokenKind::Star:
      return Value::from_float(a * b);
    case TokenKind::Slash:
      if (b == 0.0) {
        throw ScriptError("Division by zero", position);
      }
      return Value::from_float(a / b);
    default:
      break;
    }
    break;
  }
  }
  return Value::empty();
}

Value modulo(const Value& left, const Value& right, std::size_t position) {
  switch (left.kind()) {
  case ValueKind::Empty:
    return Value::from_int(0);
  case ValueKind::Array:
    return Value::from_int(0);
  case ValueKind::String:
    return Value::from_int(0);
  case ValueKind::Int:
    return Value::from_int(int_modulo(left.as_int(), right.as_int(), position));
  case ValueKind::Dword: {
    const std::uint32_t b = right.as_dword();
    if (b == 0) {
      throw ScriptError("Division by zero", position);
    }
    return Value::from_int(static_cast<int>(left.as_dword() % b));
  }
  case ValueKind::Float: {
    const int a = static_cast<int>(std::trunc(left.as_float()));
    const int b = static_cast<int>(std::trunc(right.as_float()));
    return Value::from_int(int_modulo(a, b, position));
  }
  }
  return Value::from_int(0);
}

Value bitwise(TokenKind op, const Value& left, const Value& right) {
  switch (left.kind()) {
  case ValueKind::Empty:
    return Value::from_int(0);
  case ValueKind::Array:
    return Value::from_int(0);
  case ValueKind::String:
    return Value::from_int(0);
  case ValueKind::Int: {
    const int a = left.as_int();
    const int b = right.as_int();
    switch (op) {
    case TokenKind::Amp:
      return Value::from_int(a & b);
    case TokenKind::Pipe:
      return Value::from_int(a | b);
    case TokenKind::Caret:
      return Value::from_int(a ^ b);
    case TokenKind::ShiftLeft:
      return Value::from_int(static_cast<int>(
          static_cast<std::uint32_t>(a) << (b & 31)));
    case TokenKind::ShiftRight:
      return Value::from_int(static_cast<int>(
          static_cast<std::uint32_t>(a) >> (b & 31)));
    default:
      break;
    }
    break;
  }
  case ValueKind::Dword: {
    const std::uint32_t a = left.as_dword();
    const std::uint32_t b = right.as_dword();
    switch (op) {
    case TokenKind::Amp:
      return Value::from_int(static_cast<int>(a & b));
    case TokenKind::Pipe:
      return Value::from_int(static_cast<int>(a | b));
    case TokenKind::Caret:
      return Value::from_int(static_cast<int>(a ^ b));
    case TokenKind::ShiftLeft:
      return Value::from_int(static_cast<int>(a << (b & 31)));
    case TokenKind::ShiftRight:
      return Value::from_int(static_cast<int>(a >> (b & 31)));
    default:
      break;
    }
    break;
  }
  case ValueKind::Float: {
    const int a = static_cast<int>(std::trunc(left.as_float()));
    const int b = static_cast<int>(std::trunc(right.as_float()));
    return bitwise(op, Value::from_int(a), Value::from_int(b));
  }
  }
  return Value::from_int(0);
}

Value logical(TokenKind op, const Value& left, const Value& right) {
  const bool both = left.truthy() && right.truthy();
  const bool either = left.truthy() || right.truthy();
  if (op == TokenKind::AndAnd) {
    return Value::from_int(both ? 1 : 0);
  }
  return Value::from_int(either ? 1 : 0);
}

bool compare(TokenKind op, const Value& left, const Value& right) {
  switch (op) {
  case TokenKind::Equal:
    return left.equals(right);
  case TokenKind::NotEqual:
    return !left.equals(right);
  case TokenKind::Less:
    return left.less_than(right);
  case TokenKind::Greater:
    return left.greater_than(right);
  case TokenKind::LessEqual:
    return !left.greater_than(right);
  case TokenKind::GreaterEqual:
    return !left.less_than(right);
  default:
    return false;
  }
}

Value eval_unary(TokenKind op, const Value& value) {
  switch (op) {
  case TokenKind::Plus:
    return value;
  case TokenKind::Minus:
    switch (value.kind()) {
    case ValueKind::Empty:
      return Value::empty();
    case ValueKind::Int:
      return Value::from_int(wrap_neg(value.as_int()));
    case ValueKind::Dword:
      return Value::from_dword(0u - value.as_dword());
    case ValueKind::Float:
      return Value::from_float(-value.as_float());
    case ValueKind::String:
      return Value::from_string(value.as_string());
    case ValueKind::Array:
      return Value::empty();
    }
    break;
  case TokenKind::Tilde:
    switch (value.kind()) {
    case ValueKind::Empty:
      return Value::empty();
    case ValueKind::Int:
      return Value::from_int(~value.as_int());
    case ValueKind::Dword:
      return Value::from_dword(~value.as_dword());
    case ValueKind::Float:
      return Value::from_float(0.0);
    case ValueKind::String:
      return Value::from_string(std::string{});
    case ValueKind::Array:
      return Value::empty();
    }
    break;
  case TokenKind::Bang:
    switch (value.kind()) {
    case ValueKind::Empty:
      return Value::empty();
    case ValueKind::Int:
      return Value::from_int(value.as_int() == 0 ? 1 : 0);
    case ValueKind::Dword:
      return Value::from_dword(value.as_int() == 0 ? 1u : 0u);
    case ValueKind::Float:
      return Value::from_float(value.as_float() == 0.0 ? 1.0 : 0.0);
    case ValueKind::String:
      return Value::from_string(std::string{});
    case ValueKind::Array:
      return Value::from_int(0);
    }
    break;
  default:
    break;
  }
  return Value::empty();
}


std::shared_ptr<ArrayData> require_array_data(const Value& value,
                                              std::size_t position) {
  std::shared_ptr<ArrayData> data = value.as_array();
  if (value.kind() != ValueKind::Array || !data) {
    throw ScriptError("Not array", position);
  }
  return data;
}

Value read_array_item(const std::shared_ptr<ArrayData>& data,
                      const Value& key, std::size_t position) {
  if (key.kind() == ValueKind::String) {
    const auto found = data->named.find(key.as_string());
    if (found == data->named.end()) {
      throw ScriptError("Error array. index=" + key.as_string(), position);
    }
    return found->second;
  }
  const int index = key.as_int();
  if (index < 0 || static_cast<std::size_t>(index) >= data->items.size()) {
    throw ScriptError("Error array. index=" + std::to_string(index),
                      position);
  }
  return data->items[static_cast<std::size_t>(index)];
}

Value* find_variable(Environment& environment, const std::string& name) {
  if (environment.refs != nullptr) {
    const auto found = environment.refs->find(name);
    if (found != environment.refs->end()) {
      return found->second;
    }
  }
  if (environment.locals != nullptr) {
    const auto found = environment.locals->find(name);
    if (found != environment.locals->end()) {
      return &found->second;
    }
  }
  if (environment.globals != nullptr) {
    const auto found = environment.globals->find(name);
    if (found != environment.globals->end()) {
      return &found->second;
    }
  }
  // D58: the shared scope of the mission scripts (SharedScriptVariables).  A
  // name the script does not declare lives here; the original creates the
  // cell on the first write (NamedItems, aScript.pas:2807) and a read of an
  // unknown name stays an error.
  if (environment.shared != nullptr) {
    const auto found = environment.shared->find(name);
    if (found != environment.shared->end()) {
      return &found->second;
    }
  }
  // D58: the scope constants (aScriptFun.pas:15934-16015) sit in the shared
  // scope next to the host functions, so a script reads them like a variable.
  if (environment.builtins != nullptr) {
    if (const std::int32_t* constant = environment.builtins->constant(name)) {
      return &environment.constant_slot(*constant);
    }
  }
  return nullptr;
}

Value evaluate_index(const Expr& expr, Environment& environment) {
  Value current = evaluate(*expr.left, environment);
  for (const auto& index : expr.indices) {
    const std::shared_ptr<ArrayData> data =
        require_array_data(current, expr.position);
    const Value key = evaluate(*index, environment);
    current = read_array_item(data, key, index->position);
  }
  return current;
}

Value& lvalue(const Expr& expr, Environment& environment) {
  if (expr.kind == ExprKind::Variable) {
    Value* found = find_variable(environment, expr.name);
    if (found == nullptr) {
      // D58: the original creates the missing cell in the shared scope on the
      // first write (NamedItems, source/script/aScript.pas:2807).
      if (environment.shared != nullptr) {
        return environment.shared->emplace(expr.name, Value()).first->second;
      }
      throw ScriptError("Unknown variable: " + expr.name, expr.position);
    }
    return *found;
  }
  if (expr.kind == ExprKind::Index) {
    Value* current = &lvalue(*expr.left, environment);
    for (const auto& index : expr.indices) {
      const std::shared_ptr<ArrayData> data =
          require_array_data(*current, expr.position);
      const Value key = evaluate(*index, environment);
      if (key.kind() == ValueKind::String) {
        current = &data->named[key.as_string()];
      } else {
        const int position = key.as_int();
        if (position < 0 ||
            static_cast<std::size_t>(position) >= data->items.size()) {
          throw ScriptError("Error array. index=" + std::to_string(position),
                            index->position);
        }
        current = &data->items[static_cast<std::size_t>(position)];
      }
    }
    return *current;
  }
  throw ScriptError("Invalid assignment target", expr.position);
}

} // namespace

ExprPtr parse_expression(const std::vector<Token>& tokens, std::size_t& index) {
  return parse_binary(tokens, index, 1);
}

Value evaluate(const Expr& expr, Environment& environment) {
  switch (expr.kind) {
  case ExprKind::Literal:
    return expr.literal;
  case ExprKind::Variable: {
    const Value* found = find_variable(environment, expr.name);
    if (found == nullptr) {
      throw ScriptError("Unknown variable: " + expr.name, expr.position);
    }
    return *found;
  }
  case ExprKind::Unary: {
    const Value value = evaluate(*expr.left, environment);
    return eval_unary(expr.op, value);
  }
  case ExprKind::Binary: {
    const Value left = evaluate(*expr.left, environment);
    const Value right = evaluate(*expr.right, environment);
    switch (expr.op) {
    case TokenKind::Plus:
    case TokenKind::Minus:
    case TokenKind::Star:
    case TokenKind::Slash:
      return arithmetic(expr.op, left, right, expr.position);
    case TokenKind::Percent:
      return modulo(left, right, expr.position);
    case TokenKind::Amp:
    case TokenKind::Pipe:
    case TokenKind::Caret:
    case TokenKind::ShiftLeft:
    case TokenKind::ShiftRight:
      return bitwise(expr.op, left, right);
    case TokenKind::AndAnd:
    case TokenKind::OrOr:
      return logical(expr.op, left, right);
    case TokenKind::Equal:
    case TokenKind::NotEqual:
    case TokenKind::Less:
    case TokenKind::Greater:
    case TokenKind::LessEqual:
    case TokenKind::GreaterEqual:
      return Value::from_int(compare(expr.op, left, right) ? 1 : 0);
    default:
      break;
    }
    break;
  }
  case ExprKind::Index:
    return evaluate_index(expr, environment);
  case ExprKind::Assign: {
    const Value value = evaluate(*expr.right, environment);
    Value& target = lvalue(*expr.left, environment);
    target.assign_from(value);
    return target;
  }
  case ExprKind::Call: {
    const FunctionDefinition* user_function = nullptr;
    if (environment.functions != nullptr) {
      const auto found = environment.functions->find(expr.name);
      if (found != environment.functions->end()) {
        user_function = found->second.get();
      }
    }
    if (user_function == nullptr) {
      const BuiltinFunction* function =
          environment.builtins != nullptr
              ? environment.builtins->find(expr.name)
              : nullptr;
      if (function == nullptr) {
        throw ScriptError("Not fun:" + expr.name, expr.position);
      }
      BuiltinArgumentList arguments;
      std::vector<const Expr*> write_back;
      arguments.reserve(expr.arguments.size() + 1);
      write_back.reserve(expr.arguments.size());
      arguments.push_back(Value::empty());
      for (const auto& argument : expr.arguments) {
        // TVarEC of source/script/EC_Expression.pas:71 is a class, so the
        // original hands SF_* builtins an array of references and a builtin may
        // reshape the caller's variable in place.  The argument list holds
        // values, so a variable or a subscript is passed by value and written
        // back once the builtin is done; everything else stays a plain value.
        if (argument->kind == ExprKind::Variable ||
            argument->kind == ExprKind::Index) {
          arguments.push_back(lvalue(*argument, environment));
          write_back.push_back(argument.get());
        } else {
          arguments.push_back(evaluate(*argument, environment));
          write_back.push_back(nullptr);
        }
      }
      (*function)(arguments);
      for (std::size_t position = 0; position < write_back.size();
           ++position) {
        if (write_back[position] != nullptr) {
          lvalue(*write_back[position], environment).assign_from(
              arguments[position + 1]);
        }
      }
      return arguments.empty() ? Value::empty() : arguments[0];
    }

    const auto& parameters = user_function->parameters;
    if (parameters.size() != expr.arguments.size()) {
      throw ScriptError("Count var error. fun:" + expr.name, expr.position);
    }
    std::vector<ArgumentSlot> slots(parameters.size());
    for (std::size_t i = 0; i < parameters.size(); ++i) {
      if (parameters[i].is_ref) {
        slots[i].reference = &lvalue(*expr.arguments[i], environment);
      } else {
        slots[i].value = evaluate(*expr.arguments[i], environment);
      }
    }
    FunctionCallContext context{slots,          *environment.globals,
                                *environment.builtins, *environment.functions,
                                environment.depth, environment.shared};
    return user_function->invoke(context);
  }
  }
  return Value::empty();
}

} // namespace srhd::script::detail

namespace srhd::script {

struct Expression::Impl {
  std::string source;
  detail::ExprPtr root;
};

Expression::Expression() = default;
Expression::~Expression() = default;
Expression::Expression(Expression&&) noexcept = default;
Expression& Expression::operator=(Expression&&) noexcept = default;

Expression Expression::parse(std::string source) {
  Lexer lexer(source);
  const std::vector<Token> tokens = lexer.tokenize();
  std::size_t index = 0;
  Expression expression;
  expression.impl_ = std::make_shared<Impl>();
  expression.impl_->source = source;
  expression.impl_->root = detail::parse_expression(tokens, index);
  if (tokens[index].kind != TokenKind::End) {
    throw ScriptError(std::string("Unexpected token: ") +
                          token_kind_name(tokens[index].kind),
                      tokens[index].position);
  }
  return expression;
}

Value Expression::evaluate(std::map<std::string, Value>& variables,
                           const BuiltinRegistry& builtins) const {
  if (!impl_ || !impl_->root) {
    throw ScriptError("Expression is empty");
  }
  detail::Environment environment;
  environment.globals = &variables;
  environment.builtins = &builtins;
  return detail::evaluate(*impl_->root, environment);
}

Value Expression::evaluate(const BuiltinRegistry& builtins) const {
  std::map<std::string, Value> variables;
  return evaluate(variables, builtins);
}

const std::string& Expression::source() const noexcept {
  static const std::string empty;
  return impl_ ? impl_->source : empty;
}

Value evaluate_expression(const std::string& source,
                          std::map<std::string, Value>& variables,
                          const BuiltinRegistry& builtins) {
  return Expression::parse(source).evaluate(variables, builtins);
}

} // namespace srhd::script
