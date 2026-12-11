#pragma once

#include "srhd/game/arcade/map.hpp"
#include "srhd/slice_contract.hpp"

#include <functional>

namespace srhd::game::arcade {

struct MapCacheCamera {
  double longitude = 0.0;
  double polar = 0.0;
};

struct MapCacheStats {
  int rebuilds = 0;
  int uploads = 0;
  int updates = 0;
  int reuses = 0;
};

// Destination for the cached map image (a GPU texture in the slice).
class MapTextureSink {
 public:
  virtual ~MapTextureSink() = default;
  virtual bool upload_texture(const slice::Image& image) = 0;
  virtual bool update_texture(const slice::Image& image) = 0;
};

// CPU-side map cache: rebuilds the base only when the map/camera changes and
// uploads once, then updates the existing texture in place.
class ArcadeMapCache {
 public:
  using Rebuild = std::function<void(slice::Image&)>;

  void adopt_base(slice::Image base);
  // Rebuilds into the base when the hard or soft keys changed; returns true on
  // a rebuild.
  bool refresh(const MapCacheCamera& camera, double radius,
               bool include_polygons, const Rebuild& rebuild);
  // Pushes the current base to the sink: upload on the first call, update after.
  bool publish(MapTextureSink& sink);

  bool has_base() const noexcept { return has_base_; }
  const slice::Image& base() const noexcept { return base_; }
  const MapCacheStats& stats() const noexcept { return stats_; }

 private:
  slice::Image base_;
  bool has_base_ = false;
  bool has_texture_ = false;
  bool dirty_ = true;
  MapCacheCamera camera_;
  double radius_ = -1.0;
  bool include_polygons_ = true;
  MapCacheStats stats_;
};

} // namespace srhd::game::arcade
