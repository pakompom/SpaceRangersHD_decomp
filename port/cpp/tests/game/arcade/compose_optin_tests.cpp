#include "srhd/game/arcade/compose_optin.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}
using namespace srhd::game::arcade;

void reads_environment() {
  check(compose_optin_enabled("", "1"), "\"1\" enables compose");
  check(compose_optin_enabled("", " 1\n"), "whitespace is trimmed");
  check(!compose_optin_enabled("", "0"), "\"0\" stays disabled");
  check(!compose_optin_enabled("", ""), "an empty value stays disabled");
  check(!compose_optin_enabled("", nullptr), "no value stays disabled");
}

void reads_marker() {
  const std::filesystem::path root =
      std::filesystem::temp_directory_path() / "srhd_compose_optin_test";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root);
  check(!compose_optin_enabled(root.string(), nullptr),
        "a missing marker is disabled");
  {
    std::ofstream marker(root / "srhd-arcade-compose.txt");
    marker << "0\n";
  }
  check(!compose_optin_enabled(root.string(), nullptr),
        "a zero marker is disabled");
  {
    std::ofstream marker(root / "srhd-arcade-compose.txt");
    marker << "no\n1\n";
  }
  check(compose_optin_enabled(root.string(), nullptr),
        "a one line enables compose");
  check(compose_optin_enabled(root.string(), "0"),
        "the marker enables even with an explicit zero environment");
  std::filesystem::remove_all(root);
}
} // namespace

int main() {
  reads_environment();
  reads_marker();
  if (failures == 0) {
    std::puts("compose_optin_tests: all checks passed");
    return 0;
  }
  return 1;
}
