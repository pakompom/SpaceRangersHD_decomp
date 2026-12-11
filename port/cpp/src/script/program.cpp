#include "srhd/script/program.hpp"

#include "expression_internal.hpp"
#include "srhd/script/error.hpp"
#include "srhd/script/lexer.hpp"
#include "srhd/script/value.hpp"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace srhd::script {
namespace {

enum class StatementKind {
  Empty,
  Block,
  Declaration,
  Expression,
  If,
  While,
  For,
  Break,
  Continue,
  Exit,
  Try,
  Throw,
};

struct Declaration {
  std::string name;
  ValueKind kind = ValueKind::Empty;
  detail::ExprPtr initializer;
};

struct Statement;
using StatementPtr = std::unique_ptr<Statement>;

struct Statement {
  StatementKind kind = StatementKind::Empty;
  std::size_t position = 0;
  std::vector<StatementPtr> statements;
  std::vector<Declaration> declarations;
  detail::ExprPtr expression;
  StatementPtr then_branch;
  StatementPtr else_branch;
  StatementPtr catch_branch;
  StatementPtr finally_branch;
  std::string catch_name;
  StatementPtr initializer;
  std::vector<detail::ExprPtr> initializer_expressions;
  std::vector<detail::ExprPtr> step_expressions;
};

struct FunctionImpl {
  std::string name;
  std::shared_ptr<detail::FunctionDefinition> definition;
  std::vector<StatementPtr> body;
  std::vector<std::pair<std::string, ValueKind>> locals;
};

bool is_type_name(const std::string& text) {
  return text == "int" || text == "dword" || text == "float" ||
         text == "str" || text == "array";
}

ValueKind kind_for_type(const std::string& text) {
  if (text == "int") {
    return ValueKind::Int;
  }
  if (text == "dword") {
    return ValueKind::Dword;
  }
  if (text == "float") {
    return ValueKind::Float;
  }
  if (text == "array") {
    return ValueKind::Array;
  }
  return ValueKind::String;
}

class Parser {
public:
  explicit Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

  std::vector<StatementPtr> parse_program() {
    std::vector<StatementPtr> statements;
    while (current().kind != TokenKind::End) {
      statements.push_back(parse_statement());
    }
    return statements;
  }

  std::vector<std::pair<std::string, ValueKind>> take_declarations() {
    return std::move(declarations_);
  }

  std::vector<std::unique_ptr<FunctionImpl>> take_functions() {
    return std::move(functions_);
  }

private:
  void note_name(const std::string& name, std::size_t position) {
    if (!current_names_->insert(name).second) {
      throw ScriptError("Duplicate variable: " + name, position);
    }
  }

  void declare_variable(const std::string& name, ValueKind kind) {
    if (current_function_ != nullptr) {
      current_function_->locals.emplace_back(name, kind);
    } else {
      declarations_.emplace_back(name, kind);
    }
  }

  const Token& current() const { return tokens_[index_]; }

  const Token& peek(std::size_t offset) const {
    const std::size_t target = index_ + offset;
    return target < tokens_.size() ? tokens_[target]
                                   : tokens_[tokens_.size() - 1];
  }

  void advance() {
    if (index_ + 1 < tokens_.size()) {
      ++index_;
    }
  }

  void expect(TokenKind kind, const std::string& message) {
    if (current().kind != kind) {
      throw ScriptError(message, current().position);
    }
    advance();
  }

  bool is_keyword(const char* keyword) const {
    return current().kind == TokenKind::Identifier &&
           current().text == keyword;
  }

  StatementPtr make_statement(StatementKind kind, std::size_t position) {
    auto statement = std::make_unique<Statement>();
    statement->kind = kind;
    statement->position = position;
    return statement;
  }

