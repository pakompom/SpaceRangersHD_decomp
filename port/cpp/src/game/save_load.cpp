#include "srhd/game/save_load.hpp"

#include "srhd/core/byte_reader.hpp"
#include "srhd/core/crc32.hpp"

#include <zlib.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace srhd::game {
namespace {

constexpr std::size_t kMaxInflateSize = 512u * 1024u * 1024u;
constexpr std::int64_t kDatXorModulus = 127773;
constexpr std::int64_t kDatXorRange = 2147483647;

void append_i32(std::vector<std::uint8_t>& out, std::int32_t value) {
  const std::uint32_t bits = static_cast<std::uint32_t>(value);
  out.push_back(static_cast<std::uint8_t>(bits));
  out.push_back(static_cast<std::uint8_t>(bits >> 8));
  out.push_back(static_cast<std::uint8_t>(bits >> 16));
  out.push_back(static_cast<std::uint8_t>(bits >> 24));
}

std::u16string read_wide_string_z(srhd::core::ByteReader& reader) {
  std::u16string result;
  for (;;) {
    const std::uint16_t unit = reader.read_u16();
    if (unit == 0) {
      return result;
    }
    result.push_back(static_cast<char16_t>(unit));
  }
}

void append_wide_string_z(std::vector<std::uint8_t>& out,
                          const std::u16string& value) {
  for (const char16_t unit : value) {
    const std::uint32_t bits = static_cast<std::uint32_t>(unit);
    out.push_back(static_cast<std::uint8_t>(bits));
    out.push_back(static_cast<std::uint8_t>(bits >> 8));
  }
  out.push_back(0);
  out.push_back(0);
}

std::int32_t parse_decimal_i32(const std::u16string& text,
                               const char* field) {
  std::size_t index = 0;
  bool negative = false;
  if (!text.empty() && (text[0] == u'-' || text[0] == u'+')) {
    negative = text[0] == u'-';
    index = 1;
  }
  if (index == text.size()) {
    throw SaveFormatError(std::string("save ") + field + " is not a number");
  }
  std::uint64_t value = 0;
  const std::uint64_t limit = negative ? 2147483648ull : 2147483647ull;
  for (; index < text.size(); ++index) {
    const char16_t unit = text[index];
    if (unit < u'0' || unit > u'9') {
      throw SaveFormatError(std::string("save ") + field + " is not a number");
    }
    value = value * 10u + static_cast<std::uint64_t>(unit - u'0');
    if (value > limit) {
      throw SaveFormatError(std::string("save ") + field + " is out of range");
    }
  }
  if (negative && value == 2147483648ull) {
    return std::numeric_limits<std::int32_t>::min();
  }
  const auto positive = static_cast<std::int32_t>(value);
  return negative ? -positive : positive;
}

std::vector<std::uint8_t> read_length_prefixed(
    srhd::core::ByteReader& reader, const std::uint8_t* bytes) {
  const std::int32_t size = reader.read_i32();
  if (size < 0) {
    throw SaveFormatError("negative length-prefixed block size");
  }
  const auto count = static_cast<std::size_t>(size);
  const std::size_t start = reader.offset();
  reader.skip(count);
  return std::vector<std::uint8_t>(bytes + start, bytes + start + count);
}

std::vector<std::uint8_t> inflate_zlib(const std::uint8_t* bytes,
                                       std::size_t size) {
  if (bytes == nullptr || size == 0 || size > kMaxInflateSize) {
    throw SaveFormatError("empty or oversized zlib block");
  }
  std::size_t capacity = std::max<std::size_t>(4096u, size * 4u);
  for (;;) {
    std::vector<std::uint8_t> output(capacity);
    uLongf actual = static_cast<uLongf>(capacity);
    const int result = uncompress(output.data(), &actual, bytes,
                                  static_cast<uLong>(size));
    if (result == Z_OK) {
      output.resize(actual);
      return output;
    }
    if (result != Z_BUF_ERROR || capacity > kMaxInflateSize / 2u) {
      throw SaveFormatError("corrupted zlib block");
    }
    capacity *= 2u;
  }
}

std::vector<std::uint8_t> deflate_zlib(const std::uint8_t* bytes,
                                       std::size_t size) {
  std::vector<std::uint8_t> output(compressBound(static_cast<uLong>(size)));
  uLongf actual = static_cast<uLongf>(output.size());
  const int result = compress2(output.data(), &actual, bytes,
                               static_cast<uLong>(size), Z_DEFAULT_COMPRESSION);
  if (result != Z_OK) {
    throw SaveFormatError("could not compress save payload");
  }
  output.resize(actual);
  return output;
}

void check_header(const SaveHeader& header) {
  if (header.fields.size() != SaveHeader::kFieldCount) {
    throw SaveFormatError("save header must contain eight strings");
  }
  if (header.fields[0] != u"RSG") {
    throw SaveFormatError("bad pre-signature of save file");
  }
  if (header.fields[7] != u"EZ") {
    throw SaveFormatError("bad post-signature of save file");
  }
  const std::int32_t version = extract_save_version(header.fields[1]);
  if (version < static_cast<std::int32_t>(kMinimumLoadableSaveVersion) ||
      version > static_cast<std::int32_t>(kCurrentSaveVersion)) {
    throw SaveFormatError("unsupported save version");
  }
  parse_decimal_i32(header.fields[3], "turn");
  parse_decimal_i32(header.fields[4], "money");
}

} // namespace

