#include "srhd/ui/config/sound_group.hpp"

#include "detail/wide_text.hpp"
#include "srhd/ui/config/config_error.hpp"

#include <string>
#include <string_view>

namespace srhd::ui::config {

SoundGroupConfig parse_sound_group(const srhd::resources::ConfigTree& block) {
  SoundGroupConfig config;

  const auto next_time = detail::to_wide(block.get_param("NextTime"));
  if (detail::count_delimited_parts(next_time, L",-") < 2) {
    throw UiConfigError("Invalid NextTime: " + detail::to_narrow(next_time));
  }
  config.min_delay_ms =
      detail::parse_int(detail::extract_delimited_part(next_time, 0, L",-"));
  config.max_delay_ms =
      detail::parse_int(detail::extract_delimited_part(next_time, 1, L",-"));

  if (block.has_param("Section")) {
    config.section = detail::parse_int(detail::to_wide(block.get_param("Section")));
    config.has_section = true;
  }

  for (const auto& entry : block.entries()) {
    if (entry.kind != srhd::resources::ConfigEntryKind::kString) {
      continue;
    }
    const auto name = detail::to_wide(entry.name);
    if (!detail::is_integer_name(name)) {
      continue;
    }
    const std::int32_t weight = detail::extract_digits_to_int(name);
    config.sounds.push_back({detail::to_wide(entry.value), weight});
    config.total_weight += weight;
  }

  return config;
}

} // namespace srhd::ui::config