  StatementPtr parse_statement() {
    if (current().kind == TokenKind::Semicolon) {
      const std::size_t position = current().position;
      advance();
      return make_statement(StatementKind::Empty, position);
    }

    if (current().kind == TokenKind::LBrace) {
      return parse_block();
    }

    if (current().kind == TokenKind::Identifier) {
      if (current().text == "if") {
        return parse_if();
      }
      if (current().text == "while") {
        return parse_while();
      }
      if (current().text == "for") {
        return parse_for();
      }
      if (current().text == "break") {
        return parse_flow(StatementKind::Break);
      }
      if (current().text == "continue") {
        return parse_flow(StatementKind::Continue);
      }
      if (current().text == "exit") {
        return parse_flow(StatementKind::Exit);
      }
      if (current().text == "function") {
        return parse_function();
      }
      if (current().text == "try") {
        return parse_try();
      }
      if (current().text == "throw") {
        return parse_throw();
      }
      if (is_type_name(current().text) &&
          peek(1).kind == TokenKind::Identifier) {
        return parse_declaration();
      }
    }

    return parse_expression_statement();
  }

  StatementPtr parse_block() {
    const std::size_t position = current().position;
    expect(TokenKind::LBrace, "Expected '{'");
    auto block = make_statement(StatementKind::Block, position);
    while (current().kind != TokenKind::RBrace) {
      if (current().kind == TokenKind::End) {
        throw ScriptError("Unterminated block", position);
      }
      block->statements.push_back(parse_statement());
    }
    advance();
    return block;
  }

  StatementPtr parse_if() {
    const std::size_t position = current().position;
    advance();
    expect(TokenKind::LParen, "Expected '(' after if");
    detail::ExprPtr condition = detail::parse_expression(tokens_, index_);
    expect(TokenKind::RParen, "Expected ')' after if condition");
    StatementPtr then_branch = parse_statement();
    StatementPtr else_branch;
    if (is_keyword("else")) {
      advance();
      else_branch = parse_statement();
    }
    auto statement = make_statement(StatementKind::If, position);
    statement->expression = std::move(condition);
    statement->then_branch = std::move(then_branch);
    statement->else_branch = std::move(else_branch);
    return statement;
  }

  StatementPtr parse_while() {
    const std::size_t position = current().position;
    advance();
    expect(TokenKind::LParen, "Expected '(' after while");
    detail::ExprPtr condition = detail::parse_expression(tokens_, index_);
    expect(TokenKind::RParen, "Expected ')' after while condition");
    ++loop_depth_;
    StatementPtr body = parse_statement();
    --loop_depth_;
    auto statement = make_statement(StatementKind::While, position);
    statement->expression = std::move(condition);
    statement->then_branch = std::move(body);
    return statement;
  }

  StatementPtr parse_for() {
    const std::size_t position = current().position;
    advance();
    expect(TokenKind::LParen, "Expected '(' after for");
    auto statement = make_statement(StatementKind::For, position);

    if (current().kind == TokenKind::Semicolon) {
      advance();
    } else if (is_type_name(current().text) &&
               peek(1).kind == TokenKind::Identifier) {
      statement->initializer = parse_declaration();
    } else {
      while (true) {
        statement->initializer_expressions.push_back(
            detail::parse_expression(tokens_, index_));
        if (current().kind == TokenKind::Comma) {
          advance();
          continue;
        }
        break;
      }
      expect(TokenKind::Semicolon,
             "Expected ';' after for initializer");
    }

    if (current().kind != TokenKind::Semicolon) {
      statement->expression = detail::parse_expression(tokens_, index_);
    }
    expect(TokenKind::Semicolon, "Expected ';' after for condition");

    if (current().kind != TokenKind::RParen) {
      while (true) {
        statement->step_expressions.push_back(
            detail::parse_expression(tokens_, index_));
        if (current().kind == TokenKind::Comma) {
          advance();
          continue;
        }
        break;
      }
    }
    expect(TokenKind::RParen, "Expected ')' after for step");

    ++loop_depth_;
    statement->then_branch = parse_statement();
    --loop_depth_;
    return statement;
  }

  StatementPtr parse_flow(StatementKind kind) {
    const std::size_t position = current().position;
    if ((kind == StatementKind::Break || kind == StatementKind::Continue) &&
        loop_depth_ == 0) {
      throw ScriptError(kind == StatementKind::Break
                            ? "break outside loop"
                            : "continue outside loop",
                        position);
    }
    advance();
    expect(TokenKind::Semicolon, "Expected ';'");
    return make_statement(kind, position);
  }

