#pragma once

#include "srhd/game/arcade/camera.hpp"
#include "srhd/game/arcade/map.hpp"
#include "srhd/slice_contract.hpp"

#include <vector>

namespace srhd::game::arcade {

struct MapRasterOptions {
  double radius = 1000.0;       // fallback when a point has radius 0
  bool include_polygons = false;
  bool include_polygon_outlines = false;
  bool depth_test = false;  // requires a depth buffer passed to rasterize_map
  bool depth_test_lines = false;  // lines test against the polygon depth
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
  int depth_tests = 0;       // polygon pixels tested against the depth buffer
  int depth_rejected = 0;    // polygon pixels hidden by a nearer pixel
  int line_depth_rejected = 0;  // line pixels hidden by a nearer pixel
};

// Rasterizes the stop lines of `map` into `target` (BGRA) using the camera.
void rasterize_map(slice::Image& target, const ArcadeMap& map,
                   const ArcadeCamera& camera, const MapRasterOptions& options,
                   MapRasterStats& stats);

// Same as above; with options.depth_test the buffer stores 1/zv per pixel
// (larger is nearer) and must hold width*height floats.  Painter sorting is
// kept, so a correct depth test yields the same image regardless of input
// order.
void rasterize_map(slice::Image& target, const ArcadeMap& map,
                   const ArcadeCamera& camera, const MapRasterOptions& options,
                   MapRasterStats& stats, std::vector<float>& depth_buffer);

} // namespace srhd::game::arcade
