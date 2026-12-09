#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace srhd {

struct PackageEntry {
  std::string name;
  std::uint32_t stored_size = 0;
  std::uint32_t data_size = 0;
  std::uint32_t kind = 0;
  std::uint32_t flags = 0;
  std::uint32_t target_offset = 0;
  std::vector<PackageEntry> children;

  bool is_directory() const noexcept { return kind == 3; }
};

class PackageReader {
public:
  explicit PackageReader(std::string package_path);

  const std::vector<PackageEntry>& root_entries() const noexcept;
  const PackageEntry* find_entry(const std::string& path) const;
  std::vector<std::uint8_t> read_file(const std::string& path) const;

private:
  std::string package_path_;
  std::uint64_t package_size_ = 0;
  std::vector<PackageEntry> root_entries_;
};

} // namespace srhd
