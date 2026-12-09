#pragma once

#include "srhd/resources/config_tree.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace srhd::ui::config {

struct SoundGroupEntry {
  std::wstring name;
  std::int32_t weight = 0;
};

struct SoundGroupConfig {
  std::int32_t min_delay_ms = 0;
  std::int32_t max_delay_ms = 0;
  std::int32_t section = 0;
  bool has_section = false;
  std::vector<SoundGroupEntry> sounds;
  std::int32_t total_weight = 0;
};

SoundGroupConfig parse_sound_group(const srhd::resources::ConfigTree& block);

} // namespace srhd::ui::config