  StatementPtr parse_function() {
    const std::size_t position = current().position;
    advance();
    if (current().kind != TokenKind::Identifier) {
      throw ScriptError("Expected function name", current().position);
    }
    const std::string name = current().text;
    advance();

    auto function = std::make_unique<FunctionImpl>();
    function->name = name;
    function->definition = std::make_shared<detail::FunctionDefinition>();
    function->definition->name = name;

    expect(TokenKind::LParen, "Expected '(' after function name");

    std::set<std::string> names;
    names.insert("result");

    if (current().kind != TokenKind::RParen) {
      while (true) {
        if (current().kind != TokenKind::Identifier) {
          throw ScriptError("Expected parameter name", current().position);
        }
        std::string parameter_name = current().text;
        ValueKind kind = ValueKind::Empty;
        bool is_ref = false;
        const std::size_t parameter_position = current().position;

        const bool type_word = parameter_name == "int" ||
                               parameter_name == "dword" ||
                               parameter_name == "float" ||
                               parameter_name == "str" ||
                               parameter_name == "array" ||
                               parameter_name == "ref" ||
                               parameter_name == "unknown";
        if (type_word && peek(1).kind == TokenKind::Identifier) {
          if (parameter_name == "ref") {
            is_ref = true;
          } else if (parameter_name != "unknown") {
            kind = kind_for_type(parameter_name);
          }
          advance();
          if (current().kind != TokenKind::Identifier) {
            throw ScriptError("Expected parameter name", current().position);
          }
          parameter_name = current().text;
        }
        advance();

        if (!names.insert(parameter_name).second) {
          throw ScriptError("Duplicate variable: " + parameter_name,
                            parameter_position);
        }
        if (current().kind == TokenKind::Assign) {
          throw ScriptError("Default parameters are not supported",
                            current().position);
        }

        detail::FunctionParameter parameter;
        parameter.name = parameter_name;
        parameter.kind = kind;
        parameter.is_ref = is_ref;
        function->definition->parameters.push_back(std::move(parameter));

        if (current().kind == TokenKind::Comma) {
          advance();
          continue;
        }
        break;
      }
    }
    expect(TokenKind::RParen, "Expected ')' after parameters");

    FunctionImpl* saved_function = current_function_;
    std::set<std::string>* saved_names = current_names_;
    const int saved_loop_depth = loop_depth_;

    current_function_ = function.get();
    current_names_ = &names;
    loop_depth_ = 0;

    StatementPtr body = parse_block();
    function->body = std::move(body->statements);

    current_function_ = saved_function;
    current_names_ = saved_names;
    loop_depth_ = saved_loop_depth;

    functions_.push_back(std::move(function));
    return make_statement(StatementKind::Empty, position);
  }

  StatementPtr parse_try() {
    const std::size_t position = current().position;
    advance();
    auto statement = make_statement(StatementKind::Try, position);
    statement->then_branch = parse_statement();

    if (is_keyword("catch")) {
      advance();
      if (current().kind == TokenKind::LParen) {
        advance();
        if (current().kind != TokenKind::Identifier) {
          throw ScriptError("Expected catch variable", current().position);
        }
        statement->catch_name = current().text;
        if (current_names_->insert(statement->catch_name).second) {
          declare_variable(statement->catch_name, ValueKind::Empty);
        }
        advance();
        expect(TokenKind::RParen, "Expected ')' after catch variable");
      }
      statement->catch_branch = parse_statement();
    }

    if (is_keyword("finally")) {
      advance();
      statement->finally_branch = parse_statement();
    }

    if (!statement->catch_branch && !statement->finally_branch) {
      throw ScriptError("Expected catch or finally", current().position);
    }
    return statement;
  }

  StatementPtr parse_throw() {
    const std::size_t position = current().position;
    advance();
    auto statement = make_statement(StatementKind::Throw, position);
    if (current().kind != TokenKind::Semicolon) {
      statement->expression = detail::parse_expression(tokens_, index_);
    }
    expect(TokenKind::Semicolon, "Expected ';' after throw");
    return statement;
  }

