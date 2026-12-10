#pragma once

#include "srhd/slice_contract.hpp"
#include "srhd/ui/overlay/overlay.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace srhd::ui {

// A 5x7 glyph: seven rows, each low five bits, MSB is the leftmost column.
using Glyph = std::array<std::uint8_t, 7>;

// Uppercase ASCII and a few symbols; lowercase folds to uppercase.
Glyph glyph_for(char character);

// Pixel advance of one character cell (glyph + one blank column) at scale.
constexpr int kGlyphWidth = 5;
constexpr int kGlyphHeight = 7;
constexpr int kGlyphAdvance = 6;

int text_width(std::string_view text, int scale = 1);
int text_height(int scale = 1);

// Software text blit into a BGRA8888 image; clips to the image bounds.  Used by
// the slice so text is visible without a tinted/blended glyph pipeline.
void draw_text(slice::Image& image, std::string_view text, int x, int y,
               int scale, const Color& color);

} // namespace srhd::ui
