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
  std::string image;  // ImageNormal with the "GI," prefix stripped, e.g. Bm.X.Y
};

struct Layout {
  std::string name;
  std::vector<LayoutElement> elements;
};

// Loads child blocks of `path` (default "Layout").  Each block reads X, Y, W, H,
// optional Color = r,g,b[,a], and either Text (a label) or nothing (a panel).
Layout load_layout(const resources::ConfigTree& tree,
                   const std::string& path = "Layout");

// Loads positioned controls (Pos = x,y[,depth], Size = w,h) from a real UI
// panel block, scaling from a source resolution to the target screen.  When
// `only_kind` is non-empty only blocks with that name are kept (e.g.
// "GraphButton").
Layout load_control_layout(const resources::ConfigTree& tree,
                           const std::string& path, int source_width,
                           int source_height, int target_width,
                           int target_height,
                           const std::string& only_kind = "");

// Draws panels (fill_rect) and labels (draw_text) in order.
void draw_layout(slice::Image& frame, const Layout& layout);

// The topmost element containing the point, or -1.
int hit_test(const Layout& layout, int x, int y);

// Maps a real control name (e.g. PM_Ship/PM_Gal/PM_Quest) to a demo screen index
// (0 inventory, 1 shop, 2 map) or -1.  GI art is not loaded yet.
int control_screen(std::string_view name);

// Maps "Bm.PanelMain2.2ShipN" to "DATA/PanelMain2/2ShipN.gi", or empty.
std::string bm_to_package_path(std::string_view name);

} // namespace srhd::ui