  StatementPtr parse_declaration() {
    const std::size_t position = current().position;
    const ValueKind kind = kind_for_type(current().text);
    advance();

    auto statement = make_statement(StatementKind::Declaration, position);
    while (true) {
      if (current().kind != TokenKind::Identifier) {
        throw ScriptError("Expected variable name", current().position);
      }
      const std::string name = current().text;
      const std::size_t name_position = current().position;
      note_name(name, name_position);
      declare_variable(name, kind);
      advance();

      Declaration declaration;
      declaration.name = name;
      declaration.kind = kind;
      if (current().kind == TokenKind::Assign) {
        advance();
        declaration.initializer = detail::parse_expression(tokens_, index_);
      }
      statement->declarations.push_back(std::move(declaration));

      if (current().kind == TokenKind::Comma) {
        advance();
        continue;
      }
      break;
    }

    expect(TokenKind::Semicolon, "Expected ';' after declaration");
    return statement;
  }

  StatementPtr parse_expression_statement() {
    const std::size_t position = current().position;
    auto statement = make_statement(StatementKind::Expression, position);
    statement->expression = detail::parse_expression(tokens_, index_);
    expect(TokenKind::Semicolon, "Expected ';'");
    return statement;
  }

  std::vector<Token> tokens_;
  std::size_t index_ = 0;
  int loop_depth_ = 0;
  std::set<std::string> declared_names_;
  std::set<std::string>* current_names_ = &declared_names_;
  std::vector<std::pair<std::string, ValueKind>> declarations_;
  std::vector<std::unique_ptr<FunctionImpl>> functions_;
  FunctionImpl* current_function_ = nullptr;
};

enum class Flow {
  Normal,
  Break,
  Continue,
  Exit,
};

struct ScriptThrow {
  Value value;
};

struct Runtime {
  detail::Environment& environment;
};

Value* resolve_variable(detail::Environment& environment,
                        const std::string& name) {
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
  return nullptr;
}

Flow execute(const Statement& statement, Runtime& runtime);
Flow execute_try(const Statement& statement, Runtime& runtime);

Flow execute_block(const std::vector<StatementPtr>& statements,
                   Runtime& runtime) {
  for (const auto& statement : statements) {
    const Flow flow = execute(*statement, runtime);
    if (flow != Flow::Normal) {
      return flow;
    }
  }
  return Flow::Normal;
}

Flow execute(const Statement& statement, Runtime& runtime) {
  switch (statement.kind) {
  case StatementKind::Empty:
    return Flow::Normal;
  case StatementKind::Block:
    return execute_block(statement.statements, runtime);
  case StatementKind::Declaration:
    for (const Declaration& declaration : statement.declarations) {
      if (!declaration.initializer) {
        continue;
      }
      const Value value = detail::evaluate(*declaration.initializer,
                                           runtime.environment);
      Value* target = resolve_variable(runtime.environment, declaration.name);
      if (target != nullptr) {
        target->assign_from(value);
      }
    }
    return Flow::Normal;
  case StatementKind::Expression:
    detail::evaluate(*statement.expression, runtime.environment);
    return Flow::Normal;
  case StatementKind::If: {
    const Value condition =
        detail::evaluate(*statement.expression, runtime.environment);
    if (condition.truthy()) {
      return statement.then_branch ? execute(*statement.then_branch, runtime)
                                   : Flow::Normal;
    }
    return statement.else_branch ? execute(*statement.else_branch, runtime)
                                 : Flow::Normal;
  }
  case StatementKind::While:
    while (true) {
      const Value condition =
          detail::evaluate(*statement.expression, runtime.environment);
      if (!condition.truthy()) {
        break;
      }
      if (!statement.then_branch) {
        break;
      }
      const Flow flow = execute(*statement.then_branch, runtime);
      if (flow == Flow::Break) {
        break;
      }
      if (flow == Flow::Exit) {
        return Flow::Exit;
      }
    }
    return Flow::Normal;
  case StatementKind::For: {
    if (statement.initializer) {
      const Flow flow = execute(*statement.initializer, runtime);
      if (flow != Flow::Normal) {
        return flow;
      }
    }
    for (const auto& expression : statement.initializer_expressions) {
      detail::evaluate(*expression, runtime.environment);
    }
    while (true) {
      if (statement.expression) {
        const Value condition =
            detail::evaluate(*statement.expression, runtime.environment);
        if (!condition.truthy()) {
          break;
        }
      }
      if (statement.then_branch) {
        const Flow flow = execute(*statement.then_branch, runtime);
        if (flow == Flow::Break) {
          break;
        }
        if (flow == Flow::Exit) {
          return Flow::Exit;
        }
      }
      for (const auto& expression : statement.step_expressions) {
        detail::evaluate(*expression, runtime.environment);
      }
    }
    return Flow::Normal;
  }
  case StatementKind::Break:
    return Flow::Break;
  case StatementKind::Continue:
    return Flow::Continue;
  case StatementKind::Exit:
    return Flow::Exit;
  case StatementKind::Try:
    return execute_try(statement, runtime);
  case StatementKind::Throw: {
    Value value = Value::empty();
    if (statement.expression) {
      value = detail::evaluate(*statement.expression, runtime.environment);
    }
    throw ScriptThrow{std::move(value)};
  }
  }
  return Flow::Normal;
}

Flow execute_try(const Statement& statement, Runtime& runtime) {
  const bool has_catch = statement.catch_branch != nullptr;
  const bool has_finally = statement.finally_branch != nullptr;

  bool pending = false;
  Value pending_value;
  Flow flow = Flow::Normal;

  try {
    if (statement.then_branch) {
      flow = execute(*statement.then_branch, runtime);
    }
  } catch (ScriptThrow& thrown) {
    pending = true;
    pending_value = thrown.value;
  } catch (...) {
    if (has_finally) {
      execute(*statement.finally_branch, runtime);
    }
    throw;
  }

  if (pending && has_catch) {
    if (!statement.catch_name.empty()) {
      Value* slot = resolve_variable(runtime.environment,
                                     statement.catch_name);
      if (slot == nullptr) {
        if (runtime.environment.locals != nullptr) {
          slot = &(*runtime.environment.locals)[statement.catch_name];
        } else {
          slot = &(*runtime.environment.globals)[statement.catch_name];
        }
      }
      slot->assign_from(pending_value);
    }
    pending = false;
    try {
      if (statement.catch_branch) {
        flow = execute(*statement.catch_branch, runtime);
      }
    } catch (ScriptThrow& thrown) {
      pending = true;
      pending_value = thrown.value;
    } catch (...) {
      if (has_finally) {
        execute(*statement.finally_branch, runtime);
      }
      throw;
    }
  }

  if (has_finally) {
    const Flow finally_flow = execute(*statement.finally_branch, runtime);
    if (finally_flow != Flow::Normal) {
      return finally_flow;
    }
  }

  if (pending) {
    throw ScriptThrow{std::move(pending_value)};
  }
  return flow;
}

Value invoke_function(FunctionImpl& function,
                      detail::FunctionCallContext& context) {
  if (context.depth > 1024) {
    throw ScriptError("Recursion limit exceeded");
  }

  std::map<std::string, Value> locals;
  std::map<std::string, Value*> refs;

  const auto& parameters = function.definition->parameters;
  for (std::size_t i = 0; i < parameters.size(); ++i) {
    const detail::FunctionParameter& parameter = parameters[i];
    if (parameter.is_ref) {
      Value* reference = context.arguments[i].reference;
      if (reference == nullptr) {
        throw ScriptError("Reference argument required: " + parameter.name);
      }
      refs.emplace(parameter.name, reference);
    } else {
      Value slot = Value::zero_of(parameter.kind);
      slot.assign_from(context.arguments[i].value);
      locals.emplace(parameter.name, std::move(slot));
    }
  }

  locals.emplace("result", Value::empty());
  for (const auto& declared : function.locals) {
    locals.emplace(declared.first, Value::zero_of(declared.second));
  }

  detail::Environment environment;
  environment.globals = &context.globals;
  environment.locals = &locals;
  environment.refs = &refs;
  environment.shared = context.shared;
  environment.functions = &context.functions;
  environment.builtins = &context.builtins;
  environment.depth = context.depth + 1;

  Runtime runtime{environment};
  const Flow flow = execute_block(function.body, runtime);
  if (flow == Flow::Break || flow == Flow::Continue) {
    throw ScriptError("Loop control outside loop");
  }

  const auto found = locals.find("result");
  return found == locals.end() ? Value::empty() : found->second;
}

} // namespace

