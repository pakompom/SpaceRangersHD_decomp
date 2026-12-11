#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace srhd::slice {

enum class PixelFormat : std::uint8_t { kBgra8888 };

struct Image {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::uint32_t stride_bytes = 0;
  PixelFormat format = PixelFormat::kBgra8888;
  std::vector<std::uint8_t> pixels;
};

class DecodeError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

using TextureHandle = std::uint32_t;

constexpr TextureHandle kInvalidTexture = 0;

class Renderer {
 public:
  virtual ~Renderer() = default;
  virtual TextureHandle upload(const Image& image) = 0;
  // Replaces the pixels of an existing texture.  Returns false when the
  // renderer or texture cannot take an in-place update.
  virtual bool update(TextureHandle /*texture*/, const Image& /*image*/) {
    return false;
  }
  virtual void begin_frame() = 0;
  virtual void draw(TextureHandle texture, float x, float y, float width,
                    float height) = 0;
  virtual void end_frame() = 0;
  virtual void shutdown() = 0;
};

} // namespace srhd::slice
