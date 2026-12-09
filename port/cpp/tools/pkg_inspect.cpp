#include "srhd/package_reader.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

void print_entries(const std::vector<srhd::PackageEntry>& entries,
                   const std::string& prefix) {
  for (const auto& entry : entries) {
    const auto path =
        prefix.empty() ? entry.name : prefix + "/" + entry.name;
    std::cout << path;
    if (entry.is_directory()) {
      std::cout << "/\n";
      print_entries(entry.children, path);
    } else {
      std::cout << " (" << entry.data_size << " bytes, kind " << entry.kind
                << ")\n";
    }
  }
}

} // namespace

int main(int argc, char** argv) {
  if (argc != 2 && argc != 3) {
    std::cerr << "Usage: srhd_pkg_inspect <package.pkg> [entry/path]\n";
    return 2;
  }

  try {
    const srhd::PackageReader package(argv[1]);
    if (argc == 2) {
      print_entries(package.root_entries(), "");
      return 0;
    }

    const auto data = package.read_file(argv[2]);
    std::cout << argv[2] << ": " << data.size() << " decoded bytes";
    const auto preview_size = std::min<std::size_t>(data.size(), 16);
    if (preview_size != 0) {
      std::cout << ", header=" << std::hex << std::setfill('0');
      for (std::size_t index = 0; index < preview_size; ++index) {
        std::cout << (index == 0 ? "" : " ") << std::setw(2)
                  << static_cast<unsigned>(data[index]);
      }
    }
    std::cout << '\n';
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "Package error: " << error.what() << '\n';
    return 1;
  }
}
