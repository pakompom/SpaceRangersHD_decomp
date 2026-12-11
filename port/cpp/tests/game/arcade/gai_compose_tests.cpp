#include "srhd/game/arcade/gai_compose.hpp"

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

GaiFile make_file() {
  GaiFile file;
  file.left = 0;
  file.top = 0;
  file.right = 10;
  file.bottom = 10;
  file.flags = 1;
  file.frames.resize(2);
  GaiSequence sequence;
  sequence.frames.push_back(GaiSequenceFrame{0, 16});
  sequence.frames.push_back(GaiSequenceFrame{1, 16});
  file.sequences.push_back(sequence);
  return file;
}

GaiFrameImage make_delta(int size, int origin_x, int origin_y, int r, int g,
                         int b) {
  GaiFrameImage frame;
  frame.present = true;
  frame.origin_x = origin_x;
  frame.origin_y = origin_y;
  frame.image.width = static_cast<std::uint32_t>(size);
  frame.image.height = static_cast<std::uint32_t>(size);
  frame.image.stride_bytes = static_cast<std::uint32_t>(size) * 4;
  frame.image.pixels.assign(static_cast<std::size_t>(size) * size * 4, 0);
  for (std::size_t i = 0; i < frame.image.pixels.size(); i += 4) {
    frame.image.pixels[i] = static_cast<std::uint8_t>(b);
    frame.image.pixels[i + 1] = static_cast<std::uint8_t>(g);
    frame.image.pixels[i + 2] = static_cast<std::uint8_t>(r);
    frame.image.pixels[i + 3] = 255;
  }
  return frame;
}

std::uint8_t channel(const srhd::slice::Image& image, int x, int y,
                     int channel_index) {
  return image.pixels[static_cast<std::size_t>(y) * image.stride_bytes +
                      static_cast<std::size_t>(x) * 4 +
                      static_cast<std::size_t>(channel_index)];
}

void accumulates_and_resets() {
  const GaiFile file = make_file();
  const std::vector<std::uint8_t> blob;
  int calls = 0;
  const GaiFrameProvider provider =
      [&](const GaiFile&, const std::vector<std::uint8_t>&, int source,
          GaiFrameImage& frame) {
        ++calls;
        frame = source == 0 ? make_delta(4, 0, 0, 255, 0, 0)
                            : make_delta(2, 2, 2, 0, 255, 0);
        return true;
      };
  GaiComposeState state;
  srhd::slice::Image out;
  check(compose_gai_frame(state, file, blob, 0, 0, out, provider) ==
            GaiComposeStatus::kReady,
        "position zero composites the first frame");
  check(channel(out, 0, 0, 2) == 255 && channel(out, 0, 0, 1) == 0,
        "the first delta is red");
  check(compose_gai_frame(state, file, blob, 0, 1, out, provider) ==
            GaiComposeStatus::kReady,
        "position one composites the next delta");
  check(calls == 2, "only the new delta is decoded");
  check(channel(out, 2, 2, 1) == 255 && channel(out, 2, 2, 2) == 0,
        "the second delta is green");
  check(channel(out, 0, 0, 2) == 255, "the first delta is kept");

  check(compose_gai_frame(state, file, blob, 0, 0, out, provider) ==
            GaiComposeStatus::kReady,
        "a backward seek recomposites");
  check(calls == 3, "only the first frame is redrawn");
  check(channel(out, 2, 2, 2) == 255 && channel(out, 2, 2, 1) == 0,
        "the reset dropped the green delta");
}

GaiComposeBase make_base(int r, int g, int b) {
  GaiComposeBase base;
  base.present = true;
  base.image.width = 10;
  base.image.height = 10;
  base.image.stride_bytes = 10 * 4;
  base.image.pixels.assign(10 * 10 * 4, 0);
  for (std::size_t i = 0; i < base.image.pixels.size(); i += 4) {
    base.image.pixels[i] = static_cast<std::uint8_t>(b);
    base.image.pixels[i + 1] = static_cast<std::uint8_t>(g);
    base.image.pixels[i + 2] = static_cast<std::uint8_t>(r);
    base.image.pixels[i + 3] = 255;
  }
  return base;
}

void composites_over_base() {
  const GaiFile file = make_file();
  const std::vector<std::uint8_t> blob;
  const GaiFrameProvider provider =
      [](const GaiFile&, const std::vector<std::uint8_t>&, int source,
         GaiFrameImage& frame) {
        if (source == 1) {
          frame = make_delta(2, 2, 2, 0, 255, 0);
          return true;
        }
        return false;
      };
  GaiComposeBase blue = make_base(0, 0, 255);
  GaiComposeState state;
  srhd::slice::Image out;
  check(compose_gai_frame(state, file, blob, blue, 0, 1, out, provider) ==
            GaiComposeStatus::kReady,
        "the base frame is ready");
  check(channel(out, 0, 0, 0) == 255 && channel(out, 0, 0, 2) == 0,
        "the base paints the whole canvas");
  check(channel(out, 2, 2, 1) == 255 && channel(out, 2, 2, 0) == 0,
        "the delta paints over the base");

  GaiComposeBase red = make_base(255, 0, 0);
  check(compose_gai_frame(state, file, blob, red, 0, 0, out, provider) ==
            GaiComposeStatus::kReady,
        "changing the base resets the canvas");
  check(channel(out, 2, 2, 2) == 255 && channel(out, 2, 2, 1) == 0,
        "the old green delta is dropped");
}

void same_position_is_noop() {
  const GaiFile file = make_file();
  const std::vector<std::uint8_t> blob;
  int calls = 0;
  const GaiFrameProvider provider =
      [&](const GaiFile&, const std::vector<std::uint8_t>&, int,
          GaiFrameImage& frame) {
        ++calls;
        frame = make_delta(4, 0, 0, 10, 20, 30);
        return true;
      };
  GaiComposeState state;
  srhd::slice::Image out;
  compose_gai_frame(state, file, blob, 0, 1, out, provider);
  const int after_first = calls;
  compose_gai_frame(state, file, blob, 0, 1, out, provider);
  check(calls == after_first, "the same position decodes nothing new");
}

void guards_and_flags() {
  GaiFile file = make_file();
  const std::vector<std::uint8_t> blob;
  GaiComposeState state;
  srhd::slice::Image out;
  check(compose_gai_frame(state, file, blob, 5, 0, out) ==
            GaiComposeStatus::kError,
        "a bad sequence is rejected");
  check(compose_gai_frame(state, file, blob, 0, 9, out) ==
            GaiComposeStatus::kError,
        "a bad position is rejected");
  check(gai_requires_compose(file), "flags bit zero requests compose");
  file.flags = 0;
  check(!gai_requires_compose(file), "flags without the bit need no compose");
}

void missing_first_frame_is_empty() {
  const GaiFile file = make_file();
  const std::vector<std::uint8_t> blob;
  const GaiFrameProvider provider = [](const GaiFile&,
                                       const std::vector<std::uint8_t>&, int,
                                       GaiFrameImage&) { return false; };
  GaiComposeState state;
  srhd::slice::Image out;
  check(compose_gai_frame(state, file, blob, 0, 0, out, provider) ==
            GaiComposeStatus::kEmpty,
        "an absent frame yields an empty canvas");
}
} // namespace

int main() {
  accumulates_and_resets();
  composites_over_base();
  same_position_is_noop();
  guards_and_flags();
  missing_first_frame_is_empty();
  if (failures == 0) {
    std::puts("gai_compose_tests: all checks passed");
    return 0;
  }
  return 1;
}
