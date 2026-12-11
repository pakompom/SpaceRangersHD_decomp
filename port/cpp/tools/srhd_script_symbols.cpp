#include "srhd/game/script/scr.hpp"
#include "srhd/game/script_fun/script_fun.hpp"
#include "srhd/package_reader.hpp"
#include "srhd/script/builtins.hpp"
#include "srhd/script/lexer.hpp"

#include <algorithm>
#include <exception>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace {

const char* const kKeywords[] = {
    "and",   "begin",  "break",   "catch",  "const",   "continue", "div",
    "else",  "end",    "exit",    "false",  "finally", "for",      "function",
    "if",    "in",     "is",      "mod",    "nil",     "not",      "or",
    "procedure", "return", "throw", "true", "try",     "var",      "while"};

bool is_keyword(const std::string& name) {
  for (const char* const keyword : kKeywords) {
    if (name == keyword) {
      return true;
    }
  }
  return false;
}

std::string container_source(const srhd::game::script::ScriptDefinition& definition) {
  std::string source;
  const auto append = [&source](const std::u16string& code) {
    source += srhd::game::script_fun::ToUtf8(code);
    source += "\n";
  };
  append(definition.init_code);
  append(definition.turn_code);
  for (const auto& state : definition.states) {
    append(state.entry_code);
    append(state.state_code);
  }
  for (const auto& dialog : definition.dialogs) {
    append(dialog.code);
  }
  for (const auto& message : definition.dialog_messages) {
    append(message.code);
  }
  for (const auto& answer : definition.dialog_answers) {
    append(answer.answer_code);
    append(answer.action_code);
  }
  return source;
}

std::vector<std::string> declared_names(
    const srhd::game::script::ScriptDefinition& definition,
    const std::string& source) {
  std::vector<std::string> names;
  for (const auto& variable : definition.shared_variables) {
    names.push_back(srhd::game::script_fun::ToUtf8(variable.name));
  }
  for (const auto& variable : definition.local_variables) {
    names.push_back(srhd::game::script_fun::ToUtf8(variable.name));
  }
  const auto tokens = srhd::script::Lexer(source).tokenize();
  for (std::size_t index = 0; index + 1 < tokens.size(); ++index) {
    if (tokens[index].kind == srhd::script::TokenKind::Identifier &&
        (tokens[index].text == "function" || tokens[index].text == "procedure") &&
        tokens[index + 1].kind == srhd::script::TokenKind::Identifier) {
      names.push_back(tokens[index + 1].text);
    }
  }
  // D58: a script variable the container never declared explicitly is created
  // by the first assignment - the original's NamedItems creates a missing
  // cell (source/script/EC_Expression.pas:197).  So `name = value` declares
  // `name` just as a `var name` line would.
  for (std::size_t index = 0; index + 1 < tokens.size(); ++index) {
    if (tokens[index].kind != srhd::script::TokenKind::Identifier) {
      continue;
    }
    const bool followed_by_assign = tokens[index + 1].kind ==
                                    srhd::script::TokenKind::Assign;
    const bool preceded_by_assign =
        index > 0 && tokens[index - 1].kind == srhd::script::TokenKind::Assign;
    if (followed_by_assign || preceded_by_assign) {
      names.push_back(tokens[index].text);
    }
  }
  return names;
}

} // namespace

int main(int argc, char** argv) {
  const std::string prefix = argc == 3 ? argv[2] : "";
  if (argc != 2 && argc != 3) {
    std::cerr << "Usage: srhd_script_symbols <scripts.pkg> [name-prefix]\n";
    return 2;
  }

  try {
    const srhd::PackageReader package(argv[1]);
    srhd::game::script_fun::ScriptFunState empty_state;
    const auto builtins =
        srhd::game::script_fun::make_script_fun_builtins(empty_state);

    const srhd::PackageEntry* directory = package.find_entry("DATA/Script");
    if (directory == nullptr) {
      std::cerr << "No DATA/Script directory\n";
      return 1;
    }
    std::vector<const srhd::PackageEntry*> files;
    for (const auto& entry : directory->children) {
      if (!entry.is_directory() &&
          entry.name.compare(0, prefix.size(), prefix) == 0) {
        files.push_back(&entry);
      }
    }
    std::sort(files.begin(), files.end(),
              [](const srhd::PackageEntry* left,
                 const srhd::PackageEntry* right) {
                return left->name < right->name;
              });

    std::map<std::string, std::size_t> missing_functions;
    std::map<std::string, std::size_t> missing_variables;
    std::size_t containers = 0;
    // D58: the mission scripts of one series share their scope, so a variable
    // the first script declares is visible to the next one (the original
    // links every script against GlobalScriptVariables and
    // SharedScriptVariables, source/script/aScript.pas:1207,2807).  The
    // analyzer therefore collects the declarations of all containers first.
    std::vector<std::string> series_names;
    std::vector<std::pair<const srhd::PackageEntry*, std::string>> sources;
    for (const auto* file : files) {
      const auto definition = srhd::game::script::LoadScriptDefinition(
          package.read_file("DATA/Script/" + file->name));
      const auto source = container_source(definition);
      const auto declared = declared_names(definition, source);
      series_names.insert(series_names.end(), declared.begin(), declared.end());
      sources.emplace_back(file, source);
      ++containers;
    }

    for (const auto& [file, source] : sources) {
      const auto& declared = series_names;
      const auto tokens = srhd::script::Lexer(source).tokenize();
      for (std::size_t index = 0; index < tokens.size(); ++index) {
        if (tokens[index].kind != srhd::script::TokenKind::Identifier) {
          continue;
        }
        const auto& name = tokens[index].text;
        if (is_keyword(name)) {
          continue;
        }
        const bool called = index + 1 < tokens.size() &&
                            tokens[index + 1].kind == srhd::script::TokenKind::LParen;
        const bool known =
            std::find(declared.begin(), declared.end(), name) != declared.end() ||
            builtins.contains(name);
        if (known) {
          continue;
        }
        if (called) {
          ++missing_functions[name];
        } else if (!is_keyword(name)) {
          ++missing_variables[name];
        }
      }
    }

    std::cout << "containers " << containers << "\n";
    std::cout << "missing functions " << missing_functions.size() << "\n";
    for (const auto& entry : missing_functions) {
      std::cout << "  " << entry.first << " " << entry.second << "\n";
    }
    std::cout << "missing variables " << missing_variables.size() << "\n";
    for (const auto& entry : missing_variables) {
      std::cout << "  " << entry.first << " " << entry.second << "\n";
    }
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "error: " << error.what() << '\n';
    return 1;
  }
}