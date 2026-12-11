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

enum class GpuTimeStatus { pending, ready, lost };

class GxmRenderer final : public slice::Renderer {
 public:
  explicit GxmRenderer(const GxmConfig& config = {});
  ~GxmRenderer() override;

  GxmRenderer(const GxmRenderer&) = delete;
  GxmRenderer& operator=(const GxmRenderer&) = delete;

  slice::TextureHandle upload(const slice::Image& image) override;
  bool update(slice::TextureHandle texture, const slice::Image& image) override;
  void begin_frame() override;
  void draw(slice::TextureHandle texture, float x, float y, float width,
            float height) override;
  void end_frame() override;
  void shutdown() override;
  // ID of the last submitted frame, or zero before the first submission.
  std::uint32_t frame_id() const noexcept;
  // Time from scene submission to observed fragment completion. Includes GPU
  // queue time and the poller's nominal 100 us interval plus scheduling delay.
  // Sets time_us only when ready. Missed and expired samples are lost.
  GpuTimeStatus read_gpu_time(std::uint32_t id,
                             std::uint32_t& time_us) const noexcept;
  // Most recent available sample, or zero before the first observation.
  std::uint64_t gpu_time_us() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace srhd::render
