#include "srhd/game/arcade/map_cache.hpp"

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

srhd::slice::Image make_base() {
  srhd::slice::Image image;
  image.width = 8;
  image.height = 8;
  image.stride_bytes = 8 * 4;
  image.pixels.assign(8 * 8 * 4, 0);
  return image;
}

struct FakeSink : MapTextureSink {
  int uploads = 0;
  int updates = 0;
  bool upload_texture(const srhd::slice::Image&) override {
    ++uploads;
    return true;
  }
  bool update_texture(const srhd::slice::Image&) override {
    ++updates;
    return true;
  }
};

void rebuilds_and_publishes() {
  ArcadeMapCache cache;
  cache.adopt_base(make_base());
  int rebuilds = 0;
  const auto rebuild = [&](srhd::slice::Image&) { ++rebuilds; };
  MapCacheCamera camera{10.0, 20.0};
  check(cache.refresh(camera, 900.0, true, rebuild), "first refresh rebuilds");
  check(rebuilds == 1, "the rebuild callback ran");
  check(!cache.refresh(camera, 900.0, true, rebuild), "no change, no rebuild");

  FakeSink sink;
  check(cache.publish(sink), "the first publish uploads");
  check(sink.uploads == 1 && sink.updates == 0, "upload once");
  check(cache.publish(sink), "the second publish updates");
  check(sink.updates == 1, "update after the upload");
  check(cache.stats().rebuilds == 1 && cache.stats().uploads == 1 &&
            cache.stats().updates == 1,
        "stats follow the work");
}

void camera_and_hard_keys() {
  ArcadeMapCache cache;
  cache.adopt_base(make_base());
  int rebuilds = 0;
  const auto rebuild = [&](srhd::slice::Image&) { ++rebuilds; };
  MapCacheCamera camera{0.0, 0.0};
  cache.refresh(camera, 900.0, true, rebuild);
  camera.longitude = 0.0005;
  check(!cache.refresh(camera, 900.0, true, rebuild),
        "sub-epsilon camera motion is ignored");
  camera.longitude = 2.0;
  check(cache.refresh(camera, 900.0, true, rebuild), "camera motion rebuilds");
  check(!cache.refresh(camera, 800.0, true, rebuild) == false,
        "radius change rebuilds");
  check(cache.refresh(camera, 800.0, false, rebuild), "polygon flag rebuilds");
  check(rebuilds == 4, "each hard/soft change rebuilt once");
}

void missing_base_is_refused() {
  ArcadeMapCache cache;
  FakeSink sink;
  check(!cache.publish(sink), "no base means no publish");
  check(cache.stats().uploads == 0, "nothing was uploaded");
}
} // namespace

int main() {
  rebuilds_and_publishes();
  camera_and_hard_keys();
  missing_base_is_refused();
  if (failures == 0) {
    std::puts("map_cache_tests: all checks passed");
    return 0;
  }
  return 1;
}
