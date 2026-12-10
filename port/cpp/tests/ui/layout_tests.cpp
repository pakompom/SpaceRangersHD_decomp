#include "srhd/ui/layout/layout.hpp"

#include <cstdio>

namespace {

int failures = 0;

void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}

using srhd::resources::ConfigTree;
using srhd::ui::draw_layout;
using srhd::ui::load_layout;

ConfigTree make_tree() {
  ConfigTree tree;
  tree.parse_text(
      "Layout {\n"
      "  Panel {\n"
      "    X = 20\n"
      "    Y = 30\n"
      "    W = 100\n"
      "    H = 40\n"
      "    Color = 40,60,80\n"
      "  }\n"
      "  Title {\n"
      "    Text = HELLO\n"
      "    X = 24\n"
      "    Y = 34\n"
      "    Color = 255,255,255\n"
      "  }\n"
      "}\n");
  return tree;
}

void run() {
  const auto layout = load_layout(make_tree());
  check(layout.elements.size() == 2, "two layout elements load");
  if (layout.elements.size() != 2) {
    return;
  }
  check(layout.elements[0].name == "Panel" && !layout.elements[0].label,
        "the panel is a filled element");
  check(layout.elements[0].x == 20 && layout.elements[0].y == 30 &&
            layout.elements[0].w == 100 && layout.elements[0].h == 40,
        "panel rectangle");
  check(layout.elements[0].color.r == 40 && layout.elements[0].color.g == 60 &&
            layout.elements[0].color.b == 80 && layout.elements[0].color.a == 255,
        "panel colour");
  check(layout.elements[1].label && layout.elements[1].text == "HELLO",
        "the title is a label");

  srhd::slice::Image frame;
  frame.width = 200;
  frame.height = 100;
  frame.stride_bytes = 200 * 4;
  frame.format = srhd::slice::PixelFormat::kBgra8888;
  frame.pixels.assign(200u * 100u * 4u, 0);
  draw_layout(frame, layout);
  const std::size_t offset = static_cast<std::size_t>(35) * frame.stride_bytes +
                             22u * 4u;
  check(frame.pixels[offset] == 80 && frame.pixels[offset + 1] == 60 &&
            frame.pixels[offset + 2] == 40,
        "the panel is painted");
}

} // namespace

int main() {
  run();
  if (failures == 0) {
    std::printf("layout_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
