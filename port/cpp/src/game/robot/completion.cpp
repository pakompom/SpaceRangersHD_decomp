#include "srhd/game/robot/completion.hpp"

#include "srhd/core/crc32.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace srhd::game::robot {
namespace {

std::uint32_t load_u32(const std::uint8_t* bytes) {
  std::uint32_t value = 0;
  for (std::size_t index = 0; index < 4; ++index) {
    value |= static_cast<std::uint32_t>(bytes[index]) << (8 * index);
  }
  return value;
}

void put_u32(std::vector<std::uint8_t>& bytes, std::size_t offset,
             std::uint32_t value) {
  bytes[offset] = static_cast<std::uint8_t>(value);
  bytes[offset + 1] = static_cast<std::uint8_t>(value >> 8);
  bytes[offset + 2] = static_cast<std::uint8_t>(value >> 16);
  bytes[offset + 3] = static_cast<std::uint8_t>(value >> 24);
}

} // namespace

bool load_completion_db(const std::uint8_t* bytes, std::size_t size,
                        CompletionDb& out) {
  if (bytes == nullptr || size < 8) {
    return false;
  }
  if (load_u32(bytes) != srhd::core::crc32_compute(bytes + 4, size - 4)) {
    return false;
  }
  const auto raw_count =
      static_cast<std::int32_t>(load_u32(bytes + 4));
  if (raw_count < 0 || (raw_count % 2) != 0 ||
      static_cast<std::size_t>(raw_count) > (size - 8) / 4) {
    return false;
  }
  CompletionDb parsed;
  parsed.reserve(static_cast<std::size_t>(raw_count) / 2);
  for (std::int32_t index = 0; index < raw_count; index += 2) {
    const std::size_t offset = 8 + static_cast<std::size_t>(index) * 4;
    CompletionRecord record;
    record.score = static_cast<std::int32_t>(load_u32(bytes + offset));
    record.level = static_cast<std::int32_t>(load_u32(bytes + offset + 4));
    parsed.push_back(record);
  }
  out = std::move(parsed);
  return true;
}

bool load_completion_db(const std::vector<std::uint8_t>& bytes,
                        CompletionDb& out) {
  return load_completion_db(bytes.data(), bytes.size(), out);
}

std::vector<std::uint8_t> save_completion_db(const CompletionDb& db) {
  if (db.size() > (std::numeric_limits<std::size_t>::max() - 8) / 8 ||
      db.size() > std::numeric_limits<std::uint32_t>::max() / 2u) {
    throw std::length_error("robot completion database is too large");
  }
  const auto raw_count = static_cast<std::uint32_t>(db.size()) * 2u;
  std::vector<std::uint8_t> bytes(8 + db.size() * 8, 0);
  put_u32(bytes, 4, raw_count);
  for (std::size_t index = 0; index < db.size(); ++index) {
    put_u32(bytes, 8 + index * 8,
            static_cast<std::uint32_t>(db[index].score));
    put_u32(bytes, 12 + index * 8,
            static_cast<std::uint32_t>(db[index].level));
  }
  put_u32(bytes, 0,
          srhd::core::crc32_compute(bytes.data() + 4, bytes.size() - 4));
  return bytes;
}

void record_completion(CompletionDb& db, std::int32_t map_id,
                       std::int32_t score, std::int32_t level) {
  if (map_id < 0) {
    return;
  }
  const auto index = static_cast<std::size_t>(map_id);
  if (db.size() <= index) {
    db.resize(index + 1);
  }
  CompletionRecord& record = db[index];
  if (record.level > level) {
    return;
  }
  if (record.score == 0 || record.level < level) {
    record.score = score;
  } else {
    record.score = std::min(record.score, score);
  }
  record.level = level;
}

CompletionCounts get_completion_counts(const std::vector<RobotMapSpec>& defs,
                                       const CompletionDb& db) {
  CompletionCounts counts;
  for (const RobotMapSpec& spec : defs) {
    if (spec.group < 0 || spec.group > 2) {
      continue;
    }
    ++counts.eligible;
    if (spec.id >= 0 && static_cast<std::size_t>(spec.id) < db.size() &&
        db[static_cast<std::size_t>(spec.id)].level != 0) {
      ++counts.completed;
    }
  }
  return counts;
}

std::int32_t get_unlocked_access(const std::vector<RobotMapSpec>& defs,
                                 const CompletionDb& db,
                                 std::int32_t category) {
  std::vector<const RobotMapSpec*> slots;
  for (const RobotMapSpec& spec : defs) {
    if (spec.group == category) {
      slots.push_back(&spec);
    }
  }
  std::stable_sort(slots.begin(), slots.end(),
                   [](const RobotMapSpec* left, const RobotMapSpec* right) {
                     return left->access < right->access;
                   });

  std::int32_t result = 0;
  std::size_t index = 0;
  while (index < slots.size()) {
    const std::int32_t access = slots[index]->access;
    std::int32_t count = 0;
    std::int32_t completed = 0;
    while (index + static_cast<std::size_t>(count) < slots.size() &&
           slots[index + static_cast<std::size_t>(count)]->access == access) {
      const std::int32_t map_id =
          slots[index + static_cast<std::size_t>(count)]->id;
      if (map_id >= 0 && static_cast<std::size_t>(map_id) < db.size() &&
          db[static_cast<std::size_t>(map_id)].level != 0) {
        ++completed;
      }
      ++count;
    }
    result = access;
    if (access > 0 && completed < count - 1) {
      break;
    }
    index += static_cast<std::size_t>(count);
  }
  if (result == 0) {
    result = 1;
  }
  return result;
}

} // namespace srhd::game::robot
