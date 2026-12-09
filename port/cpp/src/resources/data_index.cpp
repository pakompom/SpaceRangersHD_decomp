#include "srhd/resources/data_index.hpp"

#include "srhd/core/crc32.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace srhd::resources {
namespace {

bool is_separator(char value) {
  return value == '.' || value == '/' || value == '\\';
}

std::vector<std::string_view> split_path(std::string_view path) {
  std::vector<std::string_view> parts;
  std::size_t index = 0;
  while (index < path.size()) {
    while (index < path.size() && is_separator(path[index])) {
      ++index;
    }
    const auto begin = index;
    while (index < path.size() && !is_separator(path[index])) {
      ++index;
    }
    if (index != begin) {
      parts.push_back(path.substr(begin, index - begin));
    }
  }
  return parts;
}

std::string lower_ascii(std::string_view value) {
  std::string result(value);
  for (char& character : result) {
    if (character >= 'A' && character <= 'Z') {
      character = static_cast<char>(character - 'A' + 'a');
    }
  }
  return result;
}

} // namespace

void DataIndex::clear() noexcept {
  roots_.clear();
  file_names_.clear();
}

std::vector<std::unique_ptr<DataEntry>>
DataIndex::load_decoded(ByteBuffer& buffer) {
  const auto count = buffer.get_i32();
  if (count < 0) {
    throw std::runtime_error("DataIndex decoded entry count is negative");
  }
  std::vector<std::unique_ptr<DataEntry>> entries;
  entries.reserve(static_cast<std::size_t>(count));
  for (std::int32_t index = 0; index < count; ++index) {
    auto entry = std::make_unique<DataEntry>();
    entry->kind = static_cast<DataEntryKind>(buffer.get_byte());
    entry->name = buffer.read_wide_string_utf8();
    if (entry->kind == DataEntryKind::kFile) {
      entry->file_name = buffer.read_wide_string_utf8();
      entry->file_offset = 0;
      entry->byte_count = -1;
      if (std::find(file_names_.begin(), file_names_.end(), entry->file_name) ==
          file_names_.end()) {
        file_names_.push_back(entry->file_name);
      }
    } else if (entry->kind == DataEntryKind::kSubtree) {
      entry->children = load_decoded(buffer);
    } else {
      throw std::runtime_error("DataIndex decoded entry kind is invalid");
    }
    entries.push_back(std::move(entry));
  }
  return entries;
}

void DataIndex::load_from_bytes(const std::vector<std::uint8_t>& bytes) {
  if (bytes.size() < 16) {
    throw std::runtime_error("Encrypted data dat file is truncated");
  }
  checksum_ok_ = true;
  clear();
  ByteBuffer header(bytes);
  const auto raw_count = header.get_i32_at(0);
  const auto expected_outer = header.get_u32_at(4);
  const auto decoded_count =
      static_cast<std::uint32_t>(raw_count) ^ (kDatCrcKey1 ^ kDatCrcKey2);
  checksum_ok_ = true;
  if (static_cast<std::size_t>(decoded_count) != bytes.size() - 8) {
    checksum_ok_ = false;
  } else {
    ByteBuffer check;
    check.set_size(static_cast<std::size_t>(decoded_count) + 4);
    std::memcpy(check.mutable_data() + 4, bytes.data() + 8, decoded_count);
    check.set_u32_at(0, check.crc32_range(4, check.size()) ^ kDatCrcKey1);
    if ((check.crc32() ^ kDatCrcKey2) != expected_outer) {
      checksum_ok_ = false;
    }
  }

  const auto inner_crc = header.get_u32_at(8);
  const auto seed = static_cast<std::int32_t>(header.get_u32_at(12)) ^
                    static_cast<std::int32_t>(kDatSeedKey);
  std::vector<std::uint8_t> payload_bytes(bytes.begin() + 16, bytes.end());
  ByteBuffer payload(std::move(payload_bytes));
  payload.apply_dat_xor_cipher(seed);
  if (payload.crc32() != inner_crc) {
    throw std::runtime_error("Encrypted data dat inner CRC mismatch");
  }
  if (!payload.expand_zlib()) {
    throw std::runtime_error("Encrypted data dat zlib expansion failed");
  }
  payload.set_position(0);
  roots_ = load_decoded(payload);
}

void DataIndex::load_from_file(const std::string& path) {
  const auto bytes = ByteBuffer::from_file(path);
  load_from_bytes(bytes.bytes());
}

std::size_t DataIndex::count_entries(
    const std::vector<std::unique_ptr<DataEntry>>& entries) noexcept {
  std::size_t result = entries.size();
  for (const auto& entry : entries) {
    result += count_entries(entry->children);
  }
  return result;
}

