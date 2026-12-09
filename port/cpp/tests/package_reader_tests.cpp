#include "srhd/package_reader.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#include <zlib.h>

namespace {

constexpr std::uint32_t kRecordSize = 0x9e;
constexpr std::uint32_t kBlockSize = 1u << 16;
constexpr std::uint32_t kRootOffset = 4;

using EntryRecord = std::array<std::uint8_t, kRecordSize>;

void append_u32(std::vector<std::uint8_t>& output, std::uint32_t value) {
  output.push_back(static_cast<std::uint8_t>(value));
  output.push_back(static_cast<std::uint8_t>(value >> 8));
  output.push_back(static_cast<std::uint8_t>(value >> 16));
  output.push_back(static_cast<std::uint8_t>(value >> 24));
}

template <typename Bytes>
void write_u32(Bytes& output, std::size_t offset, std::uint32_t value) {
  output[offset] = static_cast<std::uint8_t>(value);
  output[offset + 1] = static_cast<std::uint8_t>(value >> 8);
  output[offset + 2] = static_cast<std::uint8_t>(value >> 16);
  output[offset + 3] = static_cast<std::uint8_t>(value >> 24);
}

template <typename Bytes>
void set_name(Bytes& output, std::size_t offset, const std::string& name) {
  std::copy(name.begin(), name.end(), output.begin() + offset);
}

std::vector<std::uint8_t> compress_block(const std::uint8_t* data,
                                         std::size_t size) {
  uLongf compressed_size = compressBound(static_cast<uLong>(size));
  std::vector<std::uint8_t> compressed(compressed_size);
  const int result =
      compress2(compressed.data(), &compressed_size, data,
                static_cast<uLong>(size), Z_DEFAULT_COMPRESSION);
  if (result != Z_OK) {
    throw std::runtime_error("compress2 failed in test fixture");
  }
  compressed.resize(compressed_size);

  std::vector<std::uint8_t> block{'Z', 'L', '0', '2'};
  append_u32(block, static_cast<std::uint32_t>(size));
  block.insert(block.end(), compressed.begin(), compressed.end());
  return block;
}

struct EntrySpec {
  std::string name;
  std::uint32_t stored_size = 0;
  std::uint32_t data_size = 0;
  std::uint32_t kind = 1;
  std::uint32_t flags = 0;
  int folder_index = -1;
  std::optional<std::uint32_t> target_override;
  std::vector<std::uint8_t> payload;
  std::uint32_t target_offset = 0;
};

std::vector<std::uint8_t> make_custom_package(
    const std::vector<std::vector<EntrySpec>>& folders) {
  std::vector<std::uint32_t> folder_offsets;
  std::uint32_t cursor = kRootOffset;
  for (const auto& folder : folders) {
    folder_offsets.push_back(cursor);
    cursor += 12u + static_cast<std::uint32_t>(folder.size()) * kRecordSize;
  }

  auto layout = folders;
  for (auto& folder : layout) {
    for (auto& spec : folder) {
      if (spec.folder_index >= 0 &&
          static_cast<std::size_t>(spec.folder_index) < folder_offsets.size()) {
        spec.target_offset = folder_offsets[spec.folder_index];
      } else if (!spec.payload.empty()) {
        spec.target_offset = cursor - 4;
        cursor += static_cast<std::uint32_t>(spec.payload.size());
      }
    }
  }

  std::vector<std::uint8_t> output;
  append_u32(output, kRootOffset);
  for (const auto& folder : layout) {
    const auto count = static_cast<std::uint32_t>(folder.size());
    append_u32(output, 12u + count * kRecordSize);
    append_u32(output, count);
    append_u32(output, kRecordSize);
    for (const auto& spec : folder) {
      EntryRecord record{};
      write_u32(record, 0, spec.stored_size);
      write_u32(record, 4, spec.data_size);
      set_name(record, 0x47, spec.name);
      write_u32(record, 0x86, spec.kind);
      write_u32(record, 0x8a, spec.kind);
      write_u32(record, 0x8e, spec.flags);
      write_u32(record, 0x96,
                spec.target_override ? *spec.target_override
                                     : spec.target_offset);
      output.insert(output.end(), record.begin(), record.end());
    }
  }
  for (const auto& folder : layout) {
    for (const auto& spec : folder) {
      if (!spec.payload.empty()) {
        output.insert(output.end(), spec.payload.begin(), spec.payload.end());
      }
    }
  }
  return output;
}

std::vector<std::uint8_t>
make_package(const std::vector<std::uint8_t>& expected,
             bool compressed = true) {
  std::vector<std::uint8_t> payload;
  std::uint32_t stored_size = 0;
  if (compressed) {
    for (std::size_t offset = 0; offset < expected.size();
         offset += kBlockSize) {
      const auto block_size =
          std::min<std::size_t>(kBlockSize, expected.size() - offset);
      const auto block = compress_block(expected.data() + offset, block_size);
      append_u32(payload, static_cast<std::uint32_t>(block.size()));
      stored_size += 4u + static_cast<std::uint32_t>(block.size());
      payload.insert(payload.end(), block.begin(), block.end());
    }
  } else {
    payload = expected;
    stored_size = static_cast<std::uint32_t>(expected.size()) + 4;
  }

  std::vector<std::vector<EntrySpec>> folders(2);
  folders[0].push_back({"Assets", 0, 0, 3, 0, 1, std::nullopt, {}, 0});
  EntrySpec file{"Hello.bin", stored_size,
                 static_cast<std::uint32_t>(expected.size()),
                 compressed ? 2u : 1u, 0, -1, std::nullopt, payload};
  if (payload.empty()) {
    file.target_override = kRootOffset + 2 * (12 + kRecordSize) - 4;
  }
  folders[1].push_back(file);
  return make_custom_package(folders);
}

std::vector<std::uint8_t> make_folder_chain(unsigned folder_count) {
  std::vector<std::vector<EntrySpec>> folders(folder_count);
  for (unsigned index = 0; index < folder_count; ++index) {
    if (index + 1 < folder_count) {
      folders[index].push_back(
          {"D" + std::to_string(index), 0, 0, 3, 0,
           static_cast<int>(index + 1), std::nullopt, {}, 0});
    } else {
      folders[index].push_back({"end", 0, 0, 1, 0, -1, std::nullopt, {}, 0});
    }
  }
  return make_custom_package(folders);
}

std::size_t root_record_offset(std::size_t index) {
  return kRootOffset + 12 + index * kRecordSize;
}

std::size_t child_record_offset(std::size_t index) {
  return kRootOffset + 12 + kRecordSize + 12 + index * kRecordSize;
}

std::size_t two_folder_payload_offset() {
  return kRootOffset + 2 * (12 + kRecordSize);
}

std::uint64_t next_fixture_id() {
  static std::uint64_t id = 0;
  return static_cast<std::uint64_t>(
             std::chrono::steady_clock::now().time_since_epoch().count()) ^
         (++id << 32);
}

class TempPackage {
 public:
  explicit TempPackage(const std::vector<std::uint8_t>& bytes) {
    path_ = (std::filesystem::temp_directory_path() /
             ("srhd_a5_test_" + std::to_string(next_fixture_id()) + ".pkg"))
                .string();
    std::ofstream output(path_, std::ios::binary);
    output.write(reinterpret_cast<const char*>(bytes.data()),
                 static_cast<std::streamsize>(bytes.size()));
    if (!output) {
      throw std::runtime_error("Could not write package test fixture");
    }
  }

