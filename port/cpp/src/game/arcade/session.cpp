#include "srhd/game/arcade/session.hpp"

namespace srhd::game::arcade {

namespace {
constexpr double kFarDistance = 21000.0;
constexpr double kNearDistance = 2300.0;
} // namespace

ArcadeSession::ArcadeSession(World& world) : world_(&world) {}

void ArcadeSession::tick() {
  battle_started_ = false;
  switch (phase_) {
    case Phase::kBattle:
      if (world_->phase() != ArcadePhase::kBattle) {
        exit_reason_ = world_->exit_reason();
        camera_.distance = kNearDistance;
        phase_ = Phase::kZoomOut;
      }
      break;
    case Phase::kZoomOut:
      if (camera_.zoom_out(kFarDistance)) {
        phase_ = Phase::kMapTravel;
      }
      break;
    case Phase::kMapTravel: {
      const int next = journey_ != nullptr ? journey_->next_space(current_space_) : -1;
      if (next >= 0) {
        current_space_ = next;
      }
      world_->respawn(respawn_seed_ + static_cast<unsigned int>(current_space_));
      phase_ = Phase::kZoomIn;
      break;
    }
    case Phase::kZoomIn:
      if (camera_.zoom_in(kNearDistance)) {
        phase_ = Phase::kBattle;
        battle_started_ = true;
      }
      break;
  }
}

} // namespace srhd::game::arcade
