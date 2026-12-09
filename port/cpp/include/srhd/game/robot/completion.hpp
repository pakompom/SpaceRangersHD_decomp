#pragma once

#include "srhd/game/robot/robot_map.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace srhd::game::robot {

struct CompletionRecord {
  std::int32_t score = 0;
  std::int32_t level = 0;
};

using CompletionDb = std::vector<CompletionRecord>;

inline constexpr std::string_view kCompletionFileName = "robotcomplate.dat";

bool load_completion_db(const std::uint8_t* bytes, std::size_t size,
                        CompletionDb& out);
bool load_completion_db(const std::vector<std::uint8_t>& bytes,
                        CompletionDb& out);

std::vector<std::uint8_t> save_completion_db(const CompletionDb& db);

void record_completion(CompletionDb& db, std::int32_t map_id,
                       std::int32_t score, std::int32_t level);

struct CompletionCounts {
  std::int32_t completed = 0;
  std::int32_t eligible = 0;
};

CompletionCounts get_completion_counts(const std::vector<RobotMapSpec>& defs,
                                       const CompletionDb& db);

std::int32_t get_unlocked_access(const std::vector<RobotMapSpec>& defs,
                                 const CompletionDb& db, std::int32_t category);

} // namespace srhd::game::robot
