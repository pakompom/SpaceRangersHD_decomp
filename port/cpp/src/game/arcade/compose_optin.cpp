#include "srhd/game/arcade/compose_optin.hpp"

#include <fstream>

namespace srhd::game::arcade {

namespace {
std::string trim(std::string value) {
  const std::size_t first = value.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) {
    return {};
  }
  const std::size_t last = value.find_last_not_of(" \t\r\n");
  return value.substr(first, last - first + 1);
}
} // namespace

bool compose_optin_enabled(const std::string& data_root,
                           const char* environment_value) {
  if (environment_value != nullptr && trim(environment_value) == "1") {
    return true;
  }
  std::ifstream marker(data_root + "/srhd-arcade-compose.txt");
  std::string line;
  while (std::getline(marker, line)) {
    if (trim(line) == "1") {
      return true;
    }
  }
  return false;
}

} // namespace srhd::game::arcade
