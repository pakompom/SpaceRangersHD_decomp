#include "srhd/game/save_load.hpp"

#include "srhd/core/byte_reader.hpp"
#include "srhd/core/crc32.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace srhd::game;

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
  } catch (const SaveFormatError&) {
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

void append_i32(std::vector<std::uint8_t>& out, std::int32_t value) {
  const std::uint32_t bits = static_cast<std::uint32_t>(value);
  out.push_back(static_cast<std::uint8_t>(bits));
  out.push_back(static_cast<std::uint8_t>(bits >> 8));
  out.push_back(static_cast<std::uint8_t>(bits >> 16));
  out.push_back(static_cast<std::uint8_t>(bits >> 24));
}

void append_string(std::vector<std::uint8_t>& out,
                   const std::u16string& value) {
  for (const char16_t unit : value) {
    const std::uint32_t bits = static_cast<std::uint32_t>(unit);
    out.push_back(static_cast<std::uint8_t>(bits));
    out.push_back(static_cast<std::uint8_t>(bits >> 8));
  }
  out.push_back(0);
  out.push_back(0);
}

std::size_t header_end_offset(const std::vector<std::uint8_t>& bytes) {
  std::size_t offset = 0;
  for (std::size_t i = 0; i < SaveHeader::kFieldCount; ++i) {
    while (srhd::core::decode_u16_le(bytes.data() + offset) != 0) {
      offset += 2;
    }
    offset += 2;
  }
  return offset;
}

std::vector<std::uint8_t> with_field(const std::vector<std::uint8_t>& bytes,
                                     std::size_t index,
                                     const std::u16string& value) {
  srhd::core::ByteReader reader(bytes.data(), bytes.size());
  std::vector<std::uint8_t> prefix;
  for (std::size_t i = 0; i < SaveHeader::kFieldCount; ++i) {
    std::u16string field;
    for (;;) {
      const std::uint16_t unit = reader.read_u16();
      if (unit == 0) {
        break;
      }
      field.push_back(static_cast<char16_t>(unit));
    }
    append_string(prefix, i == index ? value : field);
  }
  const std::size_t tail = header_end_offset(bytes);
  prefix.insert(prefix.end(), bytes.begin() + static_cast<std::ptrdiff_t>(tail),
                bytes.end());
  return prefix;
}

SaveDocument test_document() {
  SaveDocument document;
  document.header.fields = {u"RSG", u"v167", u"Test save", u"123", u"4567",
                            u"Pilot", u"Race", u"EZ"};
  document.primary_preview.payload = {0x01, 0x02, 0x03};
  document.secondary_preview.payload = {0xAA, 0xBB};
  std::vector<std::uint8_t> raw_state;
  for (int i = 0; i < 64; ++i) {
    raw_state.push_back(static_cast<std::uint8_t>(i));
  }
  document.compressed_game_state = compress_save_payload(raw_state);
  document.envelope.xor_seed = 12345;
  document.envelope.compressed_crc32 = srhd::core::crc32_compute(
      document.compressed_game_state.data(),
      document.compressed_game_state.size());
  document.envelope.payload_size =
      static_cast<std::int32_t>(document.compressed_game_state.size());
  document.film_block = encode_film_block(
      {{7, {0x10, 0x20}}, {11, {0x30, 0x40, 0x50}}});
  return document;
}

std::vector<std::uint8_t> manual_bytes(const SaveDocument& document,
                                       std::size_t& envelope_offset,
                                       std::size_t& payload_offset) {
  std::vector<std::uint8_t> out;
  for (const std::u16string& field : document.header.fields) {
    append_string(out, field);
  }
  for (const SavePreview* preview :
       {&document.primary_preview, &document.secondary_preview}) {
    append_i32(out, static_cast<std::int32_t>(preview->payload.size()));
    out.insert(out.end(), preview->payload.begin(), preview->payload.end());
  }
  envelope_offset = out.size();
  append_i32(out, static_cast<std::int32_t>(
                      document.envelope.compressed_crc32));
  append_i32(out, document.envelope.xor_seed);
  append_i32(out, static_cast<std::int32_t>(
                      document.compressed_game_state.size()));
  payload_offset = out.size();
  const std::vector<std::uint8_t> encrypted = apply_save_xor(
      document.compressed_game_state, document.envelope.xor_seed);
  out.insert(out.end(), encrypted.begin(), encrypted.end());
  out.insert(out.end(), document.film_block.begin(), document.film_block.end());
  return out;
}

void test_constants_and_envelope() {
  check(kCurrentSaveVersion == 167, "CurrentSaveVersion");
  check(kMinimumLoadableSaveVersion == 44, "MinimumLoadableSaveVersion");

  check(sizeof(SaveEnvelope) == 0x0C, "TSaveStateEnvelope size 0x0C");
  check(offsetof(SaveEnvelope, compressed_crc32) == 0x00,
        "CompressedCrc32 offset 0x00");
  check(offsetof(SaveEnvelope, xor_seed) == 0x04, "XorSeed offset 0x04");
  check(offsetof(SaveEnvelope, payload_size) == 0x08,
        "PayloadSize offset 0x08");
  check(SaveEnvelope::kSerializedSize == 0x0C, "serialized envelope size");

  const SaveEnvelope envelope{0xDEADBEEFu, -7, 0x12345678};
  std::array<std::uint8_t, 12> bytes{};
  write_envelope(envelope, bytes.data());
  check(bytes[0] == 0xEF && bytes[1] == 0xBE && bytes[2] == 0xAD &&
            bytes[3] == 0xDE,
        "CompressedCrc32 little-endian bytes");
  check(bytes[4] == 0xF9 && bytes[5] == 0xFF && bytes[6] == 0xFF &&
            bytes[7] == 0xFF,
        "XorSeed little-endian bytes");
  check(bytes[8] == 0x78 && bytes[9] == 0x56 && bytes[10] == 0x34 &&
            bytes[11] == 0x12,
        "PayloadSize little-endian bytes");
  const SaveEnvelope decoded = read_envelope(bytes.data());
  check(decoded.compressed_crc32 == envelope.compressed_crc32 &&
            decoded.xor_seed == envelope.xor_seed &&
            decoded.payload_size == envelope.payload_size,
        "envelope round-trip");
  expect_throw([] { read_envelope(nullptr); }, "null envelope read throws");
  expect_throw([] { write_envelope(SaveEnvelope{}, nullptr); },
               "null envelope write throws");
}

void test_version_extraction() {
  check(extract_save_version(u"v167") == 167, "extract v167");
  check(extract_save_version(u"save 44 beta") == 44, "extract digits in text");
  expect_throw([] { extract_save_version(u"no digits"); },
               "version without digits throws");
}

void test_xor_cipher() {
  std::vector<std::uint8_t> data;
  for (int i = 0; i < 37; ++i) {
    data.push_back(static_cast<std::uint8_t>(i * 7u + 3u));
  }
  std::vector<std::uint8_t> seed_one;
  for (int i = 0; i < 16; ++i) {
    seed_one.push_back(static_cast<std::uint8_t>(i));
  }
  const std::vector<std::uint8_t> expected = {
      0xA6, 0xF1, 0xDA, 0x2A, 0x85, 0xC2, 0xD1, 0xFA,
      0x4A, 0x45, 0x9D, 0x5F, 0x87, 0xEC, 0xBC, 0x49};
  check(apply_save_xor(seed_one, 1) == expected,
        "xor matches DatXorCipher seed 1");

  const std::vector<std::uint8_t> encrypted = apply_save_xor(data, 12345);
  check(encrypted != data, "xor changes payload");
  check(apply_save_xor(encrypted, 12345) == data, "xor is involutive");
  check(apply_save_xor({}, 12345).empty(), "xor of empty payload");
  expect_throw([] { apply_save_xor({1}, -1); }, "negative xor seed throws");
}

void test_film_block() {
  const std::vector<FilmEntry> entries = {{7, {0x10, 0x20}},
                                          {11, {0x30, 0x40, 0x50}}};
  const std::vector<std::uint8_t> block = encode_film_block(entries);
  const std::vector<FilmEntry> decoded =
      decode_film_block(block.data(), block.size());
  check(decoded.size() == entries.size(), "film entry count");
  check(decoded[0].turn == 7 && decoded[0].payload == entries[0].payload,
        "film entry 0");
  check(decoded[1].turn == 11 && decoded[1].payload == entries[1].payload,
        "film entry 1");
  check(decode_film_block(nullptr, 0).empty(), "empty film block");
  check(decode_film_block(block.data(), 0).empty(), "zero-size film block");

  const std::vector<std::uint8_t> zero_entries =
      compress_save_payload({0, 0, 0, 0});
  check(decode_film_block(zero_entries.data(), zero_entries.size()).empty(),
        "zero film entries");
  const std::vector<std::uint8_t> trailing =
      compress_save_payload({0, 0, 0, 0, 0x42});
  expect_throw([&] { decode_film_block(trailing.data(), trailing.size()); },
               "film block rejects trailing bytes");

  const std::vector<std::uint8_t> invalid =
      compress_save_payload({0x40, 0x42, 0x0F, 0x00});
  expect_throw([&] { decode_film_block(invalid.data(), invalid.size()); },
               "film block rejects impossible entry count");

  std::vector<std::uint8_t> damaged = block;
  damaged[damaged.size() / 2] ^= 0xFF;
  expect_throw([&] { decode_film_block(damaged.data(), damaged.size()); },
               "film block rejects corrupted zlib stream");
}

void test_save_roundtrip() {
  const SaveDocument document = test_document();
  std::size_t envelope_offset = 0;
  std::size_t payload_offset = 0;
  const std::vector<std::uint8_t> manual =
      manual_bytes(document, envelope_offset, payload_offset);
  const std::vector<std::uint8_t> serialized = serialize_save(document);
  check(serialized == manual, "serialized file matches hand-built layout");
  check(header_end_offset(serialized) == 84,
        "eight UTF-16 strings occupy 84 bytes");
  check(envelope_offset == 97, "envelope starts after 84+4+3+4+2 bytes");
  check(payload_offset == envelope_offset + 12,
        "payload starts right after 0x0C envelope");

  const SaveEnvelope on_disk = read_envelope(manual.data() + envelope_offset);
  check(on_disk.compressed_crc32 == document.envelope.compressed_crc32,
        "on-disk CompressedCrc32");
  check(on_disk.xor_seed == document.envelope.xor_seed, "on-disk XorSeed");
  check(on_disk.payload_size ==
            static_cast<std::int32_t>(document.compressed_game_state.size()),
        "on-disk PayloadSize");

  const SaveDocument parsed = parse_save(serialized);
  check(parsed.header.fields == document.header.fields, "eight UTF-16 fields");
  check(parsed.primary_preview.payload == document.primary_preview.payload,
        "primary preview");
  check(parsed.secondary_preview.payload == document.secondary_preview.payload,
        "secondary preview");
  check(parsed.envelope.compressed_crc32 ==
            document.envelope.compressed_crc32 &&
            parsed.envelope.xor_seed == document.envelope.xor_seed &&
            parsed.envelope.payload_size == document.envelope.payload_size,
        "parsed envelope");
  check(parsed.compressed_game_state == document.compressed_game_state,
        "parsed game-state payload");
  check(parsed.film_block == document.film_block, "parsed film block");
  check(serialize_save(parsed) == serialized, "reserialization is stable");

  std::vector<std::uint8_t> raw_state;
  for (int i = 0; i < 64; ++i) {
    raw_state.push_back(static_cast<std::uint8_t>(i));
  }
  check(decode_save_payload(parsed) == raw_state, "game-state inflate");
  const std::vector<FilmEntry> films =
      decode_film_block(parsed.film_block.data(), parsed.film_block.size());
  check(films.size() == 2 && films[0].turn == 7 && films[1].turn == 11,
        "film entries from parsed save");
}

void test_corrupted_saves() {
  const SaveDocument document = test_document();
  std::size_t envelope_offset = 0;
  std::size_t payload_offset = 0;
  const std::vector<std::uint8_t> valid =
      manual_bytes(document, envelope_offset, payload_offset);

  expect_throw([] { parse_save(nullptr, 0); }, "null save buffer throws");
  expect_throw([] { parse_save(std::vector<std::uint8_t>{}); },
               "empty save buffer throws");
  const std::size_t payload_end =
      payload_offset + document.compressed_game_state.size();
  for (std::size_t length = 0; length < payload_end; ++length) {
    expect_throw([&] { parse_save(valid.data(), length); },
                 "truncated save " + std::to_string(length));
  }
  const std::size_t film_cut =
      valid.size() - document.film_block.size() / 2u;
  expect_throw([&] { parse_save(valid.data(), film_cut); },
               "truncated film trailer");

  SaveDocument bad_magic = document;
  bad_magic.header.fields[0] = u"RSX";
  expect_throw([&] { serialize_save(bad_magic); },
               "serializer rejects bad magic");
  SaveDocument bad_post = document;
  bad_post.header.fields[7] = u"EX";
  expect_throw([&] { serialize_save(bad_post); },
               "serializer rejects bad post-signature");

  std::vector<std::uint8_t> mutated = with_field(valid, 0, u"RSX");
  expect_throw([&] { parse_save(mutated); },
               "parser rejects bad pre-signature");
  mutated = with_field(valid, 7, u"EX");
  expect_throw([&] { parse_save(mutated); },
               "parser rejects bad post-signature");
  mutated = with_field(valid, 1, u"v43");
  expect_throw([&] { parse_save(mutated); },
               "parser rejects version below minimum");
  mutated = with_field(valid, 1, u"v168");
  expect_throw([&] { parse_save(mutated); },
               "parser rejects version above current");
  mutated = with_field(valid, 1, u"none");
  expect_throw([&] { parse_save(mutated); },
               "parser rejects version without digits");
  mutated = with_field(valid, 3, u"not-a-number");
  expect_throw([&] { parse_save(mutated); }, "parser rejects invalid turn");
  mutated = with_field(valid, 4, u"NaN");
  expect_throw([&] { parse_save(mutated); }, "parser rejects invalid money");

  for (const auto& version : {u"v43", u"v168", u"none"}) {
    SaveDocument version_doc = document;
    version_doc.header.fields[1] = version;
    expect_throw([&] { serialize_save(version_doc); },
                 "serializer rejects unsupported version");
  }
  SaveDocument nan_doc = document;
  nan_doc.header.fields[3] = u"NaN";
  expect_throw([&] { serialize_save(nan_doc); },
               "serializer rejects non-numeric turn");

  mutated = valid;
  mutated[envelope_offset - 12] = 0xFF;
  expect_throw([&] { parse_save(mutated); },
               "parser rejects negative preview size");

  mutated = valid;
  mutated[envelope_offset + 3] ^= 0x01;
  expect_throw([&] { parse_save(mutated); }, "parser rejects bad CRC");

  mutated = valid;
  mutated[payload_offset] ^= 0x80;
  expect_throw([&] { parse_save(mutated); },
               "parser rejects damaged encrypted payload");

  mutated = valid;
  mutated[envelope_offset + 8] = 0xFF;
  expect_throw([&] { parse_save(mutated); },
               "parser rejects negative payload size");
  mutated = valid;
  for (int i = 0; i < 4; ++i) {
    mutated[envelope_offset + 8 + i] = 0xFF;
  }
  expect_throw([&] { parse_save(mutated); },
               "parser rejects oversized payload");

  SaveDocument invalid_zlib = document;
  invalid_zlib.compressed_game_state = {0x01, 0x02, 0x03, 0x04};
  expect_throw([&] { parse_save(serialize_save(invalid_zlib)); },
               "parser rejects non-zlib payload");

  mutated = valid;
  mutated.back() ^= 0xFF;
  expect_throw([&] { parse_save(mutated); },
               "parser rejects corrupted film block");

  SaveDocument bad_film = document;
  bad_film.film_block.back() ^= 0xFF;
  expect_throw([&] { parse_save(serialize_save(bad_film)); },
               "parser rejects invalid film trailer");
}

} // namespace

int main() {
  test_constants_and_envelope();
  test_version_extraction();
  test_xor_cipher();
  test_film_block();
  test_save_roundtrip();
  test_corrupted_saves();
  if (failures != 0) {
    std::fprintf(stderr, "%d save/load test(s) failed\n", failures);
    return 1;
  }
  return 0;
}
