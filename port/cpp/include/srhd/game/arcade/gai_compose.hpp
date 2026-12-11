#pragma once

#include "srhd/game/arcade/gai.hpp"
#include "srhd/slice_contract.hpp"

#include <functional>
#include <vector>

namespace srhd::game::arcade {

enum class GaiComposeStatus { kReady, kEmpty, kError };

struct GaiComposeBase {
  slice::Image image;
  std::int32_t origin_x = 0;  // relative to the GAI bounds
  std::int32_t origin_y = 0;
  bool present = false;
};

struct GaiComposeState {
  slice::Image canvas;
  int sequence = -1;
  int last_position = -1;
  bool any_frame = false;
  const GaiComposeBase* base = nullptr;
};

// Decodes a base .gi image and its origin relative to the GAI bounds.
bool decode_gai_base(const std::vector<std::uint8_t>& bytes,
                     const GaiFile& file, GaiComposeBase& out);

// Decodes one source frame; defaults to decode_gai_frame.  Injected in tests.
using GaiFrameProvider =
    std::function<bool(const GaiFile&, const std::vector<std::uint8_t>&,
                       int source_frame, GaiFrameImage&)>;

// True when the file stores delta frames that must be composited (Flags & 1).
bool gai_requires_compose(const GaiFile& file);

// Composites the sequence up to `position`, accumulating deltas incrementally
// and resetting on sequence change or a backward seek.
GaiComposeStatus compose_gai_frame(GaiComposeState& state, const GaiFile& file,
                                   const std::vector<std::uint8_t>& blob,
                                   int sequence_index, int position,
                                   slice::Image& out,
                                   const GaiFrameProvider& provider = {});

void reset_gai_compose(GaiComposeState& state);

// Composites over a background base image; the base is drawn once per reset.
// Changing `state.base` (or its contents) resets the accumulated canvas.
GaiComposeStatus compose_gai_frame(GaiComposeState& state, const GaiFile& file,
                                   const std::vector<std::uint8_t>& blob,
                                   const GaiComposeBase& base,
                                   int sequence_index, int position,
                                   slice::Image& out,
                                   const GaiFrameProvider& provider = {});

} // namespace srhd::game::arcade
