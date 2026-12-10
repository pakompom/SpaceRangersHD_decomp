#pragma once

#include "srhd/game/simulation/types.hpp"
#include "srhd/game/space/position.hpp"

#include <cstdint>

namespace srhd::game::travel {

using simulation::ShipOrder;
using space::PointF;

// The per-ship state a turn step needs: the D39 order fields plus the geometry,
// speed, jump countdown and fuel the movement formulas read.  It is a POD so the
// turn loop can keep it beside a ship without the script-fun layer.
struct ShipTravelState {
  PointF position{};              // TShip.Position
  int speed = 0;                  // TShip.Speed
  ShipOrder order = ShipOrder::kNone;
  std::uint32_t order_data = 0;   // OrderStateData
  PointF order_destination{};     // OrderDestination
  bool in_hyperspace = false;     // TShip.InHyperspace
  bool docked = false;            // DockedTo <> nil
  bool on_planet = false;         // CurrentPlanet <> nil
  bool jump_committed = false;    // the departure costs have been paid
  int jump_days_remaining = 0;    // OrderStateData as a day countdown
  int current_star = -1;          // CurrentStar
  int jump_range = 0;             // GetJumpRange
  int fuel = 0;                   // GetFuelTanks.Fuel
};

// The already-resolved target of an order: its in-system point and, for a jump,
// the destination star.
struct TravelTarget {
  PointF point{};
  int star_index = -1;
};

struct TravelStepContext {
  double landing_radius = 0.0;  // kLand docks within this distance
};

// MovementSpeed (aShip.pas:162): Speed * 0.005 world units per node.
double movement_speed(int speed) noexcept;

// CalculateJumpTravelDays (aShip.pas:9904): Max(2, Round(distance * 0.1) + 1).
int calculate_jump_travel_days(int distance) noexcept;

// Min(GetJumpRange, Fuel): the farthest a jump can reach on the current fuel.
int fuel_limited_jump_range(int jump_range, int fuel) noexcept;

// EstimateOrderTravelTurns (aShip.pas:3362): Round(distance / (Speed+1)) + 1,
// measured to OrderDestination for a move/jump and to the target point for a
// land/follow.
int estimate_travel_turns(const ShipTravelState& ship,
                          const TravelTarget& target) noexcept;

// Advances one ship by one turn: a move/land/follow walks `speed` units toward
// its point, a jump pays its fuel and counts down, a takeoff clears in one turn.
// kJumpHole and kTeleport are not modelled here.
void advance_ship_order(ShipTravelState& ship, const TravelTarget& target,
                        const TravelStepContext& context);

} // namespace srhd::game::travel