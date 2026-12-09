#include "srhd/ui/input/screens.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace srhd::ui::input;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

constexpr std::uint8_t value(GameScreenId id) noexcept {
  return static_cast<std::uint8_t>(id);
}

} // namespace

int main() {
  check(ScreenRegistry::kSize == 42, "registry has 42 slots");
  check(value(GameScreenId::kNone) == 0, "screenNone is 0");
  check(value(GameScreenId::kMainMenu) == 1, "screenMainMenu is 1");
  check(value(GameScreenId::kIntroduction) == 3, "screenIntroduction is 3");
  check(value(GameScreenId::kShip) == 10, "screenShip is 10");
  check(value(GameScreenId::kStarMap) == 16, "screenStarMap is 16");
  check(value(GameScreenId::kFilm) == 17, "screenFilm is 17");
  check(value(GameScreenId::kArcadeBattle) == 21,
        "screenArcadeBattle is 21");
  check(value(GameScreenId::kLoad) == 22, "screenLoad is 22");
  check(value(GameScreenId::kAchievements) == 41,
        "screenAchievements is 41");

  check(is_continuous_screen(GameScreenId::kStarMap), "star map continuous");
  check(is_continuous_screen(GameScreenId::kFilm), "film continuous");
  check(is_continuous_screen(GameScreenId::kArcadeBattle),
        "arcade battle continuous");
  check(!is_continuous_screen(GameScreenId::kLoad), "load not continuous");
  check(is_space_backdrop_screen(GameScreenId::kGalaxy),
        "galaxy uses space backdrop");
  check(!is_space_backdrop_screen(GameScreenId::kLoad),
        "load does not use space backdrop");

  ScreenRegistry registry;
  check(registry.size() == 0, "empty registry");
  check(!registry.is_registered(GameScreenId::kStarMap), "unregistered id");
  ScreenLoop& star_map = registry.register_screen(GameScreenId::kStarMap);
  star_map.name = "fStarMap";
  star_map.next_request = GameScreenId::kFilm;
  registry.register_screen(GameScreenId::kFilm).next_request =
      GameScreenId::kArcadeBattle;
  registry.register_screen(GameScreenId::kArcadeBattle);
  registry.register_screen(GameScreenId::kMainMenu).next_request =
      GameScreenId::kSaveManager;
  registry.register_screen(GameScreenId::kSaveManager).exit_requested = true;
  registry.register_screen(GameScreenId::kLoad);

  check(registry.size() == 6, "six screens registered");
  check(registry.is_registered(GameScreenId::kFilm), "film registered");
  check(registry.form_to_id(&star_map) == GameScreenId::kStarMap,
        "form_to_id finds registered loop");
  check(registry.form_to_id(nullptr) == GameScreenId::kNone,
        "nil matches the first empty slot");

  ScreenState state;
  state.requested = GameScreenId::kStarMap;
  const auto visits = run_main_screen_state_loop(registry, state);
  check(visits.size() == 3, "three continuous screens visited");
  if (visits.size() == 3) {
    check(visits[0].id == GameScreenId::kStarMap && visits[0].continuous,
          "first visit is star map with RunContinuous");
    check(visits[1].id == GameScreenId::kFilm && visits[1].continuous,
          "second visit is film with RunContinuous");
    check(visits[2].id == GameScreenId::kArcadeBattle && visits[2].continuous,
          "third visit is arcade battle with RunContinuous");
  }
  check(state.previous == GameScreenId::kArcadeBattle,
        "previous id is last visited screen");
  check(state.current == GameScreenId::kNone, "current id cleared after run");
  check(state.requested == GameScreenId::kNone, "request cleared before run");
  check(registry.find(GameScreenId::kFilm)->continuous_run_count == 1,
        "continuous run counter incremented");
  check(registry.find(GameScreenId::kFilm)->run_count == 0,
        "normal run counter untouched for continuous screen");

  ScreenState menu_state;
  menu_state.requested = GameScreenId::kMainMenu;
  const auto menu_visits = run_main_screen_state_loop(registry, menu_state);
  check(menu_visits.size() == 2, "menu chain visits two screens");
  if (menu_visits.size() == 2) {
    check(!menu_visits[0].continuous && !menu_visits[1].continuous,
          "menu chain uses Run");
  }
  check(menu_state.exit_screen_loop, "exit_requested stops the loop");
  check(menu_state.previous == GameScreenId::kSaveManager,
        "previous id after menu chain");

  ScreenState none_state;
  none_state.requested = GameScreenId::kNone;
  check(run_main_screen_state_loop(registry, none_state).empty(),
        "screenNone exits immediately");
  none_state.requested = GameScreenId::kLoad;
  none_state.exit_screen_loop = true;
  check(run_main_screen_state_loop(registry, none_state).empty(),
        "exit flag checked before request");
  none_state.exit_screen_loop = false;
  const auto load_visits = run_main_screen_state_loop(registry, none_state);
  check(load_visits.size() == 1 && load_visits[0].id == GameScreenId::kLoad,
        "unchained screen exits after one run");

  ScreenState callback_state;
  callback_state.requested = GameScreenId::kLoad;
  int callback_calls = 0;
  const auto callback_visits = run_main_screen_state_loop(
      registry, callback_state,
      [&callback_calls](ScreenLoop& loop, ScreenState& current) {
        ++loop.run_count;
        if (++callback_calls == 1) {
          current.requested = GameScreenId::kStarMap;
        }
      });
  check(callback_visits.size() == 2 &&
            callback_visits[1].id == GameScreenId::kStarMap &&
            callback_visits[1].continuous,
        "custom run callback can request a continuous screen");

  return failures == 0 ? 0 : 1;
}