SaveFormatError::SaveFormatError(const std::string& message)
    : std::runtime_error(message) {}

SaveEnvelope read_envelope(const std::uint8_t* bytes) {
  if (bytes == nullptr) {
    throw SaveFormatError("null save state envelope");
  }
  SaveEnvelope envelope;
  envelope.compressed_crc32 = srhd::core::decode_u32_le(bytes);
  envelope.xor_seed = srhd::core::decode_i32_le(bytes + 4);
  envelope.payload_size = srhd::core::decode_i32_le(bytes + 8);
  return envelope;
}

void write_envelope(const SaveEnvelope& envelope, std::uint8_t* bytes) {
  if (bytes == nullptr) {
    throw SaveFormatError("null save state envelope");
  }
  const std::uint32_t crc = envelope.compressed_crc32;
  const std::uint32_t seed = static_cast<std::uint32_t>(envelope.xor_seed);
  const std::uint32_t size = static_cast<std::uint32_t>(envelope.payload_size);
  bytes[0] = static_cast<std::uint8_t>(crc);
  bytes[1] = static_cast<std::uint8_t>(crc >> 8);
  bytes[2] = static_cast<std::uint8_t>(crc >> 16);
  bytes[3] = static_cast<std::uint8_t>(crc >> 24);
  bytes[4] = static_cast<std::uint8_t>(seed);
  bytes[5] = static_cast<std::uint8_t>(seed >> 8);
  bytes[6] = static_cast<std::uint8_t>(seed >> 16);
  bytes[7] = static_cast<std::uint8_t>(seed >> 24);
  bytes[8] = static_cast<std::uint8_t>(size);
  bytes[9] = static_cast<std::uint8_t>(size >> 8);
  bytes[10] = static_cast<std::uint8_t>(size >> 16);
  bytes[11] = static_cast<std::uint8_t>(size >> 24);
}

std::int32_t extract_save_version(const std::u16string& text) {
  std::uint32_t value = 0;
  bool found = false;
  for (const char16_t unit : text) {
    if (unit >= u'0' && unit <= u'9') {
      value = value * 10u + static_cast<std::uint32_t>(unit - u'0');
      found = true;
    }
  }
  if (!found) {
    throw SaveFormatError("save version has no digits");
  }
  std::int32_t result = 0;
  std::memcpy(&result, &value, sizeof(result));
  return result;
}

std::vector<std::uint8_t> apply_save_xor(const std::vector<std::uint8_t>& data,
                                         std::int32_t seed) {
  if (seed < 0) {
    throw SaveFormatError("negative save xor seed");
  }
  std::int64_t state = seed;
  std::vector<std::uint8_t> result = data;
  for (std::uint8_t& byte : result) {
    const std::int64_t quotient = state / kDatXorModulus;
    const std::int64_t remainder = state % kDatXorModulus;
    state = 16807 * remainder - 2836 * quotient;
    if (state <= 0) {
      state += kDatXorRange;
    }
    byte ^= static_cast<std::uint8_t>(state - 1);
  }
  return result;
}

std::vector<std::uint8_t> compress_save_payload(
    const std::vector<std::uint8_t>& raw_state) {
  return deflate_zlib(raw_state.data(), raw_state.size());
}

std::vector<std::uint8_t> decode_save_payload(const SaveDocument& document) {
  return inflate_zlib(document.compressed_game_state.data(),
                      document.compressed_game_state.size());
}

std::vector<std::uint8_t> encode_film_block(
    const std::vector<FilmEntry>& entries) {
  if (entries.size() >
      static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
    throw SaveFormatError("too many film entries");
  }
  std::vector<std::uint8_t> raw;
  append_i32(raw, static_cast<std::int32_t>(entries.size()));
  for (const FilmEntry& entry : entries) {
    if (entry.payload.size() >
        static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
      throw SaveFormatError("film entry is too large");
    }
    append_i32(raw, entry.turn);
    append_i32(raw, static_cast<std::int32_t>(entry.payload.size()));
    raw.insert(raw.end(), entry.payload.begin(), entry.payload.end());
  }
  return deflate_zlib(raw.data(), raw.size());
}

