#pragma once

#include "srhd/script/builtins.hpp"
#include "srhd/script/value.hpp"

#include <map>
#include <memory>
#include <string>

namespace srhd::script {

class Expression {
public:
  Expression();
  ~Expression();

  Expression(Expression&&) noexcept;
  Expression& operator=(Expression&&) noexcept;

  Expression(const Expression&) = delete;
  Expression& operator=(const Expression&) = delete;

  static Expression parse(std::string source);

  Value evaluate(std::map<std::string, Value>& variables,
                 const BuiltinRegistry& builtins) const;

  Value evaluate(const BuiltinRegistry& builtins) const;

  const std::string& source() const noexcept;

private:
  struct Impl;
  std::shared_ptr<Impl> impl_;
};

Value evaluate_expression(const std::string& source,
                          std::map<std::string, Value>& variables,
                          const BuiltinRegistry& builtins);

} // namespace srhd::script
