#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <vector>

namespace srhd::ui::input {

struct Point {
  std::int32_t x = 0;
  std::int32_t y = 0;
};

bool operator==(const Point& left, const Point& right) noexcept;
bool operator!=(const Point& left, const Point& right) noexcept;

struct Bounds {
  std::int32_t left = 0;
  std::int32_t top = 0;
  std::int32_t right = 0;
  std::int32_t bottom = 0;
};

struct ControlHooks {
  std::function<void()> focus_gained;
  std::function<void()> focus_lost;
  std::function<void()> hover_gained;
  std::function<void()> hover_lost;
};

struct Control {
  Bounds bounds;
  bool active = true;
  bool hit_test_disabled = false;
  bool mouse_blocking = false;
  bool ignore_control = false;
  bool mouse_inside = false;
  std::string name;
  ControlHooks hooks;
};

class ControlTree {
 public:
  using Id = std::uint32_t;
  static constexpr Id kNoControl = std::numeric_limits<Id>::max();

  Id add(Control control, Id parent = kNoControl);
  void clear() noexcept;

  bool valid(Id id) const noexcept;
  std::size_t size() const noexcept;

  Control& at(Id id);
  const Control& at(Id id) const;

  Id parent(Id id) const noexcept;
  std::size_t child_count(Id id) const noexcept;
  Id child_at(Id id, std::size_t index) const noexcept;

  bool contains_point(Id id, Point point) const noexcept;
  Id find_deepest_child_at_point(Id root, Point point) const noexcept;
  int query_point_occlusion_state(Point point, Id ignore = kNoControl,
                                  Id start = kNoControl) const noexcept;

  void set_focused_control(Id id);
  void set_hovered_control(Id id);
  Id focused_control() const noexcept;
  Id hovered_control() const noexcept;

 private:
  struct Node {
    Control control;
    Id parent = kNoControl;
    std::vector<Id> children;
  };

  int occlusion_state(Point point, Id ignore, Id start) const noexcept;

  std::vector<Node> nodes_;
  Id focused_ = kNoControl;
  Id hovered_ = kNoControl;
};

} // namespace srhd::ui::input
