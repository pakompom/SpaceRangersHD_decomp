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

  ConfigTree real;
  real.parse_text(
      "ML {\n"
      "  MainForm {\n"
      "    Panel {\n"
      "      GraphButton {\n"
      "        Name = PM_Ship\n"
      "        Pos = 512,384,8\n"
      "        Size = 100,50\n"
      "        ImageNormal = GI,Bm.PanelMain2.2ShipN\n"
      "      }\n"
      "      GraphButton {\n"
      "        Name = PM_Gal\n"
      "        Pos = 0,0,9\n"
      "      }\n"
      "      Panel {\n"
      "        Pos = 0,0,1\n"
      "        Size = 10,10\n"
      "      }\n"
      "    }\n"
      "  }\n"
      "}\n");
  const auto controls = srhd::ui::load_control_layout(
      real, "ML.MainForm.Panel", 1024, 768, 960, 544, "GraphButton");
  check(controls.elements.size() == 2, "only GraphButton controls load");
  if (controls.elements.size() == 2) {
    check(controls.elements[1].w == 30 && controls.elements[1].h == 22,
          "a size-less control gets a scaled default box");
  }
  if (controls.elements.size() == 2) {
    check(controls.elements[0].x == 480 && controls.elements[0].y == 272,
          "control position scales to the screen");
    check(controls.elements[0].w == 93 && controls.elements[0].h == 35,
          "control size scales to the screen");
    check(controls.elements[0].name == "PM_Ship", "the control name is kept");
    check(srhd::ui::hit_test(controls, 480, 272) == 0,
          "a point inside a control hits it");
    check(srhd::ui::hit_test(controls, 900, 500) == -1,
          "a point outside every control misses");
    check(srhd::ui::control_screen("PM_Ship") == 0, "PM_Ship opens inventory");
    check(srhd::ui::control_screen("PM_Gal") == 2, "PM_Gal opens the map");
    check(srhd::ui::control_screen("PM_Quest") == 1, "PM_Quest opens the list");
    check(srhd::ui::control_screen("PM_Load") == -1, "other buttons have no screen");
    check(controls.elements[0].image == "Bm.PanelMain2.2ShipN",
          "the ImageNormal name is kept without the GI prefix");
    check(srhd::ui::bm_to_package_path("Bm.PanelMain2.2ShipN") ==
              "DATA/PanelMain2/2ShipN.gi",
          "Bm names map to package paths");
    check(srhd::ui::bm_to_package_path("Plain") == "",
          "a non-Bm name has no path");
  }
}

} // namespace

int main() {
  run();
  if (failures == 0) {
    std::printf("layout_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
