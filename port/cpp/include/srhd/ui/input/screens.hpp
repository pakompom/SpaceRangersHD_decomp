#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace srhd::ui::input {

enum class GameScreenId : std::uint8_t {
  kNone = 0,
  kMainMenu = 1,
  kIntroduction = 3,
  kHangar = 4,
  kPlanet = 5,
  kPlanetNo = 6,
  kPlanetQuest = 7,
  kEquipmentShop = 8,
  kShip = 10,
  kTalk = 11,
  kScanner = 12,
  kGovernment = 15,
  kStarMap = 16,
  kFilm = 17,
  kGalaxy = 18,
  kJump = 19,
  kRuinsTalk = 20,
  kArcadeBattle = 21,
  kLoad = 22,
  kSaveManager = 23,
  kGameLoad = 24,
  kGameMenu = 25,
  kSettings = 26,
  kGameEnd = 27,
  kInfo = 28,
  kRewards = 30,
  kAbout = 31,
  kScores = 32,
  kNewGame = 33,
  kGoodsShop = 34,
  kRating = 35,
  kSelectFace = 36,
  kJournal = 37,
  kLoadRobot = 38,
  kLoadQuest = 39,
  kLoadArcade = 40,
  kAchievements = 41,
};

bool is_continuous_screen(GameScreenId id) noexcept;
bool is_space_backdrop_screen(GameScreenId id) noexcept;

struct ScreenState {
  GameScreenId requested = GameScreenId::kLoad;
  GameScreenId current = GameScreenId::kNone;
  GameScreenId previous = GameScreenId::kNone;
  bool exit_screen_loop = false;
};

struct ScreenLoop {
  GameScreenId id = GameScreenId::kNone;
  std::string name;
  GameScreenId next_request = GameScreenId::kNone;
  bool exit_requested = false;
  std::uint32_t run_count = 0;
  std::uint32_t continuous_run_count = 0;
};

class ScreenRegistry {
 public:
  static constexpr std::size_t kSize = 42;

  ScreenLoop& register_screen(GameScreenId id, ScreenLoop loop = {});
  bool is_registered(GameScreenId id) const noexcept;
  ScreenLoop* find(GameScreenId id) noexcept;
  const ScreenLoop* find(GameScreenId id) const noexcept;
  GameScreenId form_to_id(const ScreenLoop* form) const noexcept;
  std::size_t size() const noexcept;

 private:
  std::array<std::optional<ScreenLoop>, kSize> screens_;
};

struct ScreenVisit {
  GameScreenId id = GameScreenId::kNone;
  bool continuous = false;
};

using ScreenRunCallback = std::function<void(ScreenLoop&, ScreenState&)>;

std::vector<ScreenVisit> run_main_screen_state_loop(
    ScreenRegistry& registry, ScreenState& state,
    const ScreenRunCallback& run = {});

} // namespace srhd::ui::input
