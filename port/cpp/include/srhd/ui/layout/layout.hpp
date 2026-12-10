#pragma once

#include "srhd/resources/config_tree.hpp"
#include "srhd/slice_contract.hpp"
#include "srhd/ui/overlay/overlay.hpp"

#include <string>
#include <vector>

namespace srhd::ui {

// A positioned UI element from a layout block: a filled panel, or a text label
// when `label` is true.
struct LayoutElement {
  std::string name;
  std::string text;
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;
  Color color;
  bool label = false;
};

struct Layout {
  std::string name;
  std::vector<LayoutElement> elements;
};

// Loads child blocks of `path` (default "Layout").  Each block reads X, Y, W, H,
// optional Color = r,g,b[,a], and either Text (a label) or nothing (a panel).
Layout load_layout(const resources::ConfigTree& tree,
                   const std::string& path = "Layout");

// Draws panels (fill_rect) and labels (draw_text) in order.
void draw_layout(slice::Image& frame, const Layout& layout);

} // namespace srhd::ui
