#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace srhd::game::quests {

inline constexpr std::int32_t kMaxQuestId = 10000;

std::optional<std::vector<std::int32_t>> load_completion_data(
    const std::uint8_t* bytes, std::size_t size);
std::optional<std::vector<std::int32_t>> load_completion_data(
    const std::vector<std::uint8_t>& bytes);

std::vector<std::uint8_t> save_completion_data(
    const std::vector<std::int32_t>& data);

void record_completion(std::vector<std::int32_t>& data, std::int32_t quest_id,
                       std::int32_t value, std::int32_t status);

} // namespace srhd::game::quests
