#pragma once

#include "srhd/slice_contract.hpp"
#include "srhd/ui/overlay/overlay.hpp"

#include <vector>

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

// Blits `source` into `destination` at (x, y), nearest-scaled by `scale` and
// alpha-composited with an extra 0..1 multiplier.  Clips to the destination.
void blit_sprite(slice::Image& destination, const slice::Image& source, int x,
                 int y, double scale, double alpha = 1.0);

// Alpha-blits `source` centred on (center_x, center_y), rotated clockwise by
// `angle_degrees`, nearest-scaled and clipped to the destination.
void blit_sprite_rotated(slice::Image& destination, const slice::Image& source,
                         int center_x, int center_y, double scale,
                         double angle_degrees, double alpha = 1.0);

// As above but rejects pixels whose inverse depth is not greater than the
// map depth buffer (larger inv depth is nearer).  Returns rejected pixels and
// accumulates depth-tested pixels into `tested` when non-null.
int blit_sprite_rotated_depth(slice::Image& destination,
                              const slice::Image& source,
                              std::vector<float>& depth, int center_x,
                              int center_y, double scale, double angle_degrees,
                              double inverse_depth, double alpha = 1.0,
                              int* tested = nullptr);

} // namespace srhd::ui
