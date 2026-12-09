#include "srhd/game/script/scr.hpp"
#include "srhd/game/script_fun/script_fun.hpp"
#include "srhd/package_reader.hpp"

#include <iostream>
#include <string>

using namespace srhd;

namespace {

std::string script_text(const game::script::ScriptDefinition& definition) {
  std::string text;
  const auto append = [&text](const std::u16string& code) {
    text += game::script_fun::ToUtf8(code);
    text += '\n';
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
  return text;
}

std::vector<std::string> split_arguments(const std::string& text,
                                         std::size_t& position) {
  std::vector<std::string> arguments;
  const std::size_t open = text.find('(', position);
  if (open == std::string::npos) {
    return arguments;
  }
  std::string current;
  int depth = 0;
  bool quoted = false;
  for (std::size_t i = open + 1; i < text.size(); ++i) {
    const char c = text[i];
    if (quoted) {
      current += c;
      if (c == '\'') {
        quoted = false;
      }
      continue;
    }
    if (c == '\'') {
      quoted = true;
      current += c;
    } else if (c == '(') {
      depth++;
      current += c;
    } else if (c == ')') {
      if (depth == 0) {
        if (!current.empty()) {
          arguments.push_back(current);
        }
        position = i + 1;
        return arguments;
      }
      depth--;
      current += c;
    } else if (c == ',' && depth == 0) {
      arguments.push_back(current);
      current.clear();
    } else {
      current += c;
    }
  }
  return arguments;
}

} // namespace

int main(int argc, char** argv) {
  const char* path = argc > 1 ? argv[1] : "/tmp/pkgx/DATA/scripts.pkg";
  const std::string prefix = argc > 2 ? argv[2] : "MS_";
  PackageReader package(path);
  const PackageEntry* directory = package.find_entry("DATA/Script");
  if (directory == nullptr) {
    std::cerr << "No DATA/Script directory\n";
    return 1;
  }
  long add_two = 0;
  long add_named = 0;
  long string_index = 0;
  long delete_named = 0;
  long array_calls = 0;
  for (const auto& entry : directory->children) {
    if (entry.is_directory() || entry.name.compare(0, prefix.size(), prefix) != 0) {
      continue;
    }
    const std::string text = script_text(game::script::LoadScriptDefinition(
        package.read_file("DATA/Script/" + entry.name)));
    std::size_t position = 0;
    while ((position = text.find("ArrayAdd", position)) != std::string::npos) {
      const std::vector<std::string> arguments =
          split_arguments(text, position);
      if (arguments.size() >= 3) {
        add_named++;
      } else {
        add_two++;
      }
      array_calls++;
    }
    position = 0;
    while ((position = text.find("ArrayDelete", position)) != std::string::npos) {
      const std::vector<std::string> arguments =
          split_arguments(text, position);
      if (arguments.size() >= 2 && arguments[1].size() > 1 &&
          arguments[1].front() == '\'') {
        delete_named++;
      }
    }
    position = 0;
    while ((position = text.find('[', position)) != std::string::npos) {
      const std::size_t close = text.find(']', position);
      if (close == std::string::npos) {
        break;
      }
      const std::string key = text.substr(position + 1, close - position - 1);
      if (!key.empty() && (key.front() == '\'' || key.front() == '"')) {
        string_index++;
      }
      position = close;
    }
  }
  std::cout << "ArrayAdd two args " << add_two << '\n'
            << "ArrayAdd named " << add_named << '\n'
            << "ArrayDelete by name " << delete_named << '\n'
            << "string subscripts " << string_index << std::endl;
  return 0;
}