#include "srhd/core/crc32.hpp"
#include "srhd/core/text.hpp"
#include "srhd/resources/byte_buffer.hpp"
#include "srhd/resources/config_tree.hpp"
#include "srhd/resources/data_index.hpp"
#include "srhd/resources/resource_store.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void expect_throw(const std::function<void()>& action,
                  const std::string& description) {
  try {
    action();
  } catch (const std::runtime_error&) {
    return;
  } catch (const std::exception& error) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (unexpected %s)\n", description.c_str(),
                 error.what());
    return;
  }
  ++failures;
  std::fprintf(stderr, "FAIL: %s (no exception)\n", description.c_str());
}

void put_u32(std::vector<std::uint8_t>& bytes, std::size_t offset,
             std::uint32_t value) {
  for (std::size_t index = 0; index < 4; ++index) {
    bytes[offset + index] = static_cast<std::uint8_t>(value >> (8 * index));
  }
}

std::vector<std::uint8_t> utf16_text(const std::vector<char16_t>& units,
                                     bool bom) {
  std::vector<std::uint8_t> bytes;
  if (bom) {
    bytes.push_back(0xFF);
    bytes.push_back(0xFE);
  }
  for (const char16_t unit : units) {
    bytes.push_back(static_cast<std::uint8_t>(unit));
    bytes.push_back(static_cast<std::uint8_t>(unit >> 8));
  }
  return bytes;
}

void test_byte_buffer() {
  srhd::resources::ByteBuffer buffer;
  buffer.add_byte(0x12);
  buffer.add_u16(0x3456);
  buffer.add_i32(-2);
  buffer.add_u32(0x89ABCDEFu);
  buffer.add_f32(1.0f);
  buffer.add_f64(2.5);
  buffer.add_bool(true);
  check(buffer.size() == 24, "ByteBuffer scalar size");
  buffer.set_position(0);
  check(buffer.get_byte() == 0x12, "ByteBuffer get_byte");
  check(buffer.get_u16() == 0x3456, "ByteBuffer get_u16 LE");
  check(buffer.get_i32() == -2, "ByteBuffer get_i32");
  check(buffer.get_u32() == 0x89ABCDEFu, "ByteBuffer get_u32");
  check(buffer.get_f32() == 1.0f, "ByteBuffer get_f32");
  check(buffer.get_f64() == 2.5, "ByteBuffer get_f64");
  check(buffer.get_bool(), "ByteBuffer get_bool");
  check(buffer.is_at_end(), "ByteBuffer at end");
  check(buffer.get_i32_at(3) == -2, "ByteBuffer random access");
  buffer.set_byte_at(0, 0x7F);
  check(buffer.get_byte_at(0) == 0x7F, "ByteBuffer set_byte_at");

  srhd::resources::ByteBuffer strings;
  strings.add_cstring("abc");
  strings.add_wide_string_z(u"xyz");
  strings.set_position(0);
  check(strings.read_ansi_text_line() == "abc", "ByteBuffer ANSI string");
  check(strings.read_wide_string() == u"xyz", "ByteBuffer wide string");
  check(strings.position() == strings.size(), "ByteBuffer string cursor");

  srhd::resources::ByteBuffer nested;
  nested.add_u32(0xAABBCCDDu);
  srhd::resources::ByteBuffer prefixed;
  prefixed.add_buffer(nested);
  prefixed.set_position(0);
  const auto restored = prefixed.read_length_prefixed_buffer();
  check(restored.size() == 4 && restored.get_u32_at(0) == 0xAABBCCDDu,
        "ByteBuffer length-prefixed buffer");

  const auto payload = std::string("compress me, compress me, compress me");
  srhd::resources::ByteBuffer source(
      reinterpret_cast<const std::uint8_t*>(payload.data()), payload.size());
  const auto expected_crc = source.crc32();
  check(expected_crc == srhd::core::crc32_compute(
                            reinterpret_cast<const std::uint8_t*>(
                                payload.data()),
                            payload.size()),
        "ByteBuffer CRC32 reuses core");
  check(source.compress_zlib(), "ByteBuffer compress_zlib");
  check(source.size() < payload.size(), "ByteBuffer compressed is smaller");
  const std::vector<std::uint8_t> compressed(
      source.data(), source.data() + source.size());
  check(source.expand_zlib(), "ByteBuffer expand_zlib");
  check(source.size() == payload.size() &&
            std::memcmp(source.data(), payload.data(), payload.size()) == 0,
        "ByteBuffer zlib round-trip");
  check(source.crc32() == expected_crc, "ByteBuffer CRC after round-trip");

  std::vector<std::uint8_t> with_header{'Z', 'L', '0', '1', 0, 0, 0, 0};
  const auto declared = static_cast<std::uint32_t>(payload.size());
  for (std::size_t i = 0; i < 4; ++i) {
    with_header[4 + i] = static_cast<std::uint8_t>(declared >> (i * 8));
  }
  with_header.insert(with_header.end(), compressed.begin(), compressed.end());
  srhd::resources::ByteBuffer zl(with_header.data(), with_header.size());
  check(zl.expand_zlib(), "ByteBuffer expands ZL01 header");
  check(zl.size() == payload.size() &&
            std::memcmp(zl.data(), payload.data(), payload.size()) == 0,
        "ByteBuffer ZL01 payload round-trip");

  srhd::resources::ByteBuffer truncated(
      reinterpret_cast<const std::uint8_t*>(payload.data()), 4);
  check(!truncated.expand_zlib(), "ByteBuffer rejects short zlib payload");

  srhd::resources::ByteBuffer cipher;
  for (std::uint8_t index = 0; index < 12; ++index) {
    cipher.add_byte(index);
  }
  std::int64_t state = 0x12345678;
  std::vector<std::uint8_t> expected;
  for (std::uint8_t index = 0; index < 12; ++index) {
    const std::int64_t high = state / 127773;
    const std::int64_t low = state % 127773;
    const std::int64_t product = 16807 * low - 2836 * high;
    std::int64_t wrapped = static_cast<std::int32_t>(
        static_cast<std::uint32_t>(product));
    if (wrapped <= 0) {
      wrapped = static_cast<std::int32_t>(
          static_cast<std::uint64_t>(wrapped) + 0x7FFFFFFFu);
    }
    state = wrapped;
    expected.push_back(static_cast<std::uint8_t>(index) ^
                       static_cast<std::uint8_t>(wrapped - 1));
  }
  cipher.apply_dat_xor_cipher(0x12345678);
  check(std::memcmp(cipher.data(), expected.data(), expected.size()) == 0,
        "ByteBuffer XOR stream matches reference recurrence");
  cipher.apply_dat_xor_cipher(0x12345678);
  check(cipher.get_byte_at(0) == 0 && cipher.get_byte_at(11) == 11,
        "ByteBuffer XOR cipher is involutive");

  expect_throw([&] { buffer.get_u32(); },
               "ByteBuffer rejects reads past the payload");
  expect_throw([&] { buffer.set_position(buffer.size() + 1); },
               "ByteBuffer rejects out-of-range position");
  expect_throw([&] { buffer.crc32_range(2, 1); },
               "ByteBuffer rejects inverted CRC range");
}

void test_config_tree_text() {
  const std::string ansi =
      "RootThing {\r\n"
      "  Key = value // comment\r\n"
      "  Plain {\r\n"
      "    N = one\r\n"
      "  }\r\n"
      "  Plain {\r\n"
      "    N = two\r\n"
      "  }\r\n"
      "  A = first\r\n"
      "}\r\n";
  srhd::resources::ConfigTree tree;
  tree.parse_text(ansi, true);
  check(tree.block_count() == 1, "ConfigTree parses root block");
  auto& root = tree.get_block("RootThing");
  check(root.get_param("Key") == "value", "ConfigTree direct param");
  check(root.get_param_by_path("Plain:0.N") == "one",
        "ConfigTree occurrence path");
  check(root.get_param_by_path("Plain:1/N") == "two",
        "ConfigTree colon occurrence and slash separator");
  check(root.get_param_by_path("Plain:1\\N") == "two",
        "ConfigTree backslash separator");
  check(root.get_param_by_path_or_marker("Missing") == "[Missing]",
        "ConfigTree missing marker");
  check(tree.entries().front().kind ==
            srhd::resources::ConfigEntryKind::kBlock,
        "ConfigTree preserves block entries");
  expect_throw([&] { (void)root.get_param("Nope"); },
               "ConfigTree missing param throws");

  const auto wide = utf16_text(
      {'B', 'l', 'o', 'c', 'k', ' ', '{', '\r', '\n', ' ', ' ', ' ', ' ',
       'X', '=', '7', '\r', '\n', '}', '\r', '\n'},
      true);
  srhd::resources::ConfigTree wide_tree;
  wide_tree.load_from_bytes(wide);
  check(wide_tree.get_param_by_path("Block.X") == "7",
        "ConfigTree UTF-16LE BOM probe");

  srhd::resources::ConfigTree small;
  small.load_from_bytes({0xFF, 0xFE});
  check(small.empty(), "ConfigTree ignores buffers of at most two bytes");
}

std::vector<std::uint8_t> seal_dat(const srhd::resources::ByteBuffer& payload,
                                   std::int32_t seed, std::uint32_t seed_key,
                                   std::uint32_t crc1, std::uint32_t crc2) {
  auto compressed = srhd::resources::ByteBuffer(payload.bytes());
  if (!compressed.compress_zlib()) {
    throw std::runtime_error("Test payload compression failed");
  }
  const auto inner_crc = compressed.crc32();
  compressed.apply_dat_xor_cipher(seed);

  srhd::resources::ByteBuffer trailer;
  trailer.add_u32(inner_crc);
  trailer.add_u32(static_cast<std::uint32_t>(seed) ^ seed_key);
  trailer.add_bytes(compressed.data(), compressed.size());

  srhd::resources::ByteBuffer check;
  check.set_size(trailer.size() + 4);
  std::memcpy(check.mutable_data() + 4, trailer.data(), trailer.size());
  check.set_u32_at(0, check.crc32_range(4, check.size()) ^ crc1);
  const auto outer_crc = check.crc32() ^ crc2;
  const auto count = static_cast<std::uint32_t>(trailer.size()) ^
                     (crc1 ^ crc2);

  srhd::resources::ByteBuffer result;
  result.add_i32(static_cast<std::int32_t>(count));
  result.add_u32(outer_crc);
  result.add_bytes(trailer.data(), trailer.size());
  return result.bytes();
}

void append_config_binary(srhd::resources::ByteBuffer& output,
                          const srhd::resources::ConfigTree& tree,
                          bool sorted) {
  output.add_bool(sorted);
  output.add_i32(static_cast<std::int32_t>(tree.entry_count()));
  for (const auto& entry : tree.entries()) {
    if (sorted) {
      output.add_i32(0);
      output.add_i32(1);
    }
    output.add_byte(static_cast<std::uint8_t>(entry.kind));
    output.add_wide_string_utf8(entry.name);
    if (entry.kind == srhd::resources::ConfigEntryKind::kString) {
      output.add_wide_string_utf8(entry.value);
    } else if (entry.kind == srhd::resources::ConfigEntryKind::kBlock) {
      append_config_binary(output, *entry.child, true);
    }
  }
}

