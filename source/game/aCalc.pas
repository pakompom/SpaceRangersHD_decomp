unit aCalc;

interface

uses ThreadCalc;

var
  TurnCalculationPhase: TTurnCalculationPhase; // @addr 0x0081ADB0
// UI-facing turn calculation wrappers.
procedure WaitForTurnCalculationUI; // @addr 0x004C95F4
function IsTurnCalculationRunningUI: Boolean; // @addr 0x004C95FC
procedure CalculateGalaxyTurnAndWait; // @addr 0x004C9604
procedure QueueGalaxyTurnCalculation; // @addr 0x004C9610
procedure CalculatePlayerStarTurnAndWait; // @addr 0x004C9618
procedure QueuePlayerStarTurnCalculation; // @addr 0x004C9624
procedure QueuePlayerStarPreparation; // @addr 0x004C962C

implementation



{ @routine $4C95F4 WaitForTurnCalculationUI }
procedure WaitForTurnCalculationUI;
begin
  WaitForTurnCalculation;
end;
{ @end $4C95F4 }

{ @routine $4C95FC IsTurnCalculationRunningUI }
function IsTurnCalculationRunningUI: Boolean;
begin
  Result := IsTurnCalculationRunning;
end;
{ @end $4C95FC }

{ @routine $4C9604 CalculateGalaxyTurnAndWait }
procedure CalculateGalaxyTurnAndWait;
begin
  StartGalaxyTurnCalculation;
  WaitForTurnCalculation;
end;
{ @end $4C9604 }

{ @routine $4C9610 QueueGalaxyTurnCalculation }
procedure QueueGalaxyTurnCalculation;
begin
  StartGalaxyTurnCalculation;
end;
{ @end $4C9610 }

{ @routine $4C9618 CalculatePlayerStarTurnAndWait }
procedure CalculatePlayerStarTurnAndWait;
begin
  StartPlayerStarTurnCalculation;
  WaitForTurnCalculation;
end;
{ @end $4C9618 }

{ @routine $4C9624 QueuePlayerStarTurnCalculation }
procedure QueuePlayerStarTurnCalculation;
begin
  StartPlayerStarTurnCalculation;
end;
{ @end $4C9624 }

{ @routine $4C962C QueuePlayerStarPreparation }
procedure QueuePlayerStarPreparation;
begin
  StartPlayerStarPreparation;
end;
{ @end $4C962C }

end.
