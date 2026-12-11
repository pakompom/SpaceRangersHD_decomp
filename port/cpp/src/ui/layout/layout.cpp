#include "srhd/ui/layout/layout.hpp"

#include "srhd/ui/text/compose.hpp"
#include "srhd/ui/text/font.hpp"

#include <cstdio>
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

Layout load_control_layout(const resources::ConfigTree& tree,
                           const std::string& path, int source_width,
                           int source_height, int target_width,
                           int target_height, const std::string& only_kind) {
  Layout layout;
  const resources::ConfigTree* block = tree.find_block_by_path(path);
  if (block == nullptr) {
    return layout;
  }
  layout.name = path;
  if (source_width <= 0 || source_height <= 0) {
    return layout;
  }
  for (const resources::ConfigEntry& entry : block->entries()) {
    if (entry.kind != resources::ConfigEntryKind::kBlock ||
        entry.child == nullptr) {
      continue;
    }
    if (!only_kind.empty() && entry.name != only_kind) {
      continue;
    }
    const resources::ConfigTree& child = *entry.child;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    const std::string pos = child.get_param_or("Pos", "");
    const std::string size = child.get_param_or("Size", "");
    if (pos.empty()) {
      continue;
    }
    if (std::sscanf(pos.c_str(), "%d,%d", &x, &y) != 2) {
      continue;
    }
    if (size.empty() || std::sscanf(size.c_str(), "%d,%d", &w, &h) != 2) {
      // Buttons often size themselves from their style/image, so fall back to
      // a small default control box.
      w = 32;
      h = 32;
    }
    const double sx = static_cast<double>(target_width) / source_width;
    const double sy = static_cast<double>(target_height) / source_height;
    LayoutElement element;
    element.name = child.get_param_or("Name", entry.name);
    element.x = static_cast<int>(x * sx);
    element.y = static_cast<int>(y * sy);
    element.w = static_cast<int>(w * sx);
    element.h = static_cast<int>(h * sy);
    element.color = Color{60, 120, 180, 255};
    const std::string image_normal = child.get_param_or("ImageNormal", "");
    if (image_normal.substr(0, 3) == "GI,") {
      element.image = image_normal.substr(3);
    } else {
      element.image = image_normal;
    }
    element.label = false;
    layout.elements.push_back(std::move(element));
  }
  return layout;
}

std::string bm_to_package_path(std::string_view name) {
  const std::string_view kPrefix = "Bm.";
  if (name.substr(0, kPrefix.size()) == kPrefix) {
    name.remove_prefix(kPrefix.size());
  }
  const std::size_t dot = name.find('.');
  if (dot == std::string_view::npos) {
    return {};
  }
  std::string path = "DATA/";
  path.append(name.substr(0, dot));
  path.push_back('/');
  path.append(name.substr(dot + 1));
  path += ".gi";
  return path;
}

int control_screen(std::string_view name) {
  if (name.find("Ship") != std::string_view::npos) {
    return 0;
  }
  if (name.find("Gal") != std::string_view::npos) {
    return 2;
  }
  if (name.find("Quest") != std::string_view::npos) {
    return 1;
  }
  return -1;
}

int hit_test(const Layout& layout, int x, int y) {
  for (std::size_t i = layout.elements.size(); i > 0; --i) {
    const LayoutElement& element = layout.elements[i - 1];
    if (element.label || element.w <= 0 || element.h <= 0) {
      continue;
    }
    if (x >= element.x && x < element.x + element.w && y >= element.y &&
        y < element.y + element.h) {
      return static_cast<int>(i - 1);
    }
  }
  return -1;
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
