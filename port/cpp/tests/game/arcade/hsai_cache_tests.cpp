#include "srhd/game/arcade/hsai_cache.hpp"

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

srhd::slice::Image make_image(int value) {
  srhd::slice::Image image;
  image.width = 2;
  image.height = 2;
  image.stride_bytes = 8;
  image.pixels.assign(16, static_cast<std::uint8_t>(value));
  return image;
}

void caches_and_evicts() {
  HsaiFrameCache cache(2, 0);
  int loads = 0;
  cache.set_loader([&](const std::string&, int index,
                       srhd::slice::Image& out) {
    ++loads;
    out = make_image(index);
    return true;
  });
  srhd::slice::Image image;
  check(cache.get("a", 0, image) && image.pixels[0] == 0, "a miss loads");
  check(cache.get("a", 0, image), "the second read hits");
  check(cache.stats().hits == 1 && cache.stats().misses == 1,
        "stats separate hits and misses");
  check(loads == 1, "the loader runs once");
  check(cache.size() == 1, "the entry is cached");

  check(cache.get("a", 1, image), "a second frame loads");
  check(cache.get("a", 2, image), "a third frame evicts the oldest");
  check(cache.size() == 2, "the cache respects capacity");
  check(cache.stats().evictions == 1, "the eviction is counted");
  check(cache.get("a", 0, image) && loads == 4, "the evicted frame reloads");
}

void rejects_missing_loader() {
  HsaiFrameCache cache(2, 0);
  srhd::slice::Image image;
  check(!cache.get("a", 0, image), "without a loader a miss fails");
  check(cache.stats().misses == 1, "the failed miss is counted");
}
} // namespace

int main() {
  caches_and_evicts();
  rejects_missing_loader();
  if (failures == 0) {
    std::puts("hsai_cache_tests: all checks passed");
    return 0;
  }
  return 1;
}
