#include "srhd/ui/input/control.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace srhd::ui::input;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

Bounds box(std::int32_t left, std::int32_t top, std::int32_t right,
           std::int32_t bottom) {
  return Bounds{left, top, right, bottom};
}

} // namespace

int main() {
  ControlTree tree;
  const ControlTree::Id root = tree.add(Control{box(0, 0, 100, 100), true,
                                                false, false, false, false,
                                                "root", {}});
  const ControlTree::Id first = tree.add(Control{box(10, 10, 50, 50), true,
                                                 false, false, false, false,
                                                 "first", {}}, root);
  const ControlTree::Id second = tree.add(Control{box(10, 10, 50, 50), true,
                                                  false, false, false, false,
                                                  "second", {}}, root);
  const ControlTree::Id nested = tree.add(Control{box(20, 20, 30, 30), true,
                                                  false, false, false, false,
                                                  "nested", {}}, second);
  const ControlTree::Id disabled =
      tree.add(Control{box(60, 60, 70, 70), false, false, false, false, false,
                       "disabled", {}}, root);
  const ControlTree::Id no_hit =
      tree.add(Control{box(60, 60, 70, 70), true, true, false, false, false,
                       "no_hit", {}}, root);
  tree.add(Control{box(60, 60, 70, 70), true, false, false, false, false,
                   "unvisited_ignore", {}}, no_hit);

  check(tree.contains_point(root, Point{0, 0}), "root includes left/top edge");
  check(tree.contains_point(root, Point{99, 99}),
        "root excludes right/bottom edge");
  check(!tree.contains_point(root, Point{100, 100}), "half-open right/bottom");
  check(!tree.contains_point(root, Point{-1, 50}), "half-open left");
  check(!tree.contains_point(disabled, Point{65, 65}), "inactive control");
  check(!tree.contains_point(no_hit, Point{65, 65}), "hit test disabled");

  check(tree.find_deepest_child_at_point(root, Point{25, 25}) == nested,
        "deepest hit follows reverse sibling order");
  check(tree.find_deepest_child_at_point(root, Point{15, 15}) == second,
        "reverse sibling wins on equal bounds");
  check(tree.find_deepest_child_at_point(root, Point{80, 80}) == root,
        "root returned when no child hit");

  check(tree.query_point_occlusion_state(Point{25, 25}) == 0,
        "no blocker by default");
  tree.at(first).mouse_blocking = true;
  check(tree.query_point_occlusion_state(Point{15, 15}) == 1,
        "mouse blocking returns 1");
  check(tree.query_point_occlusion_state(Point{15, 15}, first) == -1,
        "ignored blocker returns -1");
  check(tree.query_point_occlusion_state(Point{15, 15}, second) == -1,
        "ignore control hit takes precedence over blocker");
  const ControlTree::Id unvisited =
      tree.find_deepest_child_at_point(no_hit, Point{65, 65});
  check(unvisited != no_hit &&
            tree.query_point_occlusion_state(Point{15, 15}, unvisited) == 1,
        "unvisited ignore control leaves blocker");
  tree.at(nested).ignore_control = true;
  check(tree.query_point_occlusion_state(Point{25, 25}, ControlTree::kNoControl,
                                         nested) == -1,
        "ignore_control flag returns -1");
  tree.at(first).mouse_blocking = false;

  std::vector<std::string> log;
  tree.at(first).hooks.focus_lost = [&log] { log.push_back("first-lost"); };
  tree.at(first).hooks.focus_gained = [&log] { log.push_back("first-gained"); };
  tree.at(second).hooks.focus_lost = [&log] { log.push_back("second-lost"); };
  tree.at(second).hooks.focus_gained = [&log] {
    log.push_back("second-gained");
  };
  tree.at(root).hooks.hover_lost = [&log] { log.push_back("root-hover-lost"); };
  tree.at(second).hooks.hover_gained = [&log] {
    log.push_back("second-hover-gained");
  };
  tree.at(second).hooks.hover_lost = [&log] {
    log.push_back("second-hover-lost");
  };

  tree.set_focused_control(first);
  tree.set_focused_control(first);
  tree.set_focused_control(second);
  tree.set_focused_control(ControlTree::kNoControl);
  tree.set_hovered_control(root);
  tree.set_hovered_control(second);
  tree.set_hovered_control(ControlTree::kNoControl);

  const std::vector<std::string> expected{
      "first-gained",      "first-lost",        "second-gained",
      "second-lost",       "root-hover-lost",   "second-hover-gained",
      "second-hover-lost"};
  check(log.size() == expected.size(), "hook call count");
  bool order_ok = log.size() == expected.size();
  if (order_ok) {
    for (std::size_t i = 0; i < log.size(); ++i) {
      order_ok = order_ok && log[i] == expected[i];
    }
  }
  check(order_ok, "focus/hover hooks fire in order");
  check(tree.focused_control() == ControlTree::kNoControl,
        "focus cleared through hook path");

  return failures == 0 ? 0 : 1;
}