std::size_t DataIndex::entry_count() const noexcept {
  return count_entries(roots_);
}

void DataIndex::collect_file_names(
    const std::vector<std::unique_ptr<DataEntry>>& entries,
    std::vector<std::string>& output) {
  for (const auto& entry : entries) {
    if (entry->kind == DataEntryKind::kFile &&
        std::find(output.begin(), output.end(), entry->file_name) ==
            output.end()) {
      output.push_back(entry->file_name);
    }
    collect_file_names(entry->children, output);
  }
}

const DataEntry*
DataIndex::find_in(const std::vector<std::unique_ptr<DataEntry>>& entries,
                   std::string_view name) const noexcept {
  for (const auto& entry : entries) {
    if (entry->name == name) {
      return entry.get();
    }
  }
  return nullptr;
}

const DataEntry* DataIndex::find_entry(std::string_view name) const noexcept {
  return find_in(roots_, name);
}

const DataEntry*
DataIndex::find_entry_by_path(std::string_view path) const noexcept {
  const auto parts = split_path(path);
  if (parts.empty()) {
    return nullptr;
  }
  const std::vector<std::unique_ptr<DataEntry>>* level = &roots_;
  const DataEntry* result = nullptr;
  for (const auto& part : parts) {
    result = find_in(*level, part);
    if (result == nullptr) {
      return nullptr;
    }
    level = &result->children;
  }
  return result;
}

bool DataIndex::exists(std::string_view path) const noexcept {
  return find_entry_by_path(path) != nullptr;
}

void DataIndex::set_file_reader(FileReader reader) {
  file_reader_ = std::move(reader);
}

std::vector<std::uint8_t>
DataIndex::read_entry(const DataEntry& entry) const {
  if (!file_reader_) {
    throw std::runtime_error("DataIndex has no file reader configured");
  }
  if (entry.kind != DataEntryKind::kFile) {
    throw std::runtime_error("DataIndex entry is not a file: " + entry.name);
  }
  auto bytes = file_reader_(entry.file_name);
  const std::uint64_t begin = entry.file_offset;
  if (begin > bytes.size()) {
    throw std::runtime_error("DataIndex file offset is outside the file: " +
                             entry.file_name);
  }
  const std::uint64_t available = bytes.size() - begin;
  const std::uint64_t length =
      entry.byte_count < 0
          ? available
          : static_cast<std::uint64_t>(entry.byte_count);
  if (length > available) {
    throw std::runtime_error("DataIndex entry byte count is outside the file: " +
                             entry.name);
  }
  const auto first = bytes.begin() + static_cast<std::ptrdiff_t>(begin);
  return std::vector<std::uint8_t>(first,
                                   first + static_cast<std::ptrdiff_t>(length));
}

std::vector<std::uint8_t>
DataIndex::read_by_path(std::string_view path) const {
  const auto* entry = find_entry_by_path(path);
  if (entry == nullptr) {
    throw std::runtime_error("DataIndex path not found: " + std::string(path));
  }
  return read_entry(*entry);
}

std::uint32_t
DataIndex::checksum_name_crc(std::string_view lower_ascii_name) {
  std::vector<std::uint8_t> units;
  units.reserve(lower_ascii_name.size() * 2);
  for (const char character : lower_ascii_name) {
    const auto value = static_cast<std::uint16_t>(
        static_cast<unsigned char>(character));
    units.push_back(static_cast<std::uint8_t>(value));
    units.push_back(static_cast<std::uint8_t>(value >> 8));
  }
  return core::crc32_compute(units.data(), units.size());
}

bool DataIndex::verify_checksum(const std::string& file_name,
                                const std::vector<std::uint8_t>& payload,
                                const std::vector<ChecksumRule>& rules) {
  if (rules.empty()) {
    return false;
  }
  const auto lowered = lower_ascii(file_name);
  const auto name_crc = checksum_name_crc(lowered);
  std::size_t index = (rules.size() - 1) & name_crc;
  for (std::size_t probe = 0; probe < rules.size(); ++probe) {
    const auto& rule = rules[index];
    if (rule.name_crc == 0) {
      return false;
    }
    if (rule.name_crc == name_crc && rule.encoded_name.size() == lowered.size()) {
      bool matched = true;
      for (std::size_t character = 0; character < lowered.size(); ++character) {
        const auto expected = static_cast<char>(
            static_cast<unsigned char>(lowered[character]) + 3u);
        if (rule.encoded_name[character] != expected) {
          matched = false;
          break;
        }
      }
      if (matched) {
        return core::crc32_compute(payload.data(), payload.size()) ==
               rule.file_crc;
      }
    }
    index = (index + 1) % rules.size();
  }
  return false;
}

} // namespace srhd::resources
