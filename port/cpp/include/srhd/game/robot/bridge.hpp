#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace srhd::game::robot {

inline constexpr int kSupportAllowed = 0;
inline constexpr std::int32_t kBattleErrorBase = 100;
inline constexpr std::int32_t kBattleResultExit = 0;
inline constexpr std::int32_t kBattleResultInterrupted = 1;
inline constexpr std::int32_t kBattleResultCompleted = 3;
inline constexpr std::int32_t kBattleResultUnsupported = -1;
inline constexpr std::int32_t kBattleResultNoInterface = -2;
inline constexpr std::size_t kBattleStatisticsCount = 6;

struct RobotRect {
  std::int32_t left = 0;
  std::int32_t top = 0;
  std::int32_t right = 0;
  std::int32_t bottom = 0;
};

struct RobotTextImage {
  std::vector<std::uint8_t> pixels;
  std::int32_t pitch = 0;
  std::int32_t width = 0;
  std::int32_t height = 0;
};

using RobotSoundHandle = void*;

struct RobotCallbacks {
  std::function<void(std::u16string_view)> play_sound;
  std::function<RobotSoundHandle(std::u16string_view, std::int32_t,
                                 std::int32_t)>
      create_sound;
  std::function<void(RobotSoundHandle)> free_sound;
  std::function<void(RobotSoundHandle)> start_sound;
  std::function<int(RobotSoundHandle)> is_sound_playing;
  std::function<void(RobotSoundHandle, float)> set_sound_volume;
  std::function<void(RobotSoundHandle, float)> set_sound_pan;
  std::function<float(RobotSoundHandle)> get_sound_volume;
  std::function<float(RobotSoundHandle)> get_sound_pan;
  std::function<void(std::u16string_view, std::u16string_view, std::uint32_t,
                     std::int32_t, std::int32_t, std::int32_t, std::int32_t,
                     std::int32_t, std::int32_t, std::int32_t,
                     const RobotRect*, RobotTextImage*)>
      render_text;
  std::function<void(RobotTextImage*)> free_text;
  std::function<void(float)> set_progress;
  std::function<void()> play_music;
  std::function<void()> release_textures;
  std::function<float()> get_music_volume;
  std::function<void(float)> set_music_volume;
};

struct DisplaySettings {
  void* direct3d = nullptr;
  void* device = nullptr;
  bool show_stencil_shadows = true;
  bool show_proj_shadows = true;
  bool select_ex = false;
  bool land_textures_gloss = true;
  bool obj_textures_gloss = true;
  bool software_cursor = false;
  std::uint8_t sky = 2;
  std::uint8_t robot_shadow = 1;
  std::int32_t color_depth = 32;
  std::int32_t screen_width = 1024;
  std::int32_t screen_height = 768;
  std::int32_t refresh_rate = 0;
  float brightness = 0.5f;
  float contrast = 0.5f;
  std::int32_t fsaa_samples = 0;
  std::int32_t anisotropy = 0;
  float max_distance = 0.0f;
  bool vsync = false;
};

class IRobotInterface {
public:
  virtual ~IRobotInterface() = default;
  virtual void initialize(const RobotCallbacks& callbacks) = 0;
  virtual void finalize() = 0;
  virtual int support() = 0;
  virtual std::int32_t run(
      std::string_view map_name, const DisplaySettings& settings,
      std::string_view language, std::string_view start_text,
      std::string_view win_text, std::string_view loss_text,
      std::string_view terron_name,
      std::array<std::int32_t, kBattleStatisticsCount>& statistics) = 0;
};

struct RobotBattleRequest {
  std::string map_file_name;
  std::string start_text;
  std::string win_text;
  std::string loss_text;
  std::string terron_name;
  std::optional<std::int32_t> map_id;
  std::int32_t difficulty = 1;
};

struct RobotHost {
  DisplaySettings settings;
  float robot_brightness = 0.5f;
  float robot_contrast = 0.5f;
  std::string language = "English";
  RobotCallbacks callbacks;
  std::function<void()> before_run;
  std::function<void()> after_run;
  std::function<void()> request_exit;
  std::function<void()> return_to_menu;
  std::function<void(std::int32_t, std::int32_t, std::int32_t)>
      record_completion;
};

struct BattleOutcome {
  std::int32_t result = kBattleResultInterrupted;
  std::array<std::int32_t, kBattleStatisticsCount> statistics{};
  bool error = false;
  bool warning = false;
  bool exit_requested = false;
  bool completion_recorded = false;
  bool return_requested = false;
};

BattleOutcome run_planetary_battle(const RobotBattleRequest& request,
                                   IRobotInterface& robot_interface,
                                   const RobotHost& host);

BattleOutcome run_planetary_battle(const RobotBattleRequest& request,
                                   IRobotInterface* robot_interface,
                                   const RobotHost& host);

} // namespace srhd::game::robot