struct Program::Impl {
  std::string source;
  BuiltinRegistry builtins;
  std::vector<StatementPtr> statements;
  std::vector<std::pair<std::string, ValueKind>> declarations;
  detail::FunctionTable functions;
  std::vector<std::unique_ptr<FunctionImpl>> function_storage;
  std::map<std::string, Value> variables;
  // D58: the shared scope of the mission scripts (SharedScriptVariables).
  std::map<std::string, Value>* shared = nullptr;
};

Program::Program(std::string source)
    : Program(std::move(source), make_default_builtins()) {}

Program::Program(std::string source, BuiltinRegistry builtins) {
  impl_ = std::make_unique<Impl>();
  impl_->source = std::move(source);
  impl_->builtins = std::move(builtins);

  Lexer lexer(impl_->source);
  Parser parser(lexer.tokenize());
  impl_->statements = parser.parse_program();
  impl_->declarations = parser.take_declarations();

  auto functions = parser.take_functions();
  for (auto& function : functions) {
    FunctionImpl* raw = function.get();
    raw->definition->invoke = [raw](detail::FunctionCallContext& context) {
      return invoke_function(*raw, context);
    };
    impl_->functions[raw->name] = raw->definition;
    impl_->function_storage.push_back(std::move(function));
  }

  for (const auto& declared : impl_->declarations) {
    impl_->variables.emplace(declared.first, Value::zero_of(declared.second));
  }
}

