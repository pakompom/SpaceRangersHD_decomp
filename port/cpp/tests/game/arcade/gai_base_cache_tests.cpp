#include "srhd/game/arcade/gai_base_cache.hpp"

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

GaiComposeBase make_base(int value) {
  GaiComposeBase base;
  base.present = true;
  base.origin_x = value;
  base.image.width = 2;
  base.image.height = 2;
  base.image.stride_bytes = 8;
  base.image.pixels.assign(16, static_cast<std::uint8_t>(value));
  return base;
}

void caches_and_evicts() {
  GaiBaseCache cache(2, 0);
  int loads = 0;
  cache.set_loader([&](const std::string& key, GaiComposeBase& out) {
    ++loads;
    out = make_base(key.size());
    return true;
  });
  GaiComposeBase base;
  check(cache.get("a", base) && base.image.pixels[0] == 1, "a miss loads");
  check(cache.get("a", base), "the second read hits");
  check(cache.stats().hits == 1 && cache.stats().misses == 1,
        "stats separate hits and misses");
  check(loads == 1, "the loader runs once");
  check(cache.get("bb", base), "a second key loads");
  check(cache.get("ccc", base), "a third key evicts the least recent");
  check(cache.size() == 2 && cache.stats().evictions == 1,
        "capacity and eviction are tracked");
  check(cache.get("a", base) && loads == 4, "the evicted base reloads");
  check(cache.bytes() > 0, "pixel bytes are accounted");
}

void rejects_missing_loader() {
  GaiBaseCache cache;
  GaiComposeBase base;
  check(!cache.get("a", base), "without a loader a miss fails");
  check(cache.stats().misses == 1, "the failed miss is counted");
}
} // namespace

int main() {
  caches_and_evicts();
  rejects_missing_loader();
  if (failures == 0) {
    std::puts("gai_base_cache_tests: all checks passed");
    return 0;
  }
  return 1;
}