void test_config_tree_dat() {
  srhd::resources::ConfigTree original;
  auto& root = original.add_block("CFG");
  root.set_or_add_param("Language", "rus");
  root.set_or_add_param("MaxPlayers", "4");
  root.add_block_by_path("Packages/First").set_or_add_param("P", "one.pkg");

  srhd::resources::ByteBuffer decoded;
  append_config_binary(decoded, original, true);
  const auto bytes = seal_dat(decoded, 0x1A2B3C4D,
                              srhd::resources::ConfigTree::kDatSeedKey,
                              srhd::resources::ConfigTree::kDatCrcKey1,
                              srhd::resources::ConfigTree::kDatCrcKey2);

  srhd::resources::ConfigTree loaded;
  loaded.load_from_encrypted_dat(bytes);
  check(loaded.checksum_ok(), "ConfigTree dat outer checksum valid");
  check(loaded.get_param_by_path("CFG.Language") == "rus",
        "ConfigTree dat param");
  check(loaded.get_param_by_path("CFG/Packages:0/First/P") == "one.pkg",
        "ConfigTree dat nested block");

  auto broken = bytes;
  broken[8] ^= 0x01;
  srhd::resources::ConfigTree rejected;
  expect_throw([&] { rejected.load_from_encrypted_dat(broken); },
               "ConfigTree dat rejects bad inner CRC");
  check(rejected.empty(), "ConfigTree dat leaves tree unchanged on failure");

  srhd::resources::ConfigTree round_trip;
  round_trip.parse_text("A {\n  K = v\n}\n");
  const auto wide_text = round_trip.write_text(false, false);
  check(wide_text.size() >= 2 && wide_text[0] == 0xFF && wide_text[1] == 0xFE,
        "ConfigTree writes UTF-16LE BOM");
  const std::string decoded_text = srhd::core::utf16le_to_utf8(
      wide_text.data() + 2, wide_text.size() - 2);
  check(decoded_text.find("A ^{") == 0,
        "ConfigTree writes wide block text");
  srhd::resources::ConfigTree reparsed;
  reparsed.load_from_bytes(wide_text);
  check(reparsed.get_param_by_path("A.K") == "v",
        "ConfigTree wide text round-trip");
}

void append_data_binary(srhd::resources::ByteBuffer& output,
                        const std::vector<std::pair<std::string, std::string>>&
                            files,
                        const std::string& subtree_name,
                        const std::string& subtree_file) {
  output.add_i32(static_cast<std::int32_t>(files.size() + 1));
  for (const auto& file : files) {
    output.add_byte(1);
    output.add_wide_string_utf8(file.first);
    output.add_wide_string_utf8(file.second);
  }
  output.add_byte(2);
  output.add_wide_string_utf8(subtree_name);
  output.add_i32(1);
  output.add_byte(1);
  output.add_wide_string_utf8("file");
  output.add_wide_string_utf8(subtree_file);
}

