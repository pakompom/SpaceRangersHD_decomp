#pragma once

#include "srhd/resources/byte_buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace srhd::resources {

enum class DataEntryKind : std::uint8_t { kFile = 1, kSubtree = 2 };

struct DataEntry {
  std::string name;
  DataEntryKind kind = DataEntryKind::kFile;
  std::string file_name;
  std::uint32_t file_offset = 0;
  std::int32_t byte_count = -1;
  std::vector<std::unique_ptr<DataEntry>> children;
};

struct ChecksumRule {
  std::uint32_t name_crc = 0;
  std::uint32_t file_crc = 0;
  std::string encoded_name;
};

class DataIndex {
public:
  using FileReader =
      std::function<std::vector<std::uint8_t>(const std::string&)>;

  static constexpr std::uint32_t kDatSeedKey = 0xEA8F3F37u;
  static constexpr std::uint32_t kDatCrcKey1 = 0x7DB6C99Du;
  static constexpr std::uint32_t kDatCrcKey2 = 0xC83FCBF3u;

  DataIndex() = default;
  DataIndex(const DataIndex&) = delete;
  DataIndex& operator=(const DataIndex&) = delete;

  void clear() noexcept;
  void load_from_bytes(const std::vector<std::uint8_t>& bytes);
  void load_from_file(const std::string& path);
  bool checksum_ok() const noexcept { return checksum_ok_; }

  std::size_t entry_count() const noexcept;
  const std::vector<std::unique_ptr<DataEntry>>& root_entries() const noexcept {
    return roots_;
  }
  const DataEntry* find_entry(std::string_view name) const noexcept;
  const DataEntry* find_entry_by_path(std::string_view path) const noexcept;
  bool exists(std::string_view path) const noexcept;
  const std::vector<std::string>& file_names() const noexcept {
    return file_names_;
  }

  void set_file_reader(FileReader reader);
  std::vector<std::uint8_t> read_entry(const DataEntry& entry) const;
  std::vector<std::uint8_t> read_by_path(std::string_view path) const;

  static std::uint32_t checksum_name_crc(std::string_view lower_ascii_name);
  static bool verify_checksum(const std::string& file_name,
                              const std::vector<std::uint8_t>& payload,
                              const std::vector<ChecksumRule>& rules);

private:
  std::vector<std::unique_ptr<DataEntry>> load_decoded(ByteBuffer& buffer);
  const DataEntry* find_in(const std::vector<std::unique_ptr<DataEntry>>& entries,
                           std::string_view name) const noexcept;
  static std::size_t count_entries(
      const std::vector<std::unique_ptr<DataEntry>>& entries) noexcept;
  static void collect_file_names(
      const std::vector<std::unique_ptr<DataEntry>>& entries,
      std::vector<std::string>& output);

  std::vector<std::unique_ptr<DataEntry>> roots_;
  std::vector<std::string> file_names_;
  FileReader file_reader_;
  bool checksum_ok_ = true;
};

} // namespace srhd::resources
