#include "srhd/ui/overlay/overlay.hpp"

namespace srhd::ui {
namespace {

constexpr float kScreenWidth = 960.0f;
constexpr float kScreenHeight = 544.0f;

constexpr Color kBarColor{20, 24, 30, 255};
constexpr Color kPanelColor{40, 60, 80, 255};
constexpr Color kAlertColor{180, 40, 40, 255};
constexpr Color kCalmColor{40, 90, 60, 255};

} // namespace

Overlay build_hud(const HudModel& model) {
  Overlay overlay;
  overlay.panels.push_back(Panel{kBarColor, 0.0f, 0.0f, kScreenWidth, 40.0f});
  overlay.panels.push_back(
      Panel{kBarColor, 0.0f, kScreenHeight - 24.0f, kScreenWidth, 24.0f});
  overlay.panels.push_back(Panel{kPanelColor, 760.0f, 8.0f, 180.0f, 24.0f});
  overlay.panels.push_back(
      Panel{model.alert ? kAlertColor : kCalmColor, 8.0f, 48.0f, 220.0f, 28.0f});
  return overlay;
}

} // namespace srhd::ui