Program::~Program() = default;
Program::Program(Program&&) noexcept = default;
Program& Program::operator=(Program&&) noexcept = default;

void Program::run() {
  if (!impl_) {
    return;
  }
  for (const auto& declared : impl_->declarations) {
    impl_->variables[declared.first] = Value::zero_of(declared.second);
  }
  detail::Environment environment;
  environment.globals = &impl_->variables;
  environment.shared = impl_->shared;
  environment.functions = &impl_->functions;
  environment.builtins = &impl_->builtins;
  environment.depth = 0;
  Runtime runtime{environment};
  Flow flow = Flow::Normal;
  try {
    flow = execute_block(impl_->statements, runtime);
  } catch (const ScriptThrow& thrown) {
    throw ScriptError("Exception: " + thrown.value.as_string());
  }
  if (flow == Flow::Break || flow == Flow::Continue) {
    throw ScriptError("Loop control outside loop");
  }
}

const std::map<std::string, Value>& Program::variables() const noexcept {
  static const std::map<std::string, Value> empty;
  return impl_ ? impl_->variables : empty;
}

std::map<std::string, Value>& Program::variables() noexcept {
  static std::map<std::string, Value> empty;
  return impl_ ? impl_->variables : empty;
}

void Program::set_shared_variables(std::map<std::string, Value>* shared) noexcept {
  if (impl_) {
    impl_->shared = shared;
  }
}

bool Program::has_variable(const std::string& name) const {
  return impl_ && impl_->variables.find(name) != impl_->variables.end();
}

const Value& Program::variable(const std::string& name) const {
  if (!impl_) {
    throw ScriptError("Unknown variable: " + name);
  }
  const auto found = impl_->variables.find(name);
  if (found == impl_->variables.end()) {
    throw ScriptError("Unknown variable: " + name);
  }
  return found->second;
}

Value& Program::variable(const std::string& name) {
  if (!impl_) {
    throw ScriptError("Unknown variable: " + name);
  }
  const auto found = impl_->variables.find(name);
  if (found == impl_->variables.end()) {
    throw ScriptError("Unknown variable: " + name);
  }
  return found->second;
}

const std::string& Program::source() const noexcept {
  static const std::string empty;
  return impl_ ? impl_->source : empty;
}

} // namespace srhd::script
