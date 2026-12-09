#include "srhd/resources/config_tree.hpp"

#include "srhd/core/text.hpp"
#include "resources/text_codec.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <utility>

namespace srhd::resources {
namespace {

constexpr std::string_view kWhitespace = " \t\r\n";

std::string trim(std::string value) {
  const auto first = value.find_first_not_of(kWhitespace);
  if (first == std::string::npos) {
    return {};
  }
  const auto last = value.find_last_not_of(kWhitespace);
  return value.substr(first, last - first + 1);
}

bool is_separator(char value) {
  return value == '.' || value == '/' || value == '\\';
}

struct PathComponent {
  std::string name;
  std::size_t occurrence = 0;
};

std::vector<PathComponent> split_path(std::string_view path) {
  std::vector<PathComponent> components;
  std::size_t index = 0;
  while (index < path.size()) {
    while (index < path.size() && is_separator(path[index])) {
      ++index;
    }
    const auto begin = index;
    while (index < path.size() && !is_separator(path[index])) {
      ++index;
    }
    if (index == begin) {
      continue;
    }
    auto component = path.substr(begin, index - begin);
    PathComponent result;
    const auto colon = component.find(':');
    if (colon != std::string_view::npos) {
      result.name = std::string(component.substr(0, colon));
      for (std::size_t digit = colon + 1; digit < component.size(); ++digit) {
        const char value = component[digit];
        if (value < '0' || value > '9') {
          throw std::runtime_error("Invalid path occurrence suffix: " +
                                   std::string(path));
        }
        result.occurrence =
            result.occurrence * 10 + static_cast<std::size_t>(value - '0');
      }
    } else {
      result.name = std::string(component);
    }
    components.push_back(std::move(result));
  }
  return components;
}

std::vector<std::string> split_lines(std::string_view text) {
  std::vector<std::string> lines;
  std::size_t begin = 0;
  while (begin < text.size()) {
    auto end = text.find_first_of("\r\n", begin);
    if (end == std::string_view::npos) {
      end = text.size();
    }
    lines.emplace_back(text.substr(begin, end - begin));
    begin = end + 1;
  }
  return lines;
}

const ConfigEntry* find_component(const std::vector<ConfigEntry>& entries,
                                  const PathComponent& component) {
  std::size_t seen = 0;
  for (const auto& entry : entries) {
    if (entry.name != component.name) {
      continue;
    }
    if (seen == component.occurrence) {
      return &entry;
    }
    ++seen;
  }
  return nullptr;
}

ConfigEntry* find_component(std::vector<ConfigEntry>& entries,
                            const PathComponent& component) {
  std::size_t seen = 0;
  for (auto& entry : entries) {
    if (entry.name != component.name) {
      continue;
    }
    if (seen == component.occurrence) {
      return &entry;
    }
    ++seen;
  }
  return nullptr;
}

void parse_block(ConfigTree& tree, const std::vector<std::string>& lines,
                 std::size_t& index, std::string pending,
                 bool preserve_comments) {
  bool has_pending = !pending.empty();
  while (has_pending || index < lines.size()) {
    std::string line;
    if (has_pending) {
      line = std::move(pending);
      has_pending = false;
    } else {
      line = lines[index++];
    }
    line = trim(line);
    if (line.empty()) {
      continue;
    }

    std::string comment;
    const auto comment_start = line.find("//");
    if (comment_start != std::string::npos) {
      comment = line.substr(comment_start);
      line = trim(line.substr(0, comment_start));
      if (line.empty()) {
        if (preserve_comments && !comment.empty()) {
          ConfigEntry entry;
          entry.kind = ConfigEntryKind::kText;
          entry.comment = std::move(comment);
          tree.mutable_entries().push_back(std::move(entry));
        }
        continue;
      }
    }
    if (line.front() == '}') {
      return;
    }

    const auto brace = line.find('{');
    if (brace != std::string::npos) {
      std::string header = trim(line.substr(0, brace));
      std::string rest = trim(line.substr(brace + 1));
      bool sorted = true;
      if (!header.empty() && header.back() == '^') {
        header.pop_back();
        header = trim(header);
      } else if (!header.empty() && header.back() == '~') {
        header.pop_back();
        header = trim(header);
        sorted = false;
      }
      const auto equals = header.find('=');
      if (equals != std::string::npos) {
        header = trim(header.substr(0, equals));
      }
      if (header.empty()) {
        throw std::runtime_error("ConfigTree block name is empty");
      }
      auto& child = tree.add_block(std::move(header));
      tree.mutable_entries().back().sorted = sorted;
      const auto closing = rest.find('}');
      if (closing != std::string::npos) {
        rest = trim(rest.substr(0, closing));
        parse_block(child, lines, index, rest, preserve_comments);
        return;
      }
      parse_block(child, lines, index, rest, preserve_comments);
      continue;
    }

    const auto equals = line.find('=');
    if (equals != std::string::npos) {
      ConfigEntry entry;
      entry.kind = ConfigEntryKind::kString;
      entry.name = trim(line.substr(0, equals));
      entry.value = trim(line.substr(equals + 1));
      entry.comment = std::move(comment);
      entry.sorted = true;
      tree.mutable_entries().push_back(std::move(entry));
    } else if (preserve_comments) {
      ConfigEntry entry;
      entry.kind = ConfigEntryKind::kText;
      entry.comment = std::move(comment);
      tree.mutable_entries().push_back(std::move(entry));
    }
  }
}

} // namespace

ConfigTree::ConfigTree() = default;
ConfigTree::~ConfigTree() = default;
ConfigTree::ConfigTree(ConfigTree&&) noexcept = default;
ConfigTree& ConfigTree::operator=(ConfigTree&&) noexcept = default;

void ConfigTree::clear() noexcept {
  entries_.clear();
}

std::size_t ConfigTree::param_count() const noexcept {
  return static_cast<std::size_t>(std::count_if(
      entries_.begin(), entries_.end(), [](const ConfigEntry& entry) {
        return entry.kind == ConfigEntryKind::kString;
      }));
}

std::size_t ConfigTree::block_count() const noexcept {
  return static_cast<std::size_t>(std::count_if(
      entries_.begin(), entries_.end(), [](const ConfigEntry& entry) {
        return entry.kind == ConfigEntryKind::kBlock;
      }));
}

bool ConfigTree::has_param(std::string_view name) const {
  const auto* entry =
      find_component(entries_, PathComponent{std::string(name), 0});
  return entry != nullptr && entry->kind == ConfigEntryKind::kString;
}

std::string ConfigTree::get_param(std::string_view name) const {
  const auto* entry =
      find_component(entries_, PathComponent{std::string(name), 0});
  if (entry == nullptr || entry->kind != ConfigEntryKind::kString) {
    throw std::runtime_error("ConfigTree parameter not found: " +
                             std::string(name));
  }
  return entry->value;
}

std::string ConfigTree::get_param_or(std::string_view name,
                                     std::string_view fallback) const {
  const auto* entry =
      find_component(entries_, PathComponent{std::string(name), 0});
  if (entry == nullptr || entry->kind != ConfigEntryKind::kString) {
    return std::string(fallback);
  }
  return entry->value;
}

std::string ConfigTree::get_param_or_marker(std::string_view name) const {
  try {
    return get_param(name);
  } catch (const std::runtime_error&) {
    return "[" + std::string(name) + "]";
  }
}

void ConfigTree::add_param(std::string name, std::string value) {
  ConfigEntry entry;
  entry.kind = ConfigEntryKind::kString;
  entry.name = std::move(name);
  entry.value = std::move(value);
  entries_.push_back(std::move(entry));
}

void ConfigTree::set_param(std::string_view name, std::string_view value) {
  auto* entry = find_component(entries_, PathComponent{std::string(name), 0});
  if (entry == nullptr || entry->kind != ConfigEntryKind::kString) {
    throw std::runtime_error("ConfigTree parameter not found: " +
                             std::string(name));
  }
  entry->value = std::string(value);
}

void ConfigTree::set_or_add_param(std::string name, std::string value) {
  auto* entry = find_component(entries_, PathComponent{name, 0});
  if (entry != nullptr && entry->kind == ConfigEntryKind::kString) {
    entry->value = value;
    return;
  }
  add_param(std::move(name), std::move(value));
}

bool ConfigTree::delete_param(std::string_view name) {
  const auto target = PathComponent{std::string(name), 0};
  const auto original = entries_.size();
  entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                [&target](const ConfigEntry& entry) {
                                  return entry.name == target.name &&
                                         entry.kind == ConfigEntryKind::kString;
                                }),
                 entries_.end());
  return entries_.size() != original;
}

ConfigTree* ConfigTree::find_block(std::string_view name) noexcept {
  auto* entry = find_component(entries_, PathComponent{std::string(name), 0});
  if (entry == nullptr || entry->kind != ConfigEntryKind::kBlock ||
      !entry->child) {
    return nullptr;
  }
  return entry->child.get();
}

const ConfigTree* ConfigTree::find_block(std::string_view name) const noexcept {
  const auto* entry =
      find_component(entries_, PathComponent{std::string(name), 0});
  if (entry == nullptr || entry->kind != ConfigEntryKind::kBlock ||
      !entry->child) {
    return nullptr;
  }
  return entry->child.get();
}

ConfigTree& ConfigTree::get_block(std::string_view name) {
  auto* result = find_block(name);
  if (result == nullptr) {
    throw std::runtime_error("ConfigTree block not found: " +
                             std::string(name));
  }
  return *result;
}

const ConfigTree& ConfigTree::get_block(std::string_view name) const {
  const auto* result = find_block(name);
  if (result == nullptr) {
    throw std::runtime_error("ConfigTree block not found: " +
                             std::string(name));
  }
  return *result;
}

ConfigTree& ConfigTree::add_block(std::string name) {
  ConfigEntry entry;
  entry.kind = ConfigEntryKind::kBlock;
  entry.name = std::move(name);
  entry.child = std::make_unique<ConfigTree>();
  auto* result = entry.child.get();
  entries_.push_back(std::move(entry));
  return *result;
}

ConfigTree& ConfigTree::get_or_add_block(std::string name) {
  auto* existing = find_block(name);
  if (existing != nullptr) {
    return *existing;
  }
  return add_block(std::move(name));
}

ConfigTree* ConfigTree::find_block_by_path(std::string_view path) noexcept {
  const auto* result =
      static_cast<const ConfigTree*>(this)->find_block_by_path(path);
  return const_cast<ConfigTree*>(result);
}

const ConfigTree*
ConfigTree::find_block_by_path(std::string_view path) const noexcept {
  const auto* current = this;
  for (const auto& component : split_path(path)) {
    const auto* entry = find_component(current->entries_, component);
    if (entry == nullptr || entry->kind != ConfigEntryKind::kBlock ||
        !entry->child) {
      return nullptr;
    }
    current = entry->child.get();
  }
  return current;
}

ConfigTree& ConfigTree::get_block_by_path(std::string_view path) {
  auto* result = find_block_by_path(path);
  if (result == nullptr) {
    throw std::runtime_error("ConfigTree block path not found: " +
                             std::string(path));
  }
  return *result;
}

ConfigTree& ConfigTree::add_block_by_path(std::string_view path) {
  ConfigTree* current = this;
  for (const auto& component : split_path(path)) {
    auto* entry = find_component(current->entries_, component);
    if (entry == nullptr) {
      current = &current->add_block(component.name);
    } else if (entry->kind != ConfigEntryKind::kBlock || !entry->child) {
      throw std::runtime_error("ConfigTree path component is not a block: " +
                               std::string(path));
    } else {
      current = entry->child.get();
    }
  }
  return *current;
}

ConfigTree& ConfigTree::get_or_add_block_by_path(std::string_view path) {
  auto* result = find_block_by_path(path);
  if (result != nullptr) {
    return *result;
  }
  return add_block_by_path(path);
}

const ConfigEntry* ConfigTree::find_entry_by_path(
    std::string_view path, std::size_t occurrence) const {
  const auto components = split_path(path);
  if (components.empty()) {
    return nullptr;
  }
  const ConfigTree* current = this;
  for (std::size_t index = 0; index < components.size(); ++index) {
    auto component = components[index];
    if (index + 1 == components.size()) {
      component.occurrence = occurrence;
    }
    const auto* entry = find_component(current->entries_, component);
    if (entry == nullptr) {
      return nullptr;
    }
    if (index + 1 == components.size()) {
      return entry;
    }
    if (entry->kind != ConfigEntryKind::kBlock || !entry->child) {
      return nullptr;
    }
    current = entry->child.get();
  }
  return nullptr;
}

ConfigEntry* ConfigTree::find_entry_by_path(std::string_view path,
                                            std::size_t occurrence) noexcept {
  const auto* result = static_cast<const ConfigTree*>(this)->find_entry_by_path(
      path, occurrence);
  return const_cast<ConfigEntry*>(result);
}

std::string ConfigTree::get_param_by_path(std::string_view path) const {
  const auto* entry = find_entry_by_path(path);
  if (entry == nullptr || entry->kind != ConfigEntryKind::kString) {
    throw std::runtime_error("ConfigTree parameter path not found: " +
                             std::string(path));
  }
  return entry->value;
}

std::string ConfigTree::get_param_by_path_or_marker(
    std::string_view path) const {
  try {
    return get_param_by_path(path);
  } catch (const std::runtime_error&) {
    return "[" + std::string(path) + "]";
  }
}

void ConfigTree::parse_text(std::string_view text, bool preserve_comments) {
  const auto lines = split_lines(text);
  std::size_t index = 0;
  parse_block(*this, lines, index, {}, preserve_comments);
}

void ConfigTree::load_from_bytes(const std::vector<std::uint8_t>& bytes,
                                 bool preserve_comments) {
  if (bytes.size() <= 2) {
    return;
  }
  if (bytes[0] == 0xFF && bytes[1] == 0xFE) {
    parse_text(core::utf16le_to_utf8(bytes.data() + 2, bytes.size() - 2),
               preserve_comments);
  } else {
    parse_text(std::string_view(
                   reinterpret_cast<const char*>(bytes.data()), bytes.size()),
               preserve_comments);
  }
}

void ConfigTree::load_from_file(const std::string& path,
                                bool preserve_comments) {
  const auto bytes = ByteBuffer::from_file(path);
  load_from_bytes(bytes.bytes(), preserve_comments);
}

void ConfigTree::load_decoded(ByteBuffer& buffer) {
  clear();
  const bool sorted = buffer.get_bool();
  const auto count = buffer.get_i32();
  if (count < 0) {
    throw std::runtime_error("ConfigTree decoded entry count is negative");
  }
  for (std::int32_t index = 0; index < count; ++index) {
    if (sorted) {
      buffer.get_i32();
      buffer.get_i32();
    }
    const auto kind = static_cast<ConfigEntryKind>(buffer.get_byte());
    ConfigEntry entry;
    entry.kind = kind;
    entry.name = buffer.read_wide_string_utf8();
    entry.sorted = sorted;
    if (kind == ConfigEntryKind::kString) {
      entry.value = buffer.read_wide_string_utf8();
    } else if (kind == ConfigEntryKind::kBlock) {
      entry.child = std::make_unique<ConfigTree>();
      entry.child->load_decoded(buffer);
    } else if (kind != ConfigEntryKind::kText) {
      throw std::runtime_error("ConfigTree decoded entry kind is invalid");
    }
    entries_.push_back(std::move(entry));
  }
}

void ConfigTree::load_from_encrypted_dat(
    const std::vector<std::uint8_t>& bytes) {
  if (bytes.size() < 16) {
    throw std::runtime_error("Encrypted block dat file is truncated");
  }
  ByteBuffer header(bytes);
  const auto raw_count = header.get_i32_at(0);
  const auto expected_outer = header.get_u32_at(4);
  const auto decoded_count =
      static_cast<std::uint32_t>(raw_count) ^ (kDatCrcKey1 ^ kDatCrcKey2);
  checksum_ok_ = true;
  clear();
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
    throw std::runtime_error("Encrypted block dat inner CRC mismatch");
  }
  if (!payload.expand_zlib()) {
    throw std::runtime_error("Encrypted block dat zlib expansion failed");
  }
  payload.set_position(0);
  load_decoded(payload);
}

void ConfigTree::load_from_encrypted_dat_file(const std::string& path) {
  const auto bytes = ByteBuffer::from_file(path);
  load_from_encrypted_dat(bytes.bytes());
}

std::vector<const ConfigEntry*>
ConfigTree::ordered_entries(bool sorted) const {
  std::vector<const ConfigEntry*> result;
  result.reserve(entries_.size());
  for (const auto& entry : entries_) {
    result.push_back(&entry);
  }
  if (sorted) {
    std::stable_sort(result.begin(), result.end(),
                     [](const ConfigEntry* left, const ConfigEntry* right) {
                       if (left->name != right->name) {
                         return left->name < right->name;
                       }
                       return static_cast<std::uint8_t>(left->kind) <
                              static_cast<std::uint8_t>(right->kind);
                     });
  }
  return result;
}

void ConfigTree::write_entry_utf8(std::vector<std::uint8_t>& output,
                                  const ConfigEntry& entry,
                                  std::size_t indent, bool sorted) const {
  const std::u16string spaces(indent * 4, u' ');
  if (entry.kind == ConfigEntryKind::kText) {
    detail::append_utf16le_utf8(output, entry.comment);
  } else if (entry.kind == ConfigEntryKind::kString) {
    detail::append_utf16le(output, spaces);
    detail::append_utf16le_utf8(output, entry.name);
    detail::append_utf16le(output, u"=");
    detail::append_utf16le_utf8(output, entry.value);
    detail::append_utf16le_utf8(output, entry.comment);
  } else {
    detail::append_utf16le(output, spaces);
    detail::append_utf16le_utf8(output, entry.name);
    detail::append_utf16le(output, u" ");
    detail::append_utf16le(output, entry.sorted ? u"^" : u"~");
    detail::append_utf16le(output, u"{");
    for (const auto* child : entry.child->ordered_entries(sorted)) {
      entry.child->write_entry_utf8(output, *child, indent + 1, sorted);
    }
    detail::append_utf16le(output, spaces);
    detail::append_utf16le(output, u"}");
    detail::append_utf16le_utf8(output, entry.comment);
  }
  detail::append_utf16le(output, u"\r\n");
}

void ConfigTree::write_entry_ansi(std::vector<std::uint8_t>& output,
                                  const ConfigEntry& entry,
                                  std::size_t indent, bool sorted) const {
  if (entry.kind == ConfigEntryKind::kText) {
    output.insert(output.end(), entry.comment.begin(), entry.comment.end());
  } else if (entry.kind == ConfigEntryKind::kString) {
    output.insert(output.end(), indent, '\t');
    output.insert(output.end(), entry.name.begin(), entry.name.end());
    output.push_back('=');
    output.insert(output.end(), entry.value.begin(), entry.value.end());
    output.insert(output.end(), entry.comment.begin(), entry.comment.end());
  } else {
    output.insert(output.end(), indent, '\t');
    output.insert(output.end(), entry.name.begin(), entry.name.end());
    output.push_back(' ');
    output.push_back(entry.sorted ? '^' : '~');
    output.push_back('{');
    output.push_back('\r');
    output.push_back('\n');
    for (const auto* child : entry.child->ordered_entries(sorted)) {
      entry.child->write_entry_ansi(output, *child, indent + 1, sorted);
    }
    output.insert(output.end(), indent, '\t');
    output.push_back('}');
    output.insert(output.end(), entry.comment.begin(), entry.comment.end());
  }
  output.push_back('\r');
  output.push_back('\n');
}

std::vector<std::uint8_t> ConfigTree::write_text(bool ansi,
                                                 bool sorted) const {
  std::vector<std::uint8_t> output;
  if (!ansi) {
    output.push_back(0xFF);
    output.push_back(0xFE);
  }
  for (const auto* entry : ordered_entries(sorted)) {
    if (ansi) {
      write_entry_ansi(output, *entry, 0, sorted);
    } else {
      write_entry_utf8(output, *entry, 0, sorted);
    }
  }
  return output;
}

void ConfigTree::save_text_file(const std::string& path, bool ansi,
                                bool sorted) const {
  ByteBuffer buffer(write_text(ansi, sorted));
  buffer.save_to_file(path);
}

} // namespace srhd::resources
