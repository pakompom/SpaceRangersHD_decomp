#include "srhd/game/arcade/gai_cache.hpp"

#include <cstdio>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}
using namespace srhd::game::arcade;

GaiFrameImage make_frame(int width, int height) {
  GaiFrameImage frame;
  frame.present = true;
  frame.image.width = static_cast<unsigned int>(width);
  frame.image.height = static_cast<unsigned int>(height);
  frame.image.stride_bytes = static_cast<unsigned int>(width) * 4u;
  frame.image.pixels.assign(static_cast<std::size_t>(width) * height * 4u, 0);
  return frame;
}

void caches_and_hits() {
  int calls = 0;
  GaiFrameCache cache(8, 1u << 20);
  cache.set_loader([&](const std::string&, int index, GaiFrameImage& out) {
    ++calls;
    out = make_frame(6, 8);
    out.origin_x = index;
    return true;
  });
  GaiFrameImage first;
  check(cache.get("2Stars.gai", 1, first), "a cold miss loads the frame");
  check(first.origin_x == 1, "the loaded frame is returned");
  GaiFrameImage second;
  check(cache.get("2Stars.gai", 1, second), "a hit returns the frame");
  check(calls == 1, "the loader runs once");
  check(cache.stats().hits == 1 && cache.stats().misses == 1, "stats count");
  check(cache.size() == 1, "the frame is stored once");
}

void evicts_least_recently_used() {
  int calls = 0;
  GaiFrameCache cache(2, 1u << 20);
  cache.set_loader([&](const std::string&, int index, GaiFrameImage& out) {
    ++calls;
    out = make_frame(2, 2);
    out.origin_x = index;
    return true;
  });
  GaiFrameImage frame;
  cache.get("k", 1, frame);
  cache.get("k", 2, frame);
  cache.get("k", 1, frame);  // touch 1
  cache.get("k", 3, frame);  // evicts 2
  check(cache.size() == 2, "capacity is enforced");
  check(cache.stats().evictions == 1, "one eviction happened");
  cache.get("k", 1, frame);
  check(cache.stats().hits == 2, "the touched frame stayed resident");
  cache.get("k", 2, frame);
  check(calls == 4, "the evicted frame reloads");
}

void oversized_and_empty_frames() {
  GaiFrameCache cache(8, 100);
  cache.set_loader([&](const std::string&, int, GaiFrameImage& out) {
    out = make_frame(10, 10);
    return true;
  });
  GaiFrameImage frame;
  check(cache.get("big", 0, frame), "an oversized frame still loads");
  check(cache.size() == 0, "an oversized frame is not cached");

  GaiFrameCache empty(8, 1u << 20);
  int calls = 0;
  empty.set_loader([&](const std::string&, int, GaiFrameImage& out) {
    ++calls;
    out = GaiFrameImage{};
    return true;
  });
  check(!empty.get("e", 0, frame), "an empty frame reports absent");
  check(empty.get("e", 0, frame) == false && calls == 1,
        "the empty frame is cached");

  GaiFrameCache failing(8, 1u << 20);
  int fail_calls = 0;
  failing.set_loader([&](const std::string&, int, GaiFrameImage&) {
    ++fail_calls;
    return false;
  });
  check(!failing.get("f", 0, frame), "a loader failure is surfaced");
  check(fail_calls == 1 && failing.size() == 0, "failures are not cached");
}
} // namespace

int main() {
  caches_and_hits();
  evicts_least_recently_used();
  oversized_and_empty_frames();
  if (failures == 0) {
    std::puts("gai_cache_tests: all checks passed");
    return 0;
  }
  return 1;
}
