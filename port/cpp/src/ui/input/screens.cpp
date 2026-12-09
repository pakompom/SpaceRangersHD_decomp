#include "srhd/ui/input/screens.hpp"

#include <utility>

namespace srhd::ui::input {

namespace {

constexpr std::size_t index_of(GameScreenId id) noexcept {
  return static_cast<std::size_t>(static_cast<std::uint8_t>(id));
}

} // namespace

bool is_continuous_screen(GameScreenId id) noexcept {
  return id == GameScreenId::kStarMap || id == GameScreenId::kFilm ||
         id == GameScreenId::kArcadeBattle;
}

bool is_space_backdrop_screen(GameScreenId id) noexcept {
  return id == GameScreenId::kStarMap || id == GameScreenId::kGalaxy ||
         id == GameScreenId::kFilm || id == GameScreenId::kTalk;
}

ScreenLoop& ScreenRegistry::register_screen(GameScreenId id, ScreenLoop loop) {
  const std::size_t index = index_of(id);
  loop.id = id;
  screens_[index] = std::move(loop);
  return *screens_[index];
}

bool ScreenRegistry::is_registered(GameScreenId id) const noexcept {
  const std::size_t index = index_of(id);
  return index < screens_.size() && screens_[index].has_value();
}

ScreenLoop* ScreenRegistry::find(GameScreenId id) noexcept {
  const std::size_t index = index_of(id);
  if (index >= screens_.size() || !screens_[index].has_value()) {
    return nullptr;
  }
  return &*screens_[index];
}

const ScreenLoop* ScreenRegistry::find(GameScreenId id) const noexcept {
  const std::size_t index = index_of(id);
  if (index >= screens_.size() || !screens_[index].has_value()) {
    return nullptr;
  }
  return &*screens_[index];
}

GameScreenId ScreenRegistry::form_to_id(const ScreenLoop* form) const noexcept {
  for (std::size_t index = 0; index < screens_.size(); ++index) {
    const ScreenLoop* candidate =
        screens_[index].has_value() ? &*screens_[index] : nullptr;
    if (candidate == form) {
      return static_cast<GameScreenId>(index);
    }
  }
  return GameScreenId::kNone;
}

std::size_t ScreenRegistry::size() const noexcept {
  std::size_t count = 0;
  for (const auto& screen : screens_) {
    if (screen.has_value()) {
      ++count;
    }
  }
  return count;
}

std::vector<ScreenVisit> run_main_screen_state_loop(
    ScreenRegistry& registry, ScreenState& state, const ScreenRunCallback& run) {
  std::vector<ScreenVisit> visits;
  while (true) {
    if (state.exit_screen_loop) {
      break;
    }
    const bool continuous = is_continuous_screen(state.requested);
    if (!continuous && state.requested == GameScreenId::kNone) {
      break;
    }
    ScreenLoop* loop = registry.find(state.requested);
    if (loop == nullptr) {
      break;
    }

    state.current = state.requested;
    state.requested = GameScreenId::kNone;
    visits.push_back(ScreenVisit{state.current, continuous});

    if (continuous) {
      ++loop->continuous_run_count;
    } else {
      ++loop->run_count;
    }

    if (run) {
      run(*loop, state);
    } else {
      state.requested = loop->next_request;
      if (loop->exit_requested) {
        state.exit_screen_loop = true;
      }
    }

    state.previous = state.current;
    state.current = GameScreenId::kNone;
  }
  return visits;
}

} // namespace srhd::ui::input
