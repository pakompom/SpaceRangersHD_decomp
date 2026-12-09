#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace srhd::ui::input {

struct TimerHandle {
  std::uint64_t id = 0;

  bool valid() const noexcept { return id != 0; }
};

bool operator==(const TimerHandle& left, const TimerHandle& right) noexcept;
bool operator!=(const TimerHandle& left, const TimerHandle& right) noexcept;

struct FiredTimer {
  TimerHandle handle;
  std::int64_t due_tick = 0;
  std::int32_t user_data = 0;
};

class TimerQueue {
 public:
  TimerHandle schedule(std::int64_t due_tick, std::int32_t repeat_ms = 0,
                       std::int32_t user_data = 0);
  bool cancel(TimerHandle handle) noexcept;
  bool update(TimerHandle handle, std::int64_t due_tick,
              std::int32_t repeat_ms) noexcept;
  std::vector<FiredTimer> advance_to(std::int64_t now_tick);

  std::size_t size() const noexcept;
  std::int64_t current_tick() const noexcept;
  void clear() noexcept;

 private:
  struct Entry {
    TimerHandle handle;
    std::int64_t due_tick = 0;
    std::int32_t repeat_ms = 0;
    std::int32_t user_data = 0;
    std::uint64_t sequence = 0;
  };

  void insert(Entry entry) noexcept;

  std::vector<Entry> entries_;
  std::uint64_t next_id_ = 1;
  std::uint64_t next_sequence_ = 0;
  std::int64_t current_tick_ = 0;
};

} // namespace srhd::ui::input
