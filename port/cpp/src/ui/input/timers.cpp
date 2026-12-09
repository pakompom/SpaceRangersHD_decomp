#include "srhd/ui/input/timers.hpp"

#include <algorithm>
#include <utility>

namespace srhd::ui::input {

bool operator==(const TimerHandle& left, const TimerHandle& right) noexcept {
  return left.id == right.id;
}

bool operator!=(const TimerHandle& left, const TimerHandle& right) noexcept {
  return !(left == right);
}

void TimerQueue::insert(Entry entry) noexcept {
  auto it = entries_.begin();
  while (it != entries_.end()) {
    if (it->due_tick > entry.due_tick ||
        (it->due_tick == entry.due_tick && it->sequence < entry.sequence)) {
      break;
    }
    ++it;
  }
  entries_.insert(it, entry);
}

TimerHandle TimerQueue::schedule(std::int64_t due_tick,
                                 std::int32_t repeat_ms,
                                 std::int32_t user_data) {
  Entry entry;
  entry.handle.id = next_id_++;
  entry.due_tick = due_tick;
  entry.repeat_ms = repeat_ms;
  entry.user_data = user_data;
  entry.sequence = next_sequence_++;
  insert(entry);
  return entry.handle;
}

bool TimerQueue::cancel(TimerHandle handle) noexcept {
  const auto it = std::find_if(entries_.begin(), entries_.end(),
                               [handle](const Entry& entry) {
                                 return entry.handle == handle;
                               });
  if (it == entries_.end()) {
    return false;
  }
  entries_.erase(it);
  return true;
}

bool TimerQueue::update(TimerHandle handle, std::int64_t due_tick,
                        std::int32_t repeat_ms) noexcept {
  const auto it = std::find_if(entries_.begin(), entries_.end(),
                               [handle](const Entry& entry) {
                                 return entry.handle == handle;
                               });
  if (it == entries_.end()) {
    return false;
  }
  if (it->due_tick == due_tick && it->repeat_ms == repeat_ms) {
    return true;
  }
  Entry entry = *it;
  entry.due_tick = due_tick;
  entry.repeat_ms = repeat_ms;
  entry.sequence = next_sequence_++;
  entries_.erase(it);
  insert(entry);
  return true;
}

std::vector<FiredTimer> TimerQueue::advance_to(std::int64_t now_tick) {
  current_tick_ = now_tick;

  std::vector<FiredTimer> fired;
  std::vector<Entry> pending;
  std::vector<Entry> due;
  for (const Entry& entry : entries_) {
    if (entry.due_tick <= current_tick_) {
      due.push_back(entry);
    } else {
      pending.push_back(entry);
    }
  }
  entries_.swap(pending);

  for (const Entry& entry : due) {
    fired.push_back(FiredTimer{entry.handle, entry.due_tick,
                               entry.user_data});
    if (entry.repeat_ms > 0) {
      Entry repeat = entry;
      repeat.due_tick = current_tick_ + entry.repeat_ms;
      repeat.sequence = next_sequence_++;
      insert(repeat);
    }
  }

  return fired;
}

std::size_t TimerQueue::size() const noexcept {
  return entries_.size();
}

std::int64_t TimerQueue::current_tick() const noexcept {
  return current_tick_;
}

void TimerQueue::clear() noexcept {
  entries_.clear();
}

} // namespace srhd::ui::input
