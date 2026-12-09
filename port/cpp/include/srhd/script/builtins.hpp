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
  const BuiltinFunction* find(std::string_view name) const;
  bool contains(std::string_view name) const;
  std::size_t size() const noexcept { return functions_.size(); }

  const std::map<std::string, BuiltinFunction, std::less<>>& functions() const noexcept {
    return functions_;
  }

private:
  std::map<std::string, BuiltinFunction, std::less<>> functions_;
};

BuiltinRegistry make_default_builtins();
void register_default_builtins(BuiltinRegistry& registry);

} // namespace srhd::script
