#pragma once

#include <cstdint>
#include <vector>

namespace srhd::ui {

// A solid colour in the renderer's BGRA-friendly byte order.
struct Color {
  std::uint8_t r = 0;
  std::uint8_t g = 0;
  std::uint8_t b = 0;
  std::uint8_t a = 255;
};

// A rectangle on the 960x544 screen, drawn as a solid colour.
struct Panel {
  Color color;
  float x = 0.0f;
  float y = 0.0f;
  float w = 0.0f;
  float h = 0.0f;
};

// The HUD inputs; a small subset of the running game state.
struct HudModel {
  std::int32_t turn = 0;
  std::int32_t money = 0;
  int stars = 0;
  bool alert = false;
};

struct Overlay {
  std::vector<Panel> panels;
};

// Lays out the top/bottom bars, the credits panel and the alert panel on the
// fixed 960x544 screen.  Pure and deterministic so tests can pin it.
Overlay build_hud(const HudModel& model);

} // namespace srhd::ui