void test_data_index() {
  srhd::resources::ByteBuffer decoded;
  append_data_binary(decoded, {{"first", "pack.pkg"},
                               {"second", "pack.pkg"}},
                     "data", "pack.pkg");
  const auto bytes = seal_dat(decoded, 0x5A5A5A5A,
                              srhd::resources::DataIndex::kDatSeedKey,
                              srhd::resources::DataIndex::kDatCrcKey1,
                              srhd::resources::DataIndex::kDatCrcKey2);

  srhd::resources::DataIndex index;
  index.load_from_bytes(bytes);
  check(index.checksum_ok(), "DataIndex dat outer checksum valid");
  check(index.entry_count() == 4, "DataIndex entry count");
  check(index.exists("first"), "DataIndex root file lookup");
  check(index.exists("data/file"), "DataIndex subtree lookup");
  check(index.find_entry_by_path("data/nope") == nullptr,
        "DataIndex missing lookup");
  check(index.file_names().size() == 1, "DataIndex interns file names");

  const auto* entry = index.find_entry_by_path("data.file");
  check(entry != nullptr && entry->file_name == "pack.pkg",
        "DataIndex entry metadata");
  expect_throw([&] { (void)index.read_entry(*entry); },
               "DataIndex rejects missing file reader");

  const std::string payload = "0123456789ABCDEFGHIJ";
  const auto file_bytes = std::vector<std::uint8_t>(payload.begin(),
                                                     payload.end());
  index.set_file_reader([&](const std::string& name) {
    if (name != "pack.pkg") {
      throw std::runtime_error("Unexpected file: " + name);
    }
    return file_bytes;
  });
  auto* mutable_entry = const_cast<srhd::resources::DataEntry*>(entry);
  mutable_entry->file_offset = 5;
  mutable_entry->byte_count = 6;
  const auto slice = index.read_by_path("data/file");
  check(std::string(slice.begin(), slice.end()) == "56789A",
        "DataIndex reads by file, offset and byte count");
  mutable_entry->byte_count = -1;
  const auto tail = index.read_by_path("data/file");
  check(std::string(tail.begin(), tail.end()) == "56789ABCDEFGHIJ",
        "DataIndex negative byte count reads to EOF");
  expect_throw([&] { (void)index.read_by_path("missing"); },
               "DataIndex read by missing path throws");

  const auto rule_name = std::string("Game.File");
  const auto encoded = std::string("jdph1iloh");
  const auto crc = srhd::core::crc32_compute(file_bytes.data(),
                                             file_bytes.size());
  const auto name_crc = srhd::resources::DataIndex::checksum_name_crc(
      "game.file");
  std::vector<srhd::resources::ChecksumRule> rules(64);
  rules[(rules.size() - 1) & name_crc] = {name_crc, crc, encoded};
  check(srhd::resources::DataIndex::verify_checksum(rule_name, file_bytes,
                                                    rules),
        "DataIndex checksum rule matches shifted name and CRC");
  auto other = file_bytes;
  other[0] ^= 0xFF;
  check(!srhd::resources::DataIndex::verify_checksum(rule_name, other, rules),
        "DataIndex checksum rule rejects bad payload");
  check(!srhd::resources::DataIndex::verify_checksum("other", file_bytes,
                                                     rules),
        "DataIndex checksum rule rejects unknown name");
}

std::vector<std::uint8_t> make_package(
    const std::vector<std::pair<std::string, std::vector<std::uint8_t>>>&
        files) {
  constexpr std::size_t kRecord = 0x9E;
  const std::size_t records_offset = 4 + 12;
  const std::size_t data_offset = records_offset + files.size() * kRecord;
  std::size_t cursor = data_offset;
  std::vector<std::uint8_t> package(data_offset, 0);

  for (std::size_t index = 0; index < files.size(); ++index) {
    const auto& file = files[index];
    package.resize(cursor + 4 + file.second.size(), 0);
    const auto record = records_offset + index * kRecord;
    put_u32(package, record, static_cast<std::uint32_t>(file.second.size()));
    put_u32(package, record + 4,
            static_cast<std::uint32_t>(file.second.size()));
    const auto name_length =
        std::min<std::size_t>(file.first.size(), 62);
    if (name_length != 0) {
      std::memcpy(package.data() + record + 0x47, file.first.data(),
                  name_length);
    }
    put_u32(package, record + 0x86, 1);
    put_u32(package, record + 0x8E, 0);
    put_u32(package, record + 0x96, static_cast<std::uint32_t>(cursor));
    put_u32(package, cursor, static_cast<std::uint32_t>(file.second.size()));
    if (!file.second.empty()) {
      std::memcpy(package.data() + cursor + 4, file.second.data(),
                  file.second.size());
    }
    cursor += 4 + file.second.size();
  }

  put_u32(package, 0, 4);
  put_u32(package, 4, 12);
  put_u32(package, 8, static_cast<std::uint32_t>(files.size()));
  put_u32(package, 12, static_cast<std::uint32_t>(kRecord));
  return package;
}

