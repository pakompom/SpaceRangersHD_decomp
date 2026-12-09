#include "srhd/ui/config/control_config.hpp"

#include "detail/wide_text.hpp"
#include "srhd/ui/config/parsers.hpp"

#include <string>
#include <string_view>

namespace srhd::ui::config {
namespace {

void parse_position(ControlConfig& config, std::wstring_view text) {
  config.has_pos = true;
  const int count = detail::count_delimited_parts(text, L",");
  if (count >= 2) {
    config.pos_x = detail::parse_int(detail::extract_delimited_part(text, 0, L","));
    config.pos_y = detail::parse_int(detail::extract_delimited_part(text, 1, L","));
  }
  if (count >= 3) {
    config.pos_depth_name = std::wstring(
        detail::extract_delimited_part(text, 2, L","));
    config.has_pos_depth_name = true;
    config.pos_depth = detail::try_int(config.pos_depth_name);
  }
  if (count >= 4) {
    config.position_mode_w =
        detail::trim(detail::extract_delimited_part(text, 3, L",")) == L"w";
  }
}

} // namespace

ControlConfig parse_control_block(const srhd::resources::ConfigTree& block) {
  ControlConfig config;

  if (block.has_param("Style")) {
    config.style = block.get_param("Style");
    config.has_style = true;
  }
  if (block.has_param("Pos")) {
    parse_position(config, detail::to_wide(block.get_param("Pos")));
  }
  if (block.has_param("PosZ")) {
    config.pos_z_name = detail::to_wide(block.get_param("PosZ"));
    config.pos_z = detail::try_int(config.pos_z_name);
    config.has_pos_z = true;
  }
  if (block.has_param("Size")) {
    config.size = get_point(detail::to_wide(block.get_param("Size")));
    config.has_size = true;
  }
  if (block.has_param("Sme")) {
    config.origin = get_point(detail::to_wide(block.get_param("Sme")));
    config.has_sme = true;
  }
  if (block.has_param("Name")) {
    config.name = std::wstring(detail::trim(detail::to_wide(block.get_param("Name"))));
    config.has_name = true;
  }
  if (block.has_param("Help")) {
    config.help = std::wstring(detail::trim(detail::to_wide(block.get_param("Help"))));
    config.has_help = true;
  }
  if (block.has_param("Active")) {
    config.active = detail::trim(detail::to_wide(block.get_param("Active"))) != L"False";
    config.has_active = true;
  }
  if (block.has_param("MouseBlocking")) {
    config.mouse_blocking = parse_enabled_name_gi(
        detail::trim(detail::to_wide(block.get_param("MouseBlocking"))));
    config.has_mouse_blocking = true;
  }
  if (block.has_param("MouseBlockingTest")) {
    config.mouse_blocking_test = parse_enabled_name_gi(
        detail::trim(detail::to_wide(block.get_param("MouseBlockingTest"))));
    config.has_mouse_blocking_test = true;
  }
  if (block.has_param("ScrollUpdate")) {
    config.scroll_update = parse_enabled_name_gi(
        detail::trim(detail::to_wide(block.get_param("ScrollUpdate"))));
    config.has_scroll_update = true;
  }
  if (block.has_param("MVUpdate")) {
    config.mv_update = parse_enabled_name_gi(
        detail::trim(detail::to_wide(block.get_param("MVUpdate"))));
    config.has_mv_update = true;
  }
  if (block.has_param("PosAutoCorrection")) {
    config.pos_auto_correction = parse_enabled_name_gi(
        detail::trim(detail::to_wide(block.get_param("PosAutoCorrection"))));
    config.has_pos_auto_correction = true;
  }
  if (block.has_param("PosAutoCorrectionXCoef")) {
    config.pos_auto_correction_x_coef = detail::parse_decimal(
        detail::trim(detail::to_wide(block.get_param("PosAutoCorrectionXCoef"))));
    config.has_pos_auto_correction_x_coef = true;
  }
  if (block.has_param("PosAutoCorrectionYCoef")) {
    config.pos_auto_correction_y_coef = detail::parse_decimal(
        detail::trim(detail::to_wide(block.get_param("PosAutoCorrectionYCoef"))));
    config.has_pos_auto_correction_y_coef = true;
  }
  return config;
}

} // namespace srhd::ui::config
