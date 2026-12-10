#pragma once

#include "srhd/slice_contract.hpp"
#include "srhd/ui/overlay/overlay.hpp"

namespace srhd::ui {

// Scales `source` into a 960x544 BGRA8888 screen, letterboxed with black bars,
// so panels and text can be composed on the CPU before upload.
slice::Image compose_screen(const slice::Image& source, int screen_width = 960,
                            int screen_height = 544);

// Fills a clipped rectangle with a solid colour.
void fill_rect(slice::Image& image, int x, int y, int width, int height,
               const Color& color);

// Draws every panel of an overlay with fill_rect.
void draw_overlay(slice::Image& image, const Overlay& overlay);

} // namespace srhd::ui
