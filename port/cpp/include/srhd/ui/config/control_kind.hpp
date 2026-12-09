#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace srhd::ui::config {

enum class ControlKind : std::uint8_t {
  kPanel = 0,
  kPanelScrollBar = 1,
  kWindow = 2,
  kSimpleImage = 3,
  kTransImage = 4,
  kAlphaImage = 5,
  kRotateImage = 6,
  kRotateImage2 = 7,
  kRotateImage5 = 8,
  kRotateImageGAI = 9,
  kRotateImageGai = 9,
  kImage = 10,
  kInfiniteImage = 11,
  kAImage = 12,
  kGI = 13,
  kGi = 13,
  kGAI = 14,
  kGai = 14,
  kGAIFile = 15,
  kGaiFile = 15,
  kMultiImage = 16,
  kDoor = 17,
  kSimpleButton = 18,
  kTextButton = 19,
  kGraphButton = 20,
  kZone = 21,
  kLabel = 22,
  kEdit = 23,
  kScrollBar = 24,
  kCountBar = 25,
  kSBPath = 26,
  kSbPath = 26,
  kStatusBar = 27,
  kPlanet = 28,
  kPlanetButton = 29,
  kCheckBox = 30,
  kRadioGroup = 31,
  kGrid = 32,
  kLine = 33,
  kCircle = 34,
  kFrame = 35,
  kShrLight = 36,
  kGraphBuf = 37,
  kStarField = 38,
  kStarFieldM = 39,
  kStarFieldImg = 40,
  kSpaceCircle = 41,
  kSpaceImg = 42,
  kPolyLine = 43,
  kXviD = 44,
  kXvid = 44,
};

std::optional<ControlKind> control_kind_from_name(std::wstring_view name);

std::wstring_view control_kind_name(ControlKind kind);

} // namespace srhd::ui::config