std::vector<FilmEntry> decode_film_block(const std::uint8_t* bytes,
                                         std::size_t size) {
  if (bytes == nullptr || size == 0) {
    return {};
  }
  try {
    const std::vector<std::uint8_t> raw = inflate_zlib(bytes, size);
    srhd::core::ByteReader reader(raw.data(), raw.size());
    const std::int32_t count = reader.read_i32();
    if (count < 0 ||
        static_cast<std::uint64_t>(count) * 8u > reader.remaining()) {
      throw SaveFormatError("invalid film entry count");
    }
    std::vector<FilmEntry> entries;
    entries.reserve(static_cast<std::size_t>(count));
    for (std::int32_t i = 0; i < count; ++i) {
      FilmEntry entry;
      entry.turn = reader.read_i32();
      const std::int32_t entry_size = reader.read_i32();
      if (entry_size < 0) {
        throw SaveFormatError("negative film entry size");
      }
      const std::size_t start = reader.offset();
      reader.skip(static_cast<std::size_t>(entry_size));
      entry.payload.assign(raw.begin() + static_cast<std::ptrdiff_t>(start),
                           raw.begin() +
                               static_cast<std::ptrdiff_t>(start + entry_size));
      entries.push_back(std::move(entry));
    }
    if (reader.remaining() != 0) {
      throw SaveFormatError("trailing bytes in film block");
    }
    return entries;
  } catch (const SaveFormatError&) {
    throw;
  } catch (const std::exception& error) {
    throw SaveFormatError(std::string("corrupted film block: ") +
                          error.what());
  }
}

SaveDocument parse_save(const std::uint8_t* bytes, std::size_t size) {
  if (bytes == nullptr || size == 0) {
    throw SaveFormatError("empty save buffer");
  }
  try {
    srhd::core::ByteReader reader(bytes, size);
    SaveDocument document;

    for (std::size_t i = 0; i < SaveHeader::kFieldCount; ++i) {
      document.header.fields[i] = read_wide_string_z(reader);
    }
    check_header(document.header);

    document.primary_preview.payload = read_length_prefixed(reader, bytes);
    document.secondary_preview.payload = read_length_prefixed(reader, bytes);

    document.envelope.compressed_crc32 = reader.read_u32();
    document.envelope.xor_seed = reader.read_i32();
    document.envelope.payload_size = reader.read_i32();
    if (document.envelope.payload_size < 0 ||
        static_cast<std::size_t>(document.envelope.payload_size) >
            reader.remaining()) {
      throw SaveFormatError("invalid game state payload size");
    }

    const std::size_t payload_start = reader.offset();
    reader.skip(static_cast<std::size_t>(document.envelope.payload_size));
    const std::vector<std::uint8_t> encrypted(
        bytes + payload_start, bytes + reader.offset());
    document.compressed_game_state =
        apply_save_xor(encrypted, document.envelope.xor_seed);
    if (srhd::core::crc32_compute(document.compressed_game_state.data(),
                                  document.compressed_game_state.size()) !=
        document.envelope.compressed_crc32) {
      throw SaveFormatError("Integrity check fail");
    }
    if (document.compressed_game_state.empty()) {
      throw SaveFormatError("empty game state payload");
    }
    (void)inflate_zlib(document.compressed_game_state.data(),
                       document.compressed_game_state.size());

    const std::size_t film_start = reader.offset();
    document.film_block.assign(bytes + film_start, bytes + size);
    (void)decode_film_block(document.film_block.data(),
                            document.film_block.size());
    return document;
  } catch (const SaveFormatError&) {
    throw;
  } catch (const std::exception& error) {
    throw SaveFormatError(std::string("corrupted save: ") + error.what());
  }
}

SaveDocument parse_save(const std::vector<std::uint8_t>& bytes) {
  return parse_save(bytes.data(), bytes.size());
}

std::vector<std::uint8_t> serialize_save(const SaveDocument& document) {
  check_header(document.header);
  if (document.compressed_game_state.empty()) {
    throw SaveFormatError("empty game state payload");
  }
  if (document.compressed_game_state.size() >
      static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
    throw SaveFormatError("game state payload is too large");
  }

  std::vector<std::uint8_t> out;
  for (const std::u16string& field : document.header.fields) {
    append_wide_string_z(out, field);
  }
  for (const SavePreview* preview :
       {&document.primary_preview, &document.secondary_preview}) {
    append_i32(out, static_cast<std::int32_t>(preview->payload.size()));
    out.insert(out.end(), preview->payload.begin(), preview->payload.end());
  }

  const std::uint32_t crc = srhd::core::crc32_compute(
      document.compressed_game_state.data(),
      document.compressed_game_state.size());
  const std::vector<std::uint8_t> encrypted = apply_save_xor(
      document.compressed_game_state, document.envelope.xor_seed);
  std::array<std::uint8_t, SaveEnvelope::kSerializedSize> envelope_bytes{};
  write_envelope({crc, document.envelope.xor_seed,
                  static_cast<std::int32_t>(encrypted.size())},
                 envelope_bytes.data());
  out.insert(out.end(), envelope_bytes.begin(), envelope_bytes.end());
  out.insert(out.end(), encrypted.begin(), encrypted.end());
  out.insert(out.end(), document.film_block.begin(), document.film_block.end());
  return out;
}

} // namespace srhd::game
