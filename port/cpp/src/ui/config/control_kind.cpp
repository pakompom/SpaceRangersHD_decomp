#include "srhd/ui/config/control_kind.hpp"

#include <array>
#include <utility>

namespace srhd::ui::config {
namespace {

struct ControlKindName {
  std::wstring_view name;
  ControlKind kind;
};

constexpr std::array<ControlKindName, 45> kControlKindNames{{
    {L"Panel", ControlKind::kPanel},
    {L"PanelScrollBar", ControlKind::kPanelScrollBar},
    {L"Window", ControlKind::kWindow},
    {L"SimpleImage", ControlKind::kSimpleImage},
    {L"TransImage", ControlKind::kTransImage},
    {L"AlphaImage", ControlKind::kAlphaImage},
    {L"RotateImage", ControlKind::kRotateImage},
    {L"RotateImage2", ControlKind::kRotateImage2},
    {L"RotateImage5", ControlKind::kRotateImage5},
    {L"RotateImageGAI", ControlKind::kRotateImageGAI},
    {L"Image", ControlKind::kImage},
    {L"InfiniteImage", ControlKind::kInfiniteImage},
    {L"AImage", ControlKind::kAImage},
    {L"GI", ControlKind::kGI},
    {L"GAI", ControlKind::kGAI},
    {L"GAIFile", ControlKind::kGAIFile},
    {L"MultiImage", ControlKind::kMultiImage},
    {L"Door", ControlKind::kDoor},
    {L"SimpleButton", ControlKind::kSimpleButton},
    {L"TextButton", ControlKind::kTextButton},
    {L"GraphButton", ControlKind::kGraphButton},
    {L"Zone", ControlKind::kZone},
    {L"Label", ControlKind::kLabel},
    {L"Edit", ControlKind::kEdit},
    {L"ScrollBar", ControlKind::kScrollBar},
    {L"CountBar", ControlKind::kCountBar},
    {L"SBPath", ControlKind::kSBPath},
    {L"StatusBar", ControlKind::kStatusBar},
    {L"Planet", ControlKind::kPlanet},
    {L"PlanetButton", ControlKind::kPlanetButton},
    {L"CheckBox", ControlKind::kCheckBox},
    {L"RadioGroup", ControlKind::kRadioGroup},
    {L"Grid", ControlKind::kGrid},
    {L"Line", ControlKind::kLine},
    {L"Circle", ControlKind::kCircle},
    {L"Frame", ControlKind::kFrame},
    {L"ShrLight", ControlKind::kShrLight},
    {L"GraphBuf", ControlKind::kGraphBuf},
    {L"StarField", ControlKind::kStarField},
    {L"StarFieldM", ControlKind::kStarFieldM},
    {L"StarFieldImg", ControlKind::kStarFieldImg},
    {L"SpaceCircle", ControlKind::kSpaceCircle},
    {L"SpaceImg", ControlKind::kSpaceImg},
    {L"PolyLine", ControlKind::kPolyLine},
    {L"XviD", ControlKind::kXviD},
}};

} // namespace

std::optional<ControlKind> control_kind_from_name(std::wstring_view name) {
  for (const auto& entry : kControlKindNames) {
    if (name == entry.name) {
      return entry.kind;
    }
  }
  return std::nullopt;
}

std::wstring_view control_kind_name(ControlKind kind) {
  for (const auto& entry : kControlKindNames) {
    if (kind == entry.kind) {
      return entry.name;
    }
  }
  return {};
}

} // namespace srhd::ui::config
