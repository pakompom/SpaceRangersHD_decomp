#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace srhd::game {

inline constexpr std::uint32_t kCurrentSaveVersion = 167;
inline constexpr std::uint32_t kMinimumLoadableSaveVersion = 44;

class SaveFormatError : public std::runtime_error {
public:
  explicit SaveFormatError(const std::string& message);
};

struct SaveEnvelope {
  std::uint32_t compressed_crc32 = 0;
  std::int32_t xor_seed = 0;
  std::int32_t payload_size = 0;

  static constexpr std::size_t kSerializedSize = 0x0C;
};

SaveEnvelope read_envelope(const std::uint8_t* bytes);
void write_envelope(const SaveEnvelope& envelope, std::uint8_t* bytes);

struct SaveHeader {
  static constexpr std::size_t kFieldCount = 8;
  std::array<std::u16string, kFieldCount> fields;
};

std::int32_t extract_save_version(const std::u16string& text);

struct SavePreview {
  std::vector<std::uint8_t> payload;
};

struct FilmEntry {
  std::int32_t turn = 0;
  std::vector<std::uint8_t> payload;
};

struct SaveDocument {
  SaveHeader header;
  SavePreview primary_preview;
  SavePreview secondary_preview;
  SaveEnvelope envelope;
  std::vector<std::uint8_t> compressed_game_state;
  std::vector<std::uint8_t> film_block;
};

SaveDocument parse_save(const std::uint8_t* bytes, std::size_t size);
SaveDocument parse_save(const std::vector<std::uint8_t>& bytes);

std::vector<std::uint8_t> serialize_save(const SaveDocument& document);

std::vector<std::uint8_t> compress_save_payload(
    const std::vector<std::uint8_t>& raw_state);
std::vector<std::uint8_t> decode_save_payload(const SaveDocument& document);
std::vector<std::uint8_t> apply_save_xor(
    const std::vector<std::uint8_t>& data, std::int32_t seed);

std::vector<std::uint8_t> encode_film_block(
    const std::vector<FilmEntry>& entries);
std::vector<FilmEntry> decode_film_block(const std::uint8_t* bytes,
                                         std::size_t size);

} // namespace srhd::game
