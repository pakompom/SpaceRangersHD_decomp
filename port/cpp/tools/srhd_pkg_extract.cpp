// Extracts the files of a package whose path starts with a prefix into an output
// root, preserving the package-relative path.
#include "srhd/package_reader.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {
void walk(const std::vector<srhd::PackageEntry>& entries,
          const std::string& path, const std::string& prefix,
          const std::string& out_root, const srhd::PackageReader& reader,
          int& written) {
  for (const srhd::PackageEntry& entry : entries) {
    const std::string full = path.empty() ? entry.name : path + "/" + entry.name;
    if (entry.is_directory()) {
      walk(entry.children, full, prefix, out_root, reader, written);
      continue;
    }
    if (full.substr(0, prefix.size()) != prefix) {
      continue;
    }
    const std::filesystem::path target =
        std::filesystem::path(out_root) / full;
    std::filesystem::create_directories(target.parent_path());
    const std::vector<std::uint8_t> bytes = reader.read_file(full);
    std::ofstream out(target, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    ++written;
  }
}
} // namespace

int main(int argc, char** argv) {
  if (argc < 4) {
    std::fprintf(stderr, "usage: %s <package> <out_root> <path_prefix>\n", argv[0]);
    return 1;
  }
  try {
    const srhd::PackageReader reader(argv[1]);
    int written = 0;
    walk(reader.root_entries(), "", argv[3], argv[2], reader, written);
    std::printf("extracted %d files\n", written);
    return 0;
  } catch (const std::exception& error) {
    std::fprintf(stderr, "extract failed: %s\n", error.what());
    return 1;
  }
}
