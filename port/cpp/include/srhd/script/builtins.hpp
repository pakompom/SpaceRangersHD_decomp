#pragma once

#include "srhd/script/value.hpp"

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace srhd::script {

using BuiltinArgumentList = std::vector<Value>;
using BuiltinFunction = std::function<void(BuiltinArgumentList&)>;

class BuiltinRegistry {
public:
  void add(std::string name, BuiltinFunction function);
  // Registers a scope constant (aScriptFun.pas:15934-16015): a plain integer
  // the mission scripts read like a variable.  Constants are looked up by the
  // evaluator through the same name space as the functions.
  void add_constant(std::string name, std::int32_t value);
  const BuiltinFunction* find(std::string_view name) const;
  bool contains(std::string_view name) const;
  std::size_t size() const noexcept { return functions_.size(); }

  const std::map<std::string, BuiltinFunction, std::less<>>& functions() const noexcept {
    return functions_;
  }
  const std::map<std::string, std::int32_t, std::less<>>& constants() const noexcept {
    return constants_;
  }
  // The value of a scope constant, or nullptr when the name is not one.
  const std::int32_t* constant(std::string_view name) const;

private:
  std::map<std::string, BuiltinFunction, std::less<>> functions_;
  std::map<std::string, std::int32_t, std::less<>> constants_;
};

BuiltinRegistry make_default_builtins();
void register_default_builtins(BuiltinRegistry& registry);

} // namespace srhd::script
