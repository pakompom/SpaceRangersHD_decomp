#pragma once

#include "srhd/game/arcade/camera.hpp"
#include "srhd/game/arcade/map.hpp"
#include "srhd/slice_contract.hpp"

namespace srhd::game::arcade {

struct MapRasterOptions {
  double radius = 1000.0;       // fallback when a point has radius 0
  bool include_polygons = false;
  bool include_polygon_outlines = false;
};

struct MapRasterStats {
  int segments = 0;          // projected and drawn
  int culled = 0;            // back hemisphere
  int pixels = 0;            // covered line pixels
  int polygons = 0;          // filled triangles
  int culled_polygons = 0;   // triangles with an invisible vertex
  int polygon_pixels = 0;    // covered polygon pixels
  int polygon_outlines = 0;  // outlined triangles
  int outline_pixels = 0;    // covered outline pixels
};

// Rasterizes the stop lines of `map` into `target` (BGRA) using the camera.
void rasterize_map(slice::Image& target, const ArcadeMap& map,
                   const ArcadeCamera& camera, const MapRasterOptions& options,
                   MapRasterStats& stats);

} // namespace srhd::game::arcade
