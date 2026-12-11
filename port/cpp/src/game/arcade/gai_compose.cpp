#include "srhd/game/arcade/gai_compose.hpp"

#include <algorithm>
#include <cmath>

namespace srhd::game::arcade {

namespace {
void blit_straight(slice::Image& destination, const GaiFrameImage& frame,
                   int x, int y) {
  const slice::Image& source = frame.image;
  if (source.width == 0 || source.height == 0) {
    return;
  }
  for (std::uint32_t sy = 0; sy < source.height; ++sy) {
    const int py = y + static_cast<int>(sy);
    if (py < 0 || static_cast<std::uint32_t>(py) >= destination.height) {
      continue;
    }
    for (std::uint32_t sx = 0; sx < source.width; ++sx) {
      const int px = x + static_cast<int>(sx);
      if (px < 0 || static_cast<std::uint32_t>(px) >= destination.width) {
        continue;
      }
      const std::uint8_t* src =
          source.pixels.data() + static_cast<std::size_t>(sy) * source.stride_bytes +
          static_cast<std::size_t>(sx) * 4;
      const double alpha = src[3] / 255.0;
      if (alpha <= 0.0) {
        continue;
      }
      std::uint8_t* dst =
          destination.pixels.data() +
          static_cast<std::size_t>(py) * destination.stride_bytes +
          static_cast<std::size_t>(px) * 4;
      for (int channel = 0; channel < 3; ++channel) {
        dst[channel] = static_cast<std::uint8_t>(
            std::lround(src[channel] * alpha + dst[channel] * (1.0 - alpha)));
        dst[channel] = std::max<std::uint8_t>(dst[channel], 0);
      }
      dst[3] = 255;
    }
  }
}
} // namespace

bool gai_requires_compose(const GaiFile& file) {
  return (file.flags & 1u) != 0;
}

void reset_gai_compose(GaiComposeState& state) {
  state.canvas = slice::Image{};
  state.sequence = -1;
  state.last_position = -1;
  state.any_frame = false;
}

GaiComposeStatus compose_gai_frame(GaiComposeState& state, const GaiFile& file,
                                   const std::vector<std::uint8_t>& blob,
                                   int sequence_index, int position,
                                   slice::Image& out,
                                   const GaiFrameProvider& provider) {
  if (sequence_index < 0 ||
      static_cast<std::size_t>(sequence_index) >= file.sequences.size() ||
      position < 0) {
    return GaiComposeStatus::kError;
  }
  const int width = file.right - file.left;
  const int height = file.bottom - file.top;
  if (width <= 0 || height <= 0) {
    return GaiComposeStatus::kError;
  }
  const GaiSequence& sequence =
      file.sequences[static_cast<std::size_t>(sequence_index)];
  if (position >= static_cast<int>(sequence.frames.size())) {
    return GaiComposeStatus::kError;
  }

  if (state.canvas.width == 0 || state.sequence != sequence_index ||
      position < state.last_position) {
    state.canvas = slice::Image{};
    state.canvas.width = static_cast<std::uint32_t>(width);
    state.canvas.height = static_cast<std::uint32_t>(height);
    state.canvas.stride_bytes = static_cast<std::uint32_t>(width) * 4;
    state.canvas.pixels.assign(
        static_cast<std::size_t>(width) * height * 4, 0);
    state.sequence = sequence_index;
    state.last_position = -1;
    state.any_frame = false;
  }

  const int start = state.last_position + 1;
  for (int p = start; p <= position; ++p) {
    const int source_frame = sequence.frames[static_cast<std::size_t>(p)].source_frame;
    if (source_frame < 0) {
      continue;
    }
    GaiFrameImage frame;
    const bool decoded =
        provider ? provider(file, blob, source_frame, frame)
                 : decode_gai_frame(blob, file, source_frame, frame);
    if (!decoded || !frame.present) {
      continue;
    }
    blit_straight(state.canvas, frame, frame.origin_x, frame.origin_y);
    state.any_frame = true;
  }
  state.last_position = position;
  out = state.canvas;
  return state.any_frame ? GaiComposeStatus::kReady : GaiComposeStatus::kEmpty;
}

} // namespace srhd::game::arcade
