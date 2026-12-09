#pragma once

#include <cstdint>
#include <string_view>

namespace srhd::ui::config {

enum class ImageKindX : std::uint8_t {
  kLeftFill = 0,
  kCenterFill = 1,
  kRightFill = 2,
  kLeft = 3,
  kCenter = 4,
  kRight = 5,
};

enum class ImageKindY : std::uint8_t {
  kTopFill = 0,
  kCenterFill = 1,
  kBottomFill = 2,
  kTop = 3,
  kCenter = 4,
  kBottom = 5,
};

enum class TextAlignX : std::uint8_t {
  kLeft = 0,
  kCenter = 1,
  kRight = 2,
  kAuto = 3,
};

enum class TextAlignY : std::uint8_t {
  kTop = 0,
  kCenter = 1,
  kCenterEx = 2,
  kBottom = 3,
  kAuto = 4,
};

struct UiPoint {
  std::int32_t x = 0;
  std::int32_t y = 0;
};

struct UiFloatPoint {
  float x = 0.0f;
  float y = 0.0f;
};

struct UiRect {
  std::int32_t left = 0;
  std::int32_t top = 0;
  std::int32_t right = 0;
  std::int32_t bottom = 0;
};

inline bool operator==(const UiPoint& left, const UiPoint& right) {
  return left.x == right.x && left.y == right.y;
}

inline bool operator==(const UiFloatPoint& left, const UiFloatPoint& right) {
  return left.x == right.x && left.y == right.y;
}

inline bool operator==(const UiRect& left, const UiRect& right) {
  return left.left == right.left && left.top == right.top &&
         left.right == right.right && left.bottom == right.bottom;
}

ImageKindX parse_image_kind_x_name(std::wstring_view name);

ImageKindY parse_image_kind_y_name(std::wstring_view name);

TextAlignX parse_text_align_x_name(std::wstring_view name);

TextAlignY parse_text_align_y_name(std::wstring_view name);

bool parse_enabled_name_gi(std::wstring_view name);

std::uint32_t get_color(std::wstring_view color_text);

UiPoint get_point(std::wstring_view point_text);

UiFloatPoint get_float_point(std::wstring_view point_text);

UiRect get_rect(std::wstring_view rect_text);

int parse_auto_geometry_flags_gi(std::wstring_view values);

inline std::uint32_t get_color_gi(std::wstring_view color_text) {
  return get_color(color_text);
}

inline UiPoint get_point_gi(std::wstring_view point_text) {
  return get_point(point_text);
}

inline UiFloatPoint get_float_point_gi(std::wstring_view point_text) {
  return get_float_point(point_text);
}

inline UiRect get_rect_gi(std::wstring_view rect_text) {
  return get_rect(rect_text);
}

} // namespace srhd::ui::config
