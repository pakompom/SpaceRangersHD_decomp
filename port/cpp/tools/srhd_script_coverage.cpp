// Coverage of the original script scope.
//
// The original registers its host functions and scope constants in one place
// (source/script/aScriptFun.pas:15934-16500).  This tool parses that file and
// compares the names with the ones the port registers, so the gap between the
// two stays visible.
//
// Usage:
//   srhd_script_coverage <aScriptFun.pas> [--list-missing]

#include "srhd/game/script_fun/script_fun.hpp"
#include "srhd/script/builtins.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <set>
#include <string>

namespace {

// The scope registrations of the original: Scope.Add('Name', value_host_function)
// and Scope.Add('Name', value_int32).
bool collect_scope(const std::string& path, std::set<std::string>& functions,
                   std::set<std::string>& constants) {
  std::ifstream input(path);
  if (!input) {
    std::cerr << "cannot open " << path << "\n";
    return false;
  }
  std::string line;
  while (std::getline(input, line)) {
    const auto open = line.find("Scope.Add('");
    if (open == std::string::npos) {
      continue;
    }
    const auto name_begin = open + 11;
    const auto name_end = line.find('\'', name_begin);
    if (name_end == std::string::npos) {
      continue;
    }
    const std::string name = line.substr(name_begin, name_end - name_begin);
    if (line.find("value_host_function", name_end) != std::string::npos) {
      functions.insert(name);
    } else if (line.find("value_int32", name_end) != std::string::npos) {
      constants.insert(name);
    }
  }
  // The weapon types are registered in a loop over the names t_Weapon1 ..
  // t_Weapon18 (source/script/aScriptFun.pas:15980), so the literal in the
  // source only carries the prefix.
  constants.erase("t_Weapon");
  for (std::size_t index = 1; index <= 18; ++index) {
    constants.insert("t_Weapon" + std::to_string(index));
  }
  return true;
}

} // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::cerr << "Usage: srhd_script_coverage <aScriptFun.pas> [--list-missing]\n";
    return 2;
  }
  std::set<std::string> functions;
  std::set<std::string> constants;
  if (!collect_scope(argv[1], functions, constants)) {
    return 1;
  }

  srhd::game::script_fun::ScriptFunState state;
  const auto builtins =
      srhd::game::script_fun::make_script_fun_builtins(state);

  std::set<std::string> port_functions;
  std::set<std::string> port_constants;
  for (const auto& entry : builtins.functions()) {
    port_functions.insert(entry.first);
  }
  for (const auto& entry : builtins.constants()) {
    port_constants.insert(entry.first);
  }

  std::set<std::string> missing_functions;
  std::set<std::string> missing_constants;
  for (const auto& name : functions) {
    if (port_functions.count(name) == 0) {
      missing_functions.insert(name);
    }
  }
  for (const auto& name : constants) {
    if (port_constants.count(name) == 0) {
      missing_constants.insert(name);
    }
  }

  std::cout << "original functions " << functions.size() << "\n";
  std::cout << "original constants " << constants.size() << "\n";
  std::cout << "port functions " << port_functions.size() << "\n";
  std::cout << "port constants " << port_constants.size() << "\n";
  std::cout << "missing functions " << missing_functions.size() << "\n";
  std::cout << "missing constants " << missing_constants.size() << "\n";

  bool list = false;
  for (int index = 2; index < argc; ++index) {
    if (std::string(argv[index]) == "--list-missing") {
      list = true;
    }
  }
  if (list) {
    for (const auto& name : missing_functions) {
      std::cout << "  fn " << name << "\n";
    }
    for (const auto& name : missing_constants) {
      std::cout << "  const " << name << "\n";
    }
  }
  return 0;
}
