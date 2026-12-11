#pragma once

#include "srhd/script/builtins.hpp"
#include "srhd/script/value.hpp"

#include <map>
#include <memory>
#include <string>

namespace srhd::script {

class Program {
public:
  explicit Program(std::string source);
  Program(std::string source, BuiltinRegistry builtins);
  ~Program();

  Program(Program&&) noexcept;
  Program& operator=(Program&&) noexcept;

  Program(const Program&) = delete;
  Program& operator=(const Program&) = delete;

  void run();

  const std::map<std::string, Value>& variables() const noexcept;
  std::map<std::string, Value>& variables() noexcept;

  // D58: the shared scope the mission scripts link against
  // (SharedScriptVariables, source/script/aScript.pas:2807).  A variable the
  // script does not declare is looked up here, and one it writes is stored
  // here, so the scripts of one series share their state.
  void set_shared_variables(std::map<std::string, Value>* shared) noexcept;

  bool has_variable(const std::string& name) const;
  const Value& variable(const std::string& name) const;
  Value& variable(const std::string& name);

  const std::string& source() const noexcept;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace srhd::script
