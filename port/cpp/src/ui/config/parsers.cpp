#include "srhd/ui/config/parsers.hpp"

#include "detail/wide_text.hpp"
#include "srhd/ui/config/config_error.hpp"

#include <initializer_list>
#include <string>
#include <utility>

namespace srhd::ui::config {
namespace {

template <typename Enum>
Enum parse_named_enum(
    std::wstring_view name,
    std::initializer_list<std::pair<std::wstring_view, Enum>> entries,
    const std::string& error_prefix) {
  for (const auto& entry : entries) {
    if (name == entry.first) {
      return entry.second;
    }
  }
  throw UiConfigError(error_prefix + ". name=" + detail::to_narrow(name));
}

} // namespace

ImageKindX parse_image_kind_x_name(std::wstring_view name) {
  return parse_named_enum<ImageKindX>(
      name,
      {{L"LeftFill", ImageKindX::kLeftFill},
       {L"CenterFill", ImageKindX::kCenterFill},
       {L"RightFill", ImageKindX::kRightFill},
       {L"Left", ImageKindX::kLeft},
       {L"Center", ImageKindX::kCenter},
       {L"Right", ImageKindX::kRight}},
      "GetITDXbyNameGI");
}

ImageKindY parse_image_kind_y_name(std::wstring_view name) {
  return parse_named_enum<ImageKindY>(
      name,
      {{L"TopFill", ImageKindY::kTopFill},
       {L"CenterFill", ImageKindY::kCenterFill},
       {L"BottomFill", ImageKindY::kBottomFill},
       {L"Top", ImageKindY::kTop},
       {L"Center", ImageKindY::kCenter},
       {L"Bottom", ImageKindY::kBottom}},
      "GetITDYbyNameGI");
}

TextAlignX parse_text_align_x_name(std::wstring_view name) {
  return parse_named_enum<TextAlignX>(
      name,
      {{L"Left", TextAlignX::kLeft},
       {L"Center", TextAlignX::kCenter},
       {L"Right", TextAlignX::kRight},
       {L"Auto", TextAlignX::kAuto}},
      "GetTTAXbyNameGI");
}

TextAlignY parse_text_align_y_name(std::wstring_view name) {
  return parse_named_enum<TextAlignY>(
      name,
      {{L"Top", TextAlignY::kTop},
       {L"Center", TextAlignY::kCenter},
       {L"CenterEx", TextAlignY::kCenterEx},
       {L"Bottom", TextAlignY::kBottom},
       {L"Auto", TextAlignY::kAuto}},
      "GetTTAYbyNameGI");
}

bool parse_enabled_name_gi(std::wstring_view name) {
  return name == L"Yes" || name == L"yes" || name == L"True" ||
         name == L"true" || name == L"TRUE" || name == L"1";
}

std::uint32_t get_color(std::wstring_view color_text) {
  if (detail::count_delimited_parts(color_text, L",") < 3) {
    throw UiConfigError("GetColorGI. color=" + detail::to_narrow(color_text));
  }
  const auto red = static_cast<std::uint8_t>(
      detail::parse_int(detail::extract_delimited_part(color_text, 0, L",")));
  const auto green = static_cast<std::uint8_t>(
      detail::parse_int(detail::extract_delimited_part(color_text, 1, L",")));
  const auto blue = static_cast<std::uint8_t>(
      detail::parse_int(detail::extract_delimited_part(color_text, 2, L",")));
  return (static_cast<std::uint32_t>(red) << 16) |
         (static_cast<std::uint32_t>(green) << 8) |
         static_cast<std::uint32_t>(blue);
}

UiPoint get_point(std::wstring_view point_text) {
  if (detail::count_delimited_parts(point_text, L",") < 2) {
    throw UiConfigError("GetPointGI. tstr=" + detail::to_narrow(point_text));
  }
  return {detail::parse_int(detail::extract_delimited_part(point_text, 0, L",")),
          detail::parse_int(detail::extract_delimited_part(point_text, 1, L","))};
}

UiFloatPoint get_float_point(std::wstring_view point_text) {
  if (detail::count_delimited_parts(point_text, L",") < 2) {
    throw UiConfigError("GetFloatPointGI. tstr=" +
                        detail::to_narrow(point_text));
  }
  return {detail::parse_decimal(
              detail::extract_delimited_part(point_text, 0, L",")),
          detail::parse_decimal(
              detail::extract_delimited_part(point_text, 1, L","))};
}

UiRect get_rect(std::wstring_view rect_text) {
  if (detail::count_delimited_parts(rect_text, L",") < 4) {
    throw UiConfigError("GetRectGI. tstr=" + detail::to_narrow(rect_text));
  }
  return {detail::parse_int(detail::extract_delimited_part(rect_text, 0, L",")),
          detail::parse_int(detail::extract_delimited_part(rect_text, 1, L",")),
          detail::parse_int(detail::extract_delimited_part(rect_text, 2, L",")),
          detail::parse_int(detail::extract_delimited_part(rect_text, 3, L","))};
}

int parse_auto_geometry_flags_gi(std::wstring_view values) {
  int flags = 0;
  const int count = detail::count_delimited_parts(values, L",");
  for (int index = 0; index < count; ++index) {
    const auto part = detail::lowercase_ascii(
        detail::trim(detail::extract_delimited_part(values, index, L",")));
    if (part == L"pos") {
      flags |= 1;
    } else if (part == L"size") {
      flags |= 2;
    }
  }
  return flags;
}

} // namespace srhd::ui::config
