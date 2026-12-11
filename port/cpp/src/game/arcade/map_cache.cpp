#include "srhd/game/arcade/map_cache.hpp"

#include <cmath>
#include <utility>

namespace srhd::game::arcade {

namespace {
constexpr double kCameraEpsilon = 1e-3;
} // namespace

void ArcadeMapCache::adopt_base(slice::Image base) {
  base_ = std::move(base);
  has_base_ = base_.width != 0 && base_.height != 0;
  has_texture_ = false;
  dirty_ = true;
}

bool ArcadeMapCache::refresh(const MapCacheCamera& camera, double radius,
                             bool include_polygons, const Rebuild& rebuild) {
  const bool hard = !has_base_ || radius != radius_ ||
                    include_polygons != include_polygons_;
  const bool soft = std::fabs(camera.longitude - camera_.longitude) >
                        kCameraEpsilon ||
                    std::fabs(camera.polar - camera_.polar) > kCameraEpsilon;
  if (!dirty_ && !hard && !soft) {
    return false;
  }
  radius_ = radius;
  include_polygons_ = include_polygons;
  camera_ = camera;
  dirty_ = false;
  if (!has_base_ || rebuild == nullptr) {
    return false;
  }
  rebuild(base_);
  ++stats_.rebuilds;
  return true;
}

bool ArcadeMapCache::publish(MapTextureSink& sink) {
  if (!has_base_) {
    return false;
  }
  if (!has_texture_) {
    if (!sink.upload_texture(base_)) {
      return false;
    }
    has_texture_ = true;
    ++stats_.uploads;
    return true;
  }
  if (!sink.update_texture(base_)) {
    return false;
  }
  ++stats_.updates;
  return true;
}

} // namespace srhd::game::arcade
