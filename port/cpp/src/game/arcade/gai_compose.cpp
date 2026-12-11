#include "srhd/game/arcade/gai_compose.hpp"

#include "srhd/assets/gi_decoder.hpp"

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
  state.base = nullptr;
}

bool decode_gai_base(const std::vector<std::uint8_t>& bytes,
                     const GaiFile& file, GaiComposeBase& out) {
  out = GaiComposeBase{};
  if (bytes.size() < 0x18) {
    return false;
  }
  const auto read_i32 = [&](std::size_t at) {
    return static_cast<std::int32_t>(
        static_cast<std::uint32_t>(bytes[at]) |
        (static_cast<std::uint32_t>(bytes[at + 1]) << 8) |
        (static_cast<std::uint32_t>(bytes[at + 2]) << 16) |
        (static_cast<std::uint32_t>(bytes[at + 3]) << 24));
  };
  const std::int32_t left = read_i32(0x08);
  const std::int32_t top = read_i32(0x0C);
  const std::int32_t right = read_i32(0x10);
  const std::int32_t bottom = read_i32(0x14);
  if (right <= left || bottom <= top) {
    return false;
  }
  try {
    out.image = srhd::assets::decode_gi(bytes);
  } catch (const std::exception&) {
    return false;
  }
  out.origin_x = left - file.left;
  out.origin_y = top - file.top;
  out.present = true;
  return true;
}

namespace {
GaiComposeStatus compose_impl(GaiComposeState& state, const GaiFile& file,
                              const std::vector<std::uint8_t>& blob,
                              const GaiComposeBase* base, int sequence_index,
                              int position, slice::Image& out,
                              const GaiFrameProvider& provider);
} // namespace

GaiComposeStatus compose_gai_frame(GaiComposeState& state, const GaiFile& file,
                                   const std::vector<std::uint8_t>& blob,
                                   int sequence_index, int position,
                                   slice::Image& out,
                                   const GaiFrameProvider& provider) {
  return compose_impl(state, file, blob, nullptr, sequence_index, position, out,
                      provider);
}

GaiComposeStatus compose_gai_frame(GaiComposeState& state, const GaiFile& file,
                                   const std::vector<std::uint8_t>& blob,
                                   const GaiComposeBase& base,
                                   int sequence_index, int position,
                                   slice::Image& out,
                                   const GaiFrameProvider& provider) {
  return compose_impl(state, file, blob, &base, sequence_index, position, out,
                      provider);
}

namespace {
GaiComposeStatus compose_impl(GaiComposeState& state, const GaiFile& file,
                              const std::vector<std::uint8_t>& blob,
                              const GaiComposeBase* base, int sequence_index,
                              int position, slice::Image& out,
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

  const bool base_changed = state.base != base;
  if (state.canvas.width == 0 || state.sequence != sequence_index ||
      position < state.last_position || base_changed) {
    state.canvas = slice::Image{};
    state.canvas.width = static_cast<std::uint32_t>(width);
    state.canvas.height = static_cast<std::uint32_t>(height);
    state.canvas.stride_bytes = static_cast<std::uint32_t>(width) * 4;
    state.canvas.pixels.assign(
        static_cast<std::size_t>(width) * height * 4, 0);
    state.sequence = sequence_index;
    state.last_position = -1;
    state.any_frame = false;
    state.base = base;
    if (base != nullptr && base->present) {
      GaiFrameImage base_frame;
      base_frame.image = base->image;
      base_frame.origin_x = base->origin_x;
      base_frame.origin_y = base->origin_y;
      base_frame.present = true;
      blit_straight(state.canvas, base_frame, base->origin_x, base->origin_y);
      state.any_frame = true;
    }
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
} // namespace

} // namespace srhd::game::arcade
