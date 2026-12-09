#pragma once

#include "srhd/ui/config/parsers.hpp"
#include "srhd/resources/config_tree.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace srhd::ui::config {

struct ControlConfig {
  std::string style;
  bool has_style = false;

  std::int32_t pos_x = 0;
  std::int32_t pos_y = 0;
  std::wstring pos_depth_name;
  std::optional<std::int32_t> pos_depth;
  bool position_mode_w = false;
  bool has_pos = false;
  bool has_pos_depth_name = false;

  std::wstring pos_z_name;
  std::optional<std::int32_t> pos_z;
  bool has_pos_z = false;

  UiPoint size;
  bool has_size = false;
  UiPoint origin;
  bool has_sme = false;

  std::wstring name;
  bool has_name = false;
  std::wstring help;
  bool has_help = false;

  bool active = true;
  bool has_active = false;
  bool mouse_blocking = false;
  bool has_mouse_blocking = false;
  bool mouse_blocking_test = false;
  bool has_mouse_blocking_test = false;
  bool scroll_update = false;
  bool has_scroll_update = false;
  bool mv_update = false;
  bool has_mv_update = false;
  bool pos_auto_correction = false;
  bool has_pos_auto_correction = false;
  float pos_auto_correction_x_coef = 0.0f;
  bool has_pos_auto_correction_x_coef = false;
  float pos_auto_correction_y_coef = 0.0f;
  bool has_pos_auto_correction_y_coef = false;
};

ControlConfig parse_control_block(const srhd::resources::ConfigTree& block);

} // namespace srhd::ui::config