void test_resource_store() {
  const auto temp = std::filesystem::temp_directory_path() /
                    "srhd_resources_tests_d1";
  std::error_code status;
  std::filesystem::remove_all(temp, status);
  std::filesystem::create_directories(temp, status);
  check(!status, "ResourceStore creates temp directory");

  const auto write_package = [&](const std::string& name,
                                 const std::string& value) {
    const auto path = temp / name;
    const auto data = make_package({{"shared.txt",
                                     std::vector<std::uint8_t>(value.begin(),
                                                               value.end())}});
    srhd::resources::ByteBuffer(data).save_to_file(path.string());
    return path.string();
  };

  const auto base = write_package("base.pkg", "base");
  const auto mod = write_package("mod.pkg", "mod");
  const auto language = write_package("language.pkg", "language");
  const auto mod_language = write_package("mod_language.pkg", "mod_language");
  const auto loose = temp / "loose";
  std::filesystem::create_directories(loose, status);
  srhd::resources::ByteBuffer looser(
      std::vector<std::uint8_t>({'l', 'o', 'o', 's', 'e'}));
  looser.save_to_file((loose / "shared.txt").string());

  srhd::resources::ResourceStore store;
  store.set_loose_root(loose.string());
  store.mount_configured({mod_language}, {language}, {mod}, {base});
  check(store.package_count() == 4, "ResourceStore mount count");
  check(store.package_paths().front() == mod_language,
        "ResourceStore mount order starts with mod-language");
  check(store.package_paths().back() == base,
        "ResourceStore mount order ends with base");
  check(store.exists("shared.txt"), "ResourceStore finds mounted path");
  const auto overridden = store.read("shared.txt");
  check(std::string(overridden.begin(), overridden.end()) == "loose",
        "ResourceStore loose files override packages");

  store.set_loose_root("");
  const auto from_mod_language = store.read("shared.txt");
  check(std::string(from_mod_language.begin(),
                    from_mod_language.end()) == "mod_language",
        "ResourceStore reads first package in mount order");
  expect_throw([&] { (void)store.read("nope.txt"); },
               "ResourceStore missing path throws");
  std::vector<std::uint8_t> unused;
  check(!store.try_read("nope.txt", unused),
        "ResourceStore try_read reports failure");

  srhd::resources::ResourceStore fallback_store;
  fallback_store.mount_configured({"/does/not/exist.pkg"}, {}, {}, {base});
  check(fallback_store.package_count() == 1 &&
            fallback_store.errors().size() == 1,
        "ResourceStore records unreadable package and continues");
  const auto from_base = fallback_store.read("shared.txt");
  check(std::string(from_base.begin(), from_base.end()) == "base",
        "ResourceStore continues after a failed mount");

  std::filesystem::remove_all(temp, status);
}

} // namespace

int main() {
  test_byte_buffer();
  test_config_tree_text();
  test_config_tree_dat();
  test_data_index();
  test_resource_store();

  if (const char* root = std::getenv("SRHD_GOG_ROOT")) {
    const std::filesystem::path base(root);
    try {
      srhd::resources::DataIndex index;
      index.load_from_file((base / "CFG" / "CacheData.dat").string());
      std::printf("real CacheData.dat: %zu entries, checksum_ok=%d\n",
                  index.entry_count(), index.checksum_ok() ? 1 : 0);
    } catch (const std::exception& error) {
      std::printf("real CacheData.dat skipped: %s\n", error.what());
    }
    try {
      srhd::resources::ConfigTree tree;
      tree.load_from_encrypted_dat_file((base / "CFG" / "Main.dat").string());
      std::printf("real Main.dat: %zu entries, checksum_ok=%d\n",
                  tree.entry_count(), tree.checksum_ok() ? 1 : 0);
    } catch (const std::exception& error) {
      std::printf("real Main.dat skipped: %s\n", error.what());
    }
  }

  if (failures == 0) {
    std::printf("resources_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
