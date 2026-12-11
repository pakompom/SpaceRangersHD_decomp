#pragma once

#include "srhd/game/arcade/journey.hpp"
#include "srhd/game/arcade/transition.hpp"
#include "srhd/game/arcade/world.hpp"

namespace srhd::game::arcade {

// High-level arcade flow: battle -> zoom out -> map travel -> zoom in -> battle.
class ArcadeSession {
 public:
  enum class Phase { kBattle, kZoomOut, kMapTravel, kZoomIn };

  explicit ArcadeSession(World& world);

  void set_journey(const ArcadeJourney& journey) { journey_ = &journey; }
  void set_current_space(int zone) noexcept { current_space_ = zone; }
  void set_respawn_seed(unsigned int seed) noexcept { respawn_seed_ = seed; }
  int current_space() const noexcept { return current_space_; }

  // Advances one tick of the current phase.
  void tick();

  Phase phase() const noexcept { return phase_; }
  double camera_distance() const noexcept { return camera_.distance; }
  ExitReason exit_reason() const noexcept { return exit_reason_; }
  // True on the tick the session returns to a fresh battle.
  bool battle_started() const noexcept { return battle_started_; }

 private:
  World* world_ = nullptr;
  CameraTransition camera_;
  const ArcadeJourney* journey_ = nullptr;
  int current_space_ = 0;
  unsigned int respawn_seed_ = 1;
  Phase phase_ = Phase::kBattle;
  ExitReason exit_reason_ = ExitReason::kNone;
  bool battle_started_ = false;
};

} // namespace srhd::game::arcade
