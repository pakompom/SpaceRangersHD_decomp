#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include <srhd/slice_contract.hpp>

namespace srhd::render {

struct GxmConfig {
  std::string sprite_vertex = "app0:shaders/srhd_sprite_v.gxp";
  std::string sprite_fragment = "app0:shaders/srhd_texture_f.gxp";
  std::string clear_vertex = "app0:shaders/srhd_clear_v.gxp";
  std::string clear_fragment = "app0:shaders/srhd_clear_f.gxp";
};

class GxmRenderer final : public slice::Renderer {
 public:
  explicit GxmRenderer(const GxmConfig& config = {});
  ~GxmRenderer() override;

  GxmRenderer(const GxmRenderer&) = delete;
  GxmRenderer& operator=(const GxmRenderer&) = delete;

  slice::TextureHandle upload(const slice::Image& image) override;
  void begin_frame() override;
  void draw(slice::TextureHandle texture, float x, float y, float width,
            float height) override;
  void end_frame() override;
  void shutdown() override;
  std::uint64_t gpu_time_us() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace srhd::render
