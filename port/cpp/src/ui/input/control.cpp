#include "srhd/ui/input/control.hpp"

namespace srhd::ui::input {

bool operator==(const Point& left, const Point& right) noexcept {
  return left.x == right.x && left.y == right.y;
}

bool operator!=(const Point& left, const Point& right) noexcept {
  return !(left == right);
}

ControlTree::Id ControlTree::add(Control control, Id parent) {
  const Id id = static_cast<Id>(nodes_.size());
  nodes_.push_back(Node{std::move(control), parent, {}});
  if (valid(parent)) {
    nodes_[parent].children.push_back(id);
  }
  return id;
}

void ControlTree::clear() noexcept {
  nodes_.clear();
  focused_ = kNoControl;
  hovered_ = kNoControl;
}

bool ControlTree::valid(Id id) const noexcept {
  return id < nodes_.size();
}

std::size_t ControlTree::size() const noexcept {
  return nodes_.size();
}

Control& ControlTree::at(Id id) {
  return nodes_[id].control;
}

const Control& ControlTree::at(Id id) const {
  return nodes_[id].control;
}

ControlTree::Id ControlTree::parent(Id id) const noexcept {
  return valid(id) ? nodes_[id].parent : kNoControl;
}

std::size_t ControlTree::child_count(Id id) const noexcept {
  return valid(id) ? nodes_[id].children.size() : 0;
}

ControlTree::Id ControlTree::child_at(Id id, std::size_t index) const noexcept {
  if (!valid(id) || index >= nodes_[id].children.size()) {
    return kNoControl;
  }
  return nodes_[id].children[index];
}

bool ControlTree::contains_point(Id id, Point point) const noexcept {
  if (!valid(id)) {
    return false;
  }
  const Control& control = nodes_[id].control;
  if (!control.active || control.hit_test_disabled) {
    return false;
  }
  return point.x >= control.bounds.left && point.x < control.bounds.right &&
         point.y >= control.bounds.top && point.y < control.bounds.bottom;
}

ControlTree::Id ControlTree::find_deepest_child_at_point(Id root,
                                                        Point point) const noexcept {
  if (!valid(root)) {
    return kNoControl;
  }
  const std::vector<Id>& children = nodes_[root].children;
  for (auto it = children.rbegin(); it != children.rend(); ++it) {
    if (contains_point(*it, point)) {
      return find_deepest_child_at_point(*it, point);
    }
  }
  return root;
}

int ControlTree::occlusion_state(Point point, Id ignore, Id start) const noexcept {
  if (!valid(start)) {
    return 0;
  }
  const bool ignored = start == ignore || nodes_[start].control.ignore_control;
  const bool is_root = nodes_[start].parent == kNoControl;
  if (is_root || contains_point(start, point)) {
    const std::vector<Id>& children = nodes_[start].children;
    for (auto it = children.rbegin(); it != children.rend(); ++it) {
      const int result = occlusion_state(point, ignore, *it);
      if (result != 0) {
        return result;
      }
    }
    if (nodes_[start].control.mouse_blocking && !ignored) {
      return 1;
    }
  }
  return ignored ? -1 : 0;
}

int ControlTree::query_point_occlusion_state(Point point, Id ignore,
                                             Id start) const noexcept {
  if (!valid(start)) {
    start = nodes_.empty() ? kNoControl : 0;
  }
  if (!valid(start)) {
    return 0;
  }
  return occlusion_state(point, ignore, start);
}

void ControlTree::set_focused_control(Id id) {
  if (focused_ == id || (id != kNoControl && !valid(id))) {
    return;
  }
  const Id previous = focused_;
  if (valid(previous)) {
    const auto& hook = nodes_[previous].control.hooks.focus_lost;
    if (hook) {
      hook();
    }
  }
  focused_ = id;
  if (valid(id)) {
    const auto& gained = nodes_[id].control.hooks.focus_gained;
    if (gained) {
      gained();
    }
  }
}

void ControlTree::set_hovered_control(Id id) {
  if (hovered_ == id || (id != kNoControl && !valid(id))) {
    return;
  }
  const Id previous = hovered_;
  hovered_ = kNoControl;
  if (valid(previous)) {
    const auto& hook = nodes_[previous].control.hooks.hover_lost;
    if (hook) {
      hook();
    }
  }
  hovered_ = id;
  if (valid(id)) {
    const auto& gained = nodes_[id].control.hooks.hover_gained;
    if (gained) {
      gained();
    }
  }
}

ControlTree::Id ControlTree::focused_control() const noexcept {
  return focused_;
}

ControlTree::Id ControlTree::hovered_control() const noexcept {
  return hovered_;
}

} // namespace srhd::ui::input
