#pragma once

#include "srhd/resources/byte_buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace srhd::resources {

enum class ConfigEntryKind : std::uint8_t { kText, kString, kBlock };

class ConfigTree;

struct ConfigEntry {
  ConfigEntryKind kind = ConfigEntryKind::kText;
  std::string name;
  std::string value;
  std::string comment;
  bool sorted = true;
  std::unique_ptr<ConfigTree> child;
};

class ConfigTree {
public:
  static constexpr std::uint32_t kDatSeedKey = 0xB1E8C689u;
  static constexpr std::uint32_t kDatCrcKey1 = 0x7DB6C99Du;
  static constexpr std::uint32_t kDatCrcKey2 = 0xC83FCBF3u;

  ConfigTree();
  ~ConfigTree();
  ConfigTree(ConfigTree&& other) noexcept;
  ConfigTree& operator=(ConfigTree&& other) noexcept;
  ConfigTree(const ConfigTree&) = delete;
  ConfigTree& operator=(const ConfigTree&) = delete;

  void clear() noexcept;
  bool empty() const noexcept { return entries_.empty(); }
  std::size_t entry_count() const noexcept { return entries_.size(); }
  std::size_t param_count() const noexcept;
  std::size_t block_count() const noexcept;
  const std::vector<ConfigEntry>& entries() const noexcept { return entries_; }
  std::vector<ConfigEntry>& mutable_entries() noexcept { return entries_; }

  bool has_param(std::string_view name) const;
  std::string get_param(std::string_view name) const;
  std::string get_param_or(std::string_view name,
                           std::string_view fallback) const;
  std::string get_param_or_marker(std::string_view name) const;
  void add_param(std::string name, std::string value);
  void set_param(std::string_view name, std::string_view value);
  void set_or_add_param(std::string name, std::string value);
  bool delete_param(std::string_view name);

  ConfigTree* find_block(std::string_view name) noexcept;
  const ConfigTree* find_block(std::string_view name) const noexcept;
  ConfigTree& get_block(std::string_view name);
  const ConfigTree& get_block(std::string_view name) const;
  ConfigTree& add_block(std::string name);
  ConfigTree& get_or_add_block(std::string name);

  ConfigTree* find_block_by_path(std::string_view path) noexcept;
  const ConfigTree* find_block_by_path(std::string_view path) const noexcept;
  ConfigTree& get_block_by_path(std::string_view path);
  ConfigTree& add_block_by_path(std::string_view path);
  ConfigTree& get_or_add_block_by_path(std::string_view path);

  const ConfigEntry* find_entry_by_path(std::string_view path,
                                        std::size_t occurrence = 0) const;
  ConfigEntry* find_entry_by_path(std::string_view path,
                                  std::size_t occurrence = 0) noexcept;
  std::string get_param_by_path(std::string_view path) const;
  std::string get_param_by_path_or_marker(std::string_view path) const;

  void parse_text(std::string_view text, bool preserve_comments = false);
  void load_from_bytes(const std::vector<std::uint8_t>& bytes,
                       bool preserve_comments = false);
  void load_from_file(const std::string& path,
                      bool preserve_comments = false);

  void load_from_encrypted_dat(const std::vector<std::uint8_t>& bytes);
  void load_from_encrypted_dat_file(const std::string& path);
  bool checksum_ok() const noexcept { return checksum_ok_; }

  std::vector<std::uint8_t> write_text(bool ansi = false,
                                       bool sorted = false) const;
  void save_text_file(const std::string& path, bool ansi = false,
                      bool sorted = false) const;

private:
  void load_decoded(ByteBuffer& buffer);
  void write_entry_utf8(std::vector<std::uint8_t>& output,
                        const ConfigEntry& entry, std::size_t indent,
                        bool sorted) const;
  void write_entry_ansi(std::vector<std::uint8_t>& output,
                        const ConfigEntry& entry, std::size_t indent,
                        bool sorted) const;
  std::vector<const ConfigEntry*> ordered_entries(bool sorted) const;

  std::vector<ConfigEntry> entries_;
  bool checksum_ok_ = true;
};

} // namespace srhd::resources
