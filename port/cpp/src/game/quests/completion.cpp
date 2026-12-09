#include "srhd/game/quests/completion.hpp"

#include "srhd/core/crc32.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

namespace srhd::game::quests {
namespace {

void put_u32(std::vector<std::uint8_t>& bytes, std::size_t offset,
             std::uint32_t value) {
  bytes[offset] = static_cast<std::uint8_t>(value);
  bytes[offset + 1] = static_cast<std::uint8_t>(value >> 8);
  bytes[offset + 2] = static_cast<std::uint8_t>(value >> 16);
  bytes[offset + 3] = static_cast<std::uint8_t>(value >> 24);
}

std::uint32_t load_u32(const std::uint8_t* bytes) {
  std::uint32_t value = 0;
  for (std::size_t index = 0; index < 4; ++index) {
    value |= static_cast<std::uint32_t>(bytes[index]) << (8 * index);
  }
  return value;
}

} // namespace

std::optional<std::vector<std::int32_t>> load_completion_data(
    const std::uint8_t* bytes, std::size_t size) {
  if (bytes == nullptr || size < 8) {
    return std::nullopt;
  }
  const std::uint32_t stored_crc = load_u32(bytes);
  const std::uint32_t actual_crc = srhd::core::crc32_compute(bytes + 4, size - 4);
  if (stored_crc != actual_crc) {
    return std::nullopt;
  }
  const std::int32_t raw_count = static_cast<std::int32_t>(load_u32(bytes + 4));
  if (raw_count < 0) {
    return std::nullopt;
  }
  const auto count = static_cast<std::size_t>(raw_count);
  if (count > (size - 8) / 4) {
    return std::nullopt;
  }
  std::vector<std::int32_t> data;
  data.reserve(count);
  for (std::size_t index = 0; index < count; ++index) {
    data.push_back(static_cast<std::int32_t>(
        load_u32(bytes + 8 + index * 4)));
  }
  return data;
}

std::optional<std::vector<std::int32_t>> load_completion_data(
    const std::vector<std::uint8_t>& bytes) {
  return load_completion_data(bytes.data(), bytes.size());
}

std::vector<std::uint8_t> save_completion_data(
    const std::vector<std::int32_t>& data) {
  if (data.size() >
      (std::numeric_limits<std::size_t>::max() - 8) / 4) {
    throw std::length_error("completion data is too large");
  }
  std::vector<std::uint8_t> bytes(8 + data.size() * 4, 0);
  put_u32(bytes, 4, static_cast<std::uint32_t>(data.size()));
  for (std::size_t index = 0; index < data.size(); ++index) {
    put_u32(bytes, 8 + index * 4,
            static_cast<std::uint32_t>(data[index]));
  }
  put_u32(bytes, 0,
          srhd::core::crc32_compute(bytes.data() + 4, bytes.size() - 4));
  return bytes;
}

void record_completion(std::vector<std::int32_t>& data, std::int32_t quest_id,
                       std::int32_t value, std::int32_t status) {
  if (quest_id < 0 || quest_id >= kMaxQuestId) {
    return;
  }
  const std::size_t count = data.size() / 2;
  const auto index = static_cast<std::size_t>(quest_id);
  if (index >= count) {
    data.resize((index + 1) * 2, 0);
  }
  const std::size_t value_index = index * 2;
  const std::size_t status_index = value_index + 1;
  if (data[status_index] > status) {
    return;
  }
  if (data[value_index] == 0 || data[status_index] < status) {
    data[value_index] = value;
  } else {
    data[value_index] = std::min(data[value_index], value);
  }
  data[status_index] = status;
}

} // namespace srhd::game::quests
