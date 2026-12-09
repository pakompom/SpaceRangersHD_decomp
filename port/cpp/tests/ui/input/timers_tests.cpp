#include "srhd/ui/input/timers.hpp"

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

} // namespace

int main() {
  TimerQueue queue;
  const TimerHandle early = queue.schedule(5, 0, 11);
  const TimerHandle first = queue.schedule(10, 0, 1);
  const TimerHandle second = queue.schedule(10, 0, 2);
  const TimerHandle third = queue.schedule(10, 0, 3);
  check(early.valid() && first.valid() && second.valid() && third.valid(),
        "scheduled handles are valid");
  check(queue.size() == 4, "four timers scheduled");

  auto fired = queue.advance_to(5);
  check(fired.size() == 1 && fired[0].handle == early &&
            fired[0].user_data == 11,
        "earlier timer fires first");
  check(queue.size() == 3, "one-shot timer removed after firing");

  fired = queue.advance_to(10);
  check(fired.size() == 3, "three equal-due timers fired");
  bool reverse_order = fired.size() == 3 && fired[0].user_data == 3 &&
                       fired[1].user_data == 2 && fired[2].user_data == 1;
  check(reverse_order, "equal DueTick fires in reverse insertion order");
  check(queue.size() == 0, "all one-shot timers removed");
  check(queue.current_tick() == 10, "current tick advanced");

  const TimerHandle repeating = queue.schedule(4, 3, 42);
  fired = queue.advance_to(4);
  check(fired.size() == 1 && fired[0].handle == repeating,
        "repeating timer fires at due tick");
  check(queue.size() == 1, "repeating timer rescheduled");
  fired = queue.advance_to(7);
  check(fired.size() == 1 && fired[0].handle == repeating,
        "repeating timer fires again at now plus repeat");
  check(queue.size() == 1, "repeating timer remains active");

  check(queue.update(repeating, 10, 0), "timer update succeeds");
  check(queue.advance_to(7).empty(), "updated timer not due early");
  fired = queue.advance_to(10);
  check(fired.size() == 1 && fired[0].user_data == 42,
        "updated one-shot timer fires at new due tick");
  check(queue.size() == 0, "updated one-shot timer removed");
  check(!queue.update(repeating, 10, 0), "update of unknown timer fails");

  const TimerHandle cancelled = queue.schedule(20, 0, 0);
  check(queue.cancel(cancelled), "cancel existing timer");
  check(!queue.cancel(cancelled), "second cancel fails");
  check(queue.advance_to(20).empty(), "cancelled timer never fires");

  const TimerHandle a = queue.schedule(30, 0, 1);
  const TimerHandle b = queue.schedule(30, 0, 2);
  check(queue.update(a, 30, 0), "no-op update on same values");
  fired = queue.advance_to(30);
  check(fired.size() == 2 && fired[0].handle == b && fired[1].handle == a,
        "no-op update keeps original insertion order");

  queue.schedule(40, 0, 0);
  queue.schedule(41, 0, 0);
  queue.clear();
  check(queue.size() == 0, "clear removes all timers");
  check(TimerHandle{} == TimerHandle{}, "empty handles compare equal");
  check(TimerHandle{} != a, "distinct handles compare unequal");

  return failures == 0 ? 0 : 1;
}
