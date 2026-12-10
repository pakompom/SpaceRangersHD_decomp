#include "srhd/ui/layout/layout.hpp"

#include "srhd/ui/text/compose.hpp"
#include "srhd/ui/text/font.hpp"

#include <cstdlib>
#include <string>

namespace srhd::ui {
namespace {

int int_param(const resources::ConfigTree& block, const char* name) {
  return std::atoi(block.get_param_or(name, "0").c_str());
}

Color color_param(const resources::ConfigTree& block) {
  const std::string value = block.get_param_or("Color", "");
  Color color{255, 255, 255, 255};
  if (value.empty()) {
    return color;
  }
  int parts[4] = {0, 0, 0, 255};
  int part = 0;
  int current = 0;
  bool any = false;
  for (const char ch : value) {
    if (ch >= '0' && ch <= '9') {
      current = current * 10 + (ch - '0');
      any = true;
    } else if (ch == ',') {
      if (part < 4) {
        parts[part] = current;
      }
      ++part;
      current = 0;
      any = false;
    }
  }
  if (part < 4) {
    parts[part] = current;
  }
  (void)any;
  color.r = static_cast<std::uint8_t>(parts[0]);
  color.g = static_cast<std::uint8_t>(parts[1]);
  color.b = static_cast<std::uint8_t>(parts[2]);
  color.a = static_cast<std::uint8_t>(parts[3]);
  return color;
}

} // namespace

Layout load_layout(const resources::ConfigTree& tree, const std::string& path) {
  Layout layout;
  const resources::ConfigTree* block = tree.find_block_by_path(path);
  if (block == nullptr) {
    return layout;
  }
  layout.name = path;
  for (const resources::ConfigEntry& entry : block->entries()) {
    if (entry.kind != resources::ConfigEntryKind::kBlock ||
        entry.child == nullptr) {
      continue;
    }
    const resources::ConfigTree& child = *entry.child;
    LayoutElement element;
    element.name = entry.name;
    element.x = int_param(child, "X");
    element.y = int_param(child, "Y");
    element.w = int_param(child, "W");
    element.h = int_param(child, "H");
    element.color = color_param(child);
    element.text = child.get_param_or("Text", "");
    element.label = !element.text.empty();
    layout.elements.push_back(std::move(element));
  }
  return layout;
}

void draw_layout(slice::Image& frame, const Layout& layout) {
  for (const LayoutElement& element : layout.elements) {
    if (element.label) {
      draw_text(frame, element.text, element.x, element.y, 1, element.color);
    } else {
      fill_rect(frame, element.x, element.y, element.w, element.h,
                element.color);
    }
  }
}

} // namespace srhd::ui
