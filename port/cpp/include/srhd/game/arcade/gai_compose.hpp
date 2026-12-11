#pragma once

#include "srhd/game/arcade/gai.hpp"
#include "srhd/slice_contract.hpp"

#include <functional>
#include <vector>

namespace srhd::game::arcade {

enum class GaiComposeStatus { kReady, kEmpty, kError };

struct GaiComposeState {
  slice::Image canvas;
  int sequence = -1;
  int last_position = -1;
  bool any_frame = false;
};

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

} // namespace srhd::game::arcade
