#include "srhd/package_reader.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <utility>

#include <zlib.h>

namespace srhd {
namespace {

constexpr std::uint32_t kFolderKind = 3;
constexpr std::uint32_t kCompressedFileKind = 2;
constexpr std::uint32_t kRecordSize = 0x9e;
constexpr std::uint32_t kCompressionBlockSize = 1u << 16;
constexpr std::uint32_t kCompressedBufferSize = 72112;
constexpr std::uint32_t kMaxFolderDepth = 64;

using EntryRecord = std::array<std::uint8_t, kRecordSize>;

bool range_within(std::uint64_t offset, std::uint64_t length,
                  std::uint64_t limit) {
  return offset <= limit && length <= limit - offset;
}

void read_exact(std::istream& input, void* destination, std::size_t size,
                const std::string& description) {
  if (size > static_cast<std::size_t>(
                 std::numeric_limits<std::streamsize>::max())) {
    throw std::runtime_error("Read size is too large: " + description);
  }
  input.read(static_cast<char*>(destination),
             static_cast<std::streamsize>(size));
  if (input.gcount() != static_cast<std::streamsize>(size)) {
    throw std::runtime_error("Unexpected end of package while reading " +
                             description);
  }
}

std::uint32_t read_u32_le(const std::uint8_t* bytes) {
  return static_cast<std::uint32_t>(bytes[0]) |
         (static_cast<std::uint32_t>(bytes[1]) << 8) |
         (static_cast<std::uint32_t>(bytes[2]) << 16) |
         (static_cast<std::uint32_t>(bytes[3]) << 24);
}

std::uint32_t read_u32_le(std::istream& input, const std::string& description) {
  std::array<std::uint8_t, 4> bytes{};
  read_exact(input, bytes.data(), bytes.size(), description);
  return read_u32_le(bytes.data());
}

void seek_to(std::istream& input, std::uint64_t offset,
             const std::string& description) {
  if (offset > static_cast<std::uint64_t>(
                   std::numeric_limits<std::streamoff>::max())) {
    throw std::runtime_error("Package offset is too large: " + description);
  }
  input.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
  if (!input) {
    throw std::runtime_error("Could not seek to " + description);
  }
}

std::string read_name(const std::uint8_t* bytes) {
  const auto* end = std::find(bytes, bytes + 63, 0);
  return std::string(reinterpret_cast<const char*>(bytes), end - bytes);
}

std::vector<PackageEntry> read_folder(
    std::istream& input, std::uint64_t package_size, std::uint32_t offset,
    std::uint32_t depth, std::vector<std::uint32_t>& active_offsets) {
  if (depth > kMaxFolderDepth) {
    throw std::runtime_error("Package folder nesting exceeds the safety limit");
  }
  if (std::find(active_offsets.begin(), active_offsets.end(), offset) !=
      active_offsets.end()) {
    throw std::runtime_error("Package contains a cyclic folder reference");
  }
  active_offsets.push_back(offset);
  if (!range_within(offset, 12, package_size)) {
    throw std::runtime_error("Package folder header is outside the file");
  }

  seek_to(input, offset, "folder header");
  std::array<std::uint8_t, 12> header{};
  read_exact(input, header.data(), header.size(), "folder header");
  const auto header_size = read_u32_le(header.data());
  const auto entry_count = read_u32_le(header.data() + 4);
  const auto record_size = read_u32_le(header.data() + 8);

  if (record_size != kRecordSize) {
    throw std::runtime_error("Unsupported package entry record size");
  }
  const std::uint64_t records_size =
      static_cast<std::uint64_t>(entry_count) * record_size;
  const std::uint64_t required_header_size = 12 + records_size;
  // Shipped packages keep HeaderSize at 170 even when the folder has many
  // entries, so the table bounds come from EntryCount and EntryRecordSize.
  if (header_size < 12 ||
      !range_within(offset, required_header_size, package_size)) {
    throw std::runtime_error("Invalid package folder size or entry count");
  }

  std::vector<PackageEntry> entries;
  entries.reserve(entry_count);
  for (std::uint32_t index = 0; index < entry_count; ++index) {
    EntryRecord record{};
    read_exact(input, record.data(), record.size(), "package entry");

    PackageEntry entry;
    entry.stored_size = read_u32_le(record.data());
    entry.data_size = read_u32_le(record.data() + 4);
    entry.name = read_name(record.data() + 0x47);
    entry.kind = read_u32_le(record.data() + 0x86);
    entry.flags = read_u32_le(record.data() + 0x8e);
    entry.target_offset = read_u32_le(record.data() + 0x96);

    entries.push_back(std::move(entry));
  }

  for (auto& entry : entries) {
    if (entry.kind == kFolderKind && entry.flags == 0) {
      entry.children = read_folder(input, package_size, entry.target_offset,
                                   depth + 1, active_offsets);
    }
  }
  active_offsets.pop_back();
  return entries;
}

unsigned char fold_ascii(unsigned char value) {
  if (value >= 'a' && value <= 'z') {
    return static_cast<unsigned char>(value - ('a' - 'A'));
  }
  return value;
}

bool equal_name(std::string_view left, std::string_view right) {
  if (left.size() != right.size()) {
    return false;
  }
  for (std::size_t index = 0; index < left.size(); ++index) {
    if (fold_ascii(static_cast<unsigned char>(left[index])) !=
        fold_ascii(static_cast<unsigned char>(right[index]))) {
      return false;
    }
  }
  return true;
}

const PackageEntry* find_in_entries(const std::vector<PackageEntry>& entries,
                                    const std::vector<std::string_view>& parts,
                                    std::size_t part_index) {
  for (const auto& entry : entries) {
    if (entry.flags != 0 || !equal_name(entry.name, parts[part_index])) {
      continue;
    }
    if (part_index + 1 == parts.size()) {
      return &entry;
    }
    if (entry.is_directory()) {
      if (const auto* result =
              find_in_entries(entry.children, parts, part_index + 1)) {
        return result;
      }
    }
  }
  return nullptr;
}

std::vector<std::string_view> split_path(const std::string& path) {
  std::vector<std::string_view> parts;
  std::size_t begin = 0;
  while (begin < path.size()) {
    while (begin < path.size() &&
           (path[begin] == '/' || path[begin] == '\\')) {
      ++begin;
    }
    const auto end = path.find_first_of("/\\", begin);
    const auto length =
        (end == std::string::npos ? path.size() : end) - begin;
    if (length != 0) {
      parts.emplace_back(path.data() + begin, length);
    }
    if (end == std::string::npos) {
      break;
    }
    begin = end + 1;
  }
  return parts;
}

std::vector<std::uint8_t> decompress_block(const std::vector<std::uint8_t>& block,
                                          std::uint32_t remaining_size) {
  if (block.size() < 8 || block[0] != 'Z' || block[1] != 'L' ||
      block[2] != '0' || block[3] != '2') {
    throw std::runtime_error("Invalid ZL02 package compression block");
  }
  const std::uint32_t output_size = read_u32_le(block.data() + 4);
  if (output_size == 0 || output_size > kCompressionBlockSize ||
      output_size > remaining_size) {
    throw std::runtime_error("Invalid decompressed package block size");
  }

  std::vector<std::uint8_t> output(output_size);
  uLongf actual_size = static_cast<uLongf>(output.size());
  const int result =
      uncompress(output.data(), &actual_size, block.data() + 8,
                 static_cast<uLong>(block.size() - 8));
  if (result != Z_OK || actual_size != output.size()) {
    throw std::runtime_error("Could not decompress ZL02 package block");
  }
  return output;
}

std::vector<std::uint8_t> read_compressed_file(
    std::istream& input, std::uint64_t package_size,
    const PackageEntry& entry) {
  std::vector<std::uint8_t> output;
  const std::uint64_t data_offset =
      static_cast<std::uint64_t>(entry.target_offset) + 4;
  const std::uint64_t available_size =
      data_offset <= package_size ? package_size - data_offset : 0;
  output.reserve(static_cast<std::size_t>(
      std::min<std::uint64_t>(entry.data_size, available_size)));
  std::uint64_t block_offset = data_offset;

  while (output.size() < entry.data_size) {
    if (!range_within(block_offset, 4, package_size)) {
      throw std::runtime_error("Compressed package block header is truncated");
    }
    seek_to(input, block_offset, "compressed package block");
    const auto stored_block_size =
        read_u32_le(input, "compressed package block size");
    if (stored_block_size < 8 || stored_block_size > kCompressedBufferSize ||
        !range_within(block_offset + 4, stored_block_size, package_size)) {
      throw std::runtime_error("Invalid compressed package block size");
    }

    std::vector<std::uint8_t> block(stored_block_size);
    read_exact(input, block.data(), block.size(), "compressed package block");
    auto decoded =
        decompress_block(block, entry.data_size -
                                   static_cast<std::uint32_t>(output.size()));
    output.insert(output.end(), decoded.begin(), decoded.end());
    block_offset += 4 + stored_block_size;
  }
  return output;
}

} // namespace

PackageReader::PackageReader(std::string package_path)
    : package_path_(std::move(package_path)) {
  std::ifstream input(package_path_, std::ios::binary);
  if (!input) {
    throw std::runtime_error("Could not open package: " + package_path_);
  }

  input.seekg(0, std::ios::end);
  const auto end = input.tellg();
  if (end < 0) {
    throw std::runtime_error("Could not determine package size: " +
                             package_path_);
  }
  package_size_ = static_cast<std::uint64_t>(end);
  if (!range_within(0, 4, package_size_)) {
    throw std::runtime_error("Package is too small to contain a root offset");
  }

  seek_to(input, 0, "package root offset");
  const auto root_offset = read_u32_le(input, "package root offset");
  std::vector<std::uint32_t> active_offsets;
  root_entries_ =
      read_folder(input, package_size_, root_offset, 0, active_offsets);
}

const std::vector<PackageEntry>&
PackageReader::root_entries() const noexcept {
  return root_entries_;
}

const PackageEntry* PackageReader::find_entry(const std::string& path) const {
  const auto parts = split_path(path);
  if (parts.empty()) {
    return nullptr;
  }
  return find_in_entries(root_entries_, parts, 0);
}

std::vector<std::uint8_t>
PackageReader::read_file(const std::string& path) const {
  const auto* entry = find_entry(path);
  if (entry == nullptr) {
    throw std::runtime_error("Package entry not found: " + path);
  }
  if (entry->is_directory()) {
    throw std::runtime_error("Package entry is a directory: " + path);
  }
  if (entry->kind != 1 && entry->kind != kCompressedFileKind) {
    throw std::runtime_error("Unsupported package entry kind: " + path);
  }

  std::ifstream input(package_path_, std::ios::binary);
  if (!input) {
    throw std::runtime_error("Could not reopen package: " + package_path_);
  }
  if (entry->kind == kCompressedFileKind) {
    return read_compressed_file(input, package_size_, *entry);
  }

  const std::uint64_t data_offset =
      static_cast<std::uint64_t>(entry->target_offset) + 4;
  if (!range_within(data_offset, entry->data_size, package_size_)) {
    throw std::runtime_error("Package entry data is outside the file: " + path);
  }
  std::vector<std::uint8_t> output(entry->data_size);
  seek_to(input, data_offset, "package entry data");
  read_exact(input, output.data(), output.size(), "package entry data");
  return output;
}

} // namespace srhd