  TempPackage(const TempPackage&) = delete;
  TempPackage& operator=(const TempPackage&) = delete;

  ~TempPackage() {
    std::error_code error;
    std::filesystem::remove(path_, error);
  }

  const std::string& path() const noexcept { return path_; }

 private:
  std::string path_;
};

void expect_throw(const std::function<void()>& action) {
  try {
    action();
  } catch (const std::exception&) {
    return;
  }
  throw std::runtime_error("Expected package reader to reject invalid input");
}

void expect_runtime_error(const std::function<void()>& action) {
  try {
    action();
  } catch (const std::runtime_error&) {
    return;
  } catch (const std::exception& error) {
    throw std::runtime_error(std::string("Unexpected exception: ") +
                             error.what());
  }
  throw std::runtime_error("Expected package reader to reject invalid input");
}

void test_compressed_multiblock_read() {
  std::vector<std::uint8_t> expected(kBlockSize + 123);
  for (std::size_t index = 0; index < expected.size(); ++index) {
    expected[index] = static_cast<std::uint8_t>((index * 37) & 0xff);
  }
  const TempPackage package(make_package(expected));
  const srhd::PackageReader reader(package.path());
  const auto* entry = reader.find_entry("assets\\HELLO.BIN");
  if (entry == nullptr || entry->data_size != expected.size()) {
    throw std::runtime_error("Case-insensitive package lookup failed");
  }
  if (reader.read_file("ASSETS/hello.bin") != expected) {
    throw std::runtime_error("Compressed package data did not round-trip");
  }
}

void test_invalid_record_size() {
  auto bytes = make_package({1, 2, 3});
  write_u32(bytes, kRootOffset + 8, kRecordSize - 1);
  const TempPackage package(bytes);
  expect_throw([&] { const srhd::PackageReader reader(package.path()); });
}

void test_uncompressed_read() {
  const std::vector<std::uint8_t> expected{0, 1, 0x7f, 0x80, 0xff};
  const TempPackage package(make_package(expected, false));
  const srhd::PackageReader reader(package.path());
  if (reader.read_file("Assets/Hello.bin") != expected) {
    throw std::runtime_error("Uncompressed package data did not round-trip");
  }
}

void test_empty_and_truncated_packages() {
  {
    const TempPackage package({});
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
  {
    const TempPackage package({1, 2, 3});
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
  {
    auto bytes = make_package({1, 2, 3});
    write_u32(bytes, 0, static_cast<std::uint32_t>(bytes.size()));
    const TempPackage package(bytes);
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
  {
    auto bytes = make_package({1, 2, 3});
    write_u32(bytes, 0, std::numeric_limits<std::uint32_t>::max());
    const TempPackage package(bytes);
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
  {
    const auto bytes = make_package({1, 2, 3});
    const TempPackage package(
        std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + 10));
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
  {
    const auto bytes = make_package({1, 2, 3});
    const TempPackage package(std::vector<std::uint8_t>(
        bytes.begin(), bytes.begin() + kRootOffset + 12 + 10));
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
  {
    const auto bytes = make_package({1, 2, 3});
    const TempPackage package(std::vector<std::uint8_t>(
        bytes.begin(),
        bytes.begin() + kRootOffset + 12 + kRecordSize + 6));
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
}

void test_entry_count_and_header_bounds() {
  {
    auto bytes = make_package({1, 2, 3});
    write_u32(bytes, kRootOffset + 4,
              std::numeric_limits<std::uint32_t>::max());
    const TempPackage package(bytes);
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
  {
    auto bytes = make_package({1, 2, 3});
    write_u32(bytes, kRootOffset + 4, 0x00200000);
    const TempPackage package(bytes);
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
  {
    auto bytes = make_package({1, 2, 3});
    write_u32(bytes, kRootOffset, 11);
    const TempPackage package(bytes);
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
  {
    auto bytes = make_package({1, 2, 3});
    write_u32(bytes, kRootOffset + 12 + kRecordSize + 8, 7);
    const TempPackage package(bytes);
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
}

void test_folder_cycles_and_depth() {
  {
    std::vector<std::vector<EntrySpec>> folders(1);
    folders[0].push_back({"Loop", 0, 0, 3, 0, 0, std::nullopt, {}, 0});
    const TempPackage package(make_custom_package(folders));
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
  {
    std::vector<std::vector<EntrySpec>> folders(2);
    folders[0].push_back({"A", 0, 0, 3, 0, 1, std::nullopt, {}, 0});
    folders[1].push_back({"B", 0, 0, 3, 0, 0, std::nullopt, {}, 0});
    const TempPackage package(make_custom_package(folders));
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
  {
    const TempPackage package(make_folder_chain(65));
    const srhd::PackageReader reader(package.path());
    if (reader.root_entries().empty()) {
      throw std::runtime_error("Depth-limit boundary lost the root folder");
    }
  }
  {
    const TempPackage package(make_folder_chain(66));
    expect_throw([&] { const srhd::PackageReader reader(package.path()); });
  }
}

void test_repeated_folder_offset() {
  std::vector<std::vector<EntrySpec>> folders(2);
  folders[0].push_back({"A", 0, 0, 3, 0, 1, std::nullopt, {}, 0});
  folders[0].push_back({"B", 0, 0, 3, 0, 1, std::nullopt, {}, 0});
  folders[1].push_back({"f.bin", 0, 0, 1, 0, -1, std::nullopt, {}, 0});
  const TempPackage package(make_custom_package(folders));
  const srhd::PackageReader reader(package.path());
  if (reader.find_entry("A/f.bin") == nullptr ||
      reader.find_entry("B/f.bin") == nullptr) {
    throw std::runtime_error("Shared child folder was not reachable twice");
  }
}

void test_flagged_entries() {
  {
    auto bytes = make_package({1, 2, 3});
    write_u32(bytes, child_record_offset(0) + 0x8e, 1);
    const TempPackage package(bytes);
    const srhd::PackageReader reader(package.path());
    if (reader.find_entry("Assets/Hello.bin") != nullptr) {
      throw std::runtime_error("Flagged file must not be found");
    }
    expect_throw([&] { reader.read_file("Assets/Hello.bin"); });
  }
  {
    auto bytes = make_package({1, 2, 3});
    write_u32(bytes, root_record_offset(0) + 0x8e, 1);
    write_u32(bytes, root_record_offset(0) + 0x96,
              std::numeric_limits<std::uint32_t>::max());
    const TempPackage package(bytes);
    const srhd::PackageReader reader(package.path());
    if (reader.find_entry("Assets/Hello.bin") != nullptr) {
      throw std::runtime_error("Flagged folder must not be searched");
    }
  }
}

void test_empty_and_unknown_kinds() {
  {
    const TempPackage package(make_package({}, false));
    const srhd::PackageReader reader(package.path());
    if (!reader.read_file("Assets/Hello.bin").empty()) {
      throw std::runtime_error("Empty uncompressed file is not empty");
    }
  }
  {
    const TempPackage package(make_package({}, true));
    const srhd::PackageReader reader(package.path());
    if (!reader.read_file("Assets/Hello.bin").empty()) {
      throw std::runtime_error("Empty compressed file is not empty");
    }
  }
  {
    auto bytes = make_package({1, 2, 3}, false);
    write_u32(bytes, child_record_offset(0) + 0x86, 7);
    const TempPackage package(bytes);
    const srhd::PackageReader reader(package.path());
    if (reader.find_entry("Assets/Hello.bin") == nullptr) {
      throw std::runtime_error("Unknown-kind entry was not indexed");
    }
    expect_throw([&] { reader.read_file("Assets/Hello.bin"); });
  }
  {
    const TempPackage package(make_package({1, 2, 3}));
    const srhd::PackageReader reader(package.path());
    const auto* entry = reader.find_entry("Assets");
    if (entry == nullptr || !entry->is_directory()) {
      throw std::runtime_error("Folder lookup failed");
    }
    expect_throw([&] { reader.read_file("Assets"); });
  }
  {
    auto bytes = make_package({1, 2, 3}, false);
    write_u32(bytes, child_record_offset(0) + 0x96, 0xfffffff0u);
    const TempPackage package(bytes);
    const srhd::PackageReader reader(package.path());
    expect_throw([&] { reader.read_file("Assets/Hello.bin"); });
  }
}

void test_path_separators_and_missing_paths() {
  const TempPackage package(make_package({1, 2, 3, 4, 5}, false));
  const srhd::PackageReader reader(package.path());
  const std::vector<std::string> valid_paths{
      "Assets/Hello.bin",       "assets\\HELLO.BIN",
      "//Assets\\\\/hello.bin/", "\\Assets//Hello.bin\\",
      "/Assets///Hello.bin"};
  for (const auto& path : valid_paths) {
    if (reader.find_entry(path) == nullptr) {
      throw std::runtime_error("Mixed-separator lookup failed: " + path);
    }
  }
  if (reader.read_file("//assets\\\\/hello.bin/") !=
      std::vector<std::uint8_t>({1, 2, 3, 4, 5})) {
    throw std::runtime_error("Mixed-separator read failed");
  }
  const std::vector<std::string> missing_paths{
      "", "///", "\\\\", "Missing", "Assets/Missing.gi",
      "Assets\\Hello.bin\\extra", "Assets/Hello.bin/Missing"};
  for (const auto& path : missing_paths) {
    if (reader.find_entry(path) != nullptr) {
      throw std::runtime_error("Missing path was found: " + path);
    }
  }
}

void test_compressed_block_validation() {
  const auto payload_offset = two_folder_payload_offset();

  {
    auto bytes = make_package(std::vector<std::uint8_t>(100, 0x5a));
    write_u32(bytes, payload_offset, 7);
    const TempPackage package(bytes);
    const srhd::PackageReader reader(package.path());
    expect_throw([&] { reader.read_file("Assets/Hello.bin"); });
  }
  {
    auto bytes = make_package(std::vector<std::uint8_t>(100, 0x5a));
    write_u32(bytes, payload_offset, 72113);
    const TempPackage package(bytes);
    const srhd::PackageReader reader(package.path());
    expect_throw([&] { reader.read_file("Assets/Hello.bin"); });
  }
  {
    auto bytes = make_package(std::vector<std::uint8_t>(100, 0x5a));
    write_u32(bytes, payload_offset,
              static_cast<std::uint32_t>(bytes.size()));
    const TempPackage package(bytes);
    const srhd::PackageReader reader(package.path());
    expect_throw([&] { reader.read_file("Assets/Hello.bin"); });
  }
  {
    auto bytes = make_package(std::vector<std::uint8_t>(100, 0x5a));
    bytes[payload_offset + 4] = 'X';
    const TempPackage package(bytes);
    const srhd::PackageReader reader(package.path());
    expect_throw([&] { reader.read_file("Assets/Hello.bin"); });
  }
  {
    auto bytes = make_package(std::vector<std::uint8_t>(100, 0x5a));
    write_u32(bytes, payload_offset + 8, 0);
    const TempPackage package(bytes);
    const srhd::PackageReader reader(package.path());
    expect_throw([&] { reader.read_file("Assets/Hello.bin"); });
  }
  {
    auto bytes = make_package(std::vector<std::uint8_t>(100, 0x5a));
    write_u32(bytes, payload_offset + 8, 65537);
    const TempPackage package(bytes);
    const srhd::PackageReader reader(package.path());
    expect_throw([&] { reader.read_file("Assets/Hello.bin"); });
  }
  {
    auto bytes = make_package(std::vector<std::uint8_t>(100, 0x5a));
    write_u32(bytes, payload_offset + 8, 101);
    const TempPackage package(bytes);
    const srhd::PackageReader reader(package.path());
    expect_throw([&] { reader.read_file("Assets/Hello.bin"); });
  }
  {
    auto bytes = make_package(std::vector<std::uint8_t>(100, 0x5a));
    write_u32(bytes, child_record_offset(0) + 4,
              std::numeric_limits<std::uint32_t>::max());
    const TempPackage package(bytes);
    const srhd::PackageReader reader(package.path());
    expect_runtime_error([&] { reader.read_file("Assets/Hello.bin"); });
  }
}

void test_broken_block_chain() {
  const std::vector<std::uint8_t> data(100, 0x33);
  const auto block = compress_block(data.data(), 50);
  std::vector<std::uint8_t> payload;
  append_u32(payload, static_cast<std::uint32_t>(block.size()));
  payload.insert(payload.end(), block.begin(), block.end());

  std::vector<std::vector<EntrySpec>> folders(1);
  folders[0].push_back({"short.bin", static_cast<std::uint32_t>(payload.size()),
                        100, 2, 0, -1, std::nullopt, payload});
  const TempPackage package(make_custom_package(folders));
  const srhd::PackageReader reader(package.path());
  expect_throw([&] { reader.read_file("short.bin"); });
}

} // namespace

int main() {
  test_compressed_multiblock_read();
  test_invalid_record_size();
  test_uncompressed_read();
  test_empty_and_truncated_packages();
  test_entry_count_and_header_bounds();
  test_folder_cycles_and_depth();
  test_repeated_folder_offset();
  test_flagged_entries();
  test_empty_and_unknown_kinds();
  test_path_separators_and_missing_paths();
  test_compressed_block_validation();
  test_broken_block_chain();
  return 0;
}
