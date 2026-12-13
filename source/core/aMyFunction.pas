unit aMyFunction;

interface

uses EC_Struct, Classes, Types;

const
  // Preserve the native angle approximations and random endpoint quantization.
  GamePi = 3.1415926;
  GameTwoPi = 6.2831852;
  RandomFloatResolution = 1000;

  // Complete markup tags. Keep these untyped so they remain string literals.
  // Dialogs remap the standard highlight and equipment colors for light panels.
  TextHighlightColorTag = '<color=255,240,100>';
  DialogHighlightColorTag = '<color=0,50,200>';
  EquipmentBonusColorTag = '<color=255,167,84>';
  DialogEquipmentBonusColorTag = '<color=240,100,30>';
  DialogGreenColorTag = '<color=0,130,0>';
  EndColorTag = '</color>';

  // Shared palette; the same colors serve several unrelated display roles.
  // Exact spelling matters to ReplaceAllWideString; padded RGB tags differ.
  RedColorTag = '<color=255,0,0>';
  GreenColorTag = '<color=0,255,0>';
  GrayColorTag = '<color=127,127,127>';
  YellowColorTag = '<color=255,255,0>';
  BlackColorTag = '<color=0,0,0>';
  MagentaColorTag = '<color=255,0,255>';
  CyanColorTag = '<color=0,255,255>';
  OrangeColorTag = '<color=255,166,0>';
  GoldColorTag = '<color=254,217,7>';
  AzureColorTag = '<color=0,128,255>';
  DarkGreenColorTag = '<color=45,105,45>';
  BrightBlueColorTag = '<color=0,71,234>';

  MicroModuleHighPriorityColorTag = '<color=17,139,255>';
  DefaultInfoNameColorTag = '<color=57,239,255>';
  DefaultInfoHullSeriesColorTag = '<color=82,166,255>';

type
  TPolarPoint = record // @size 0x10  Natural Double alignment is visible in TPlanet.PredictPosition locals.
    AngleDegrees: Double; // @offset 0x00  Clockwise from the negative Y axis.
    Radius: Double; // @offset 0x08
  end;

  TPolarRadiansPoint = record // @size $10 Natural Double alignment is visible in CoordX/CoordY result temporaries.
    AngleRadians: Double; // @offset $00
    Radius: Double; // @offset $08
  end;

var
  // Configured by GI_Main from StyleColor.InfoNameColor / InfoHullSeriesColor.
  InfoNameColorTag: WideString = DefaultInfoNameColorTag; // @addr $8130AC
  InfoHullSeriesColorTag: WideString = DefaultInfoHullSeriesColorTag; // @addr $8130B0

type
  TObjectList = class(TList) // @size 0x10
  public
    destructor Destroy; override; // @addr 0x00802404
    procedure FreeItems; // @addr 0x00802430 @note "Inherited Clear/Delete do not free objects."
  end;

const
  PolarDegreesToRadians: Single = 0.01745329238474369049; // @addr $8130B4
// Integer ranges include both endpoints and accept either endpoint order.
// Seeded helpers read the supplied seed; Next helpers advance it, except in chaotic mode.
function RandomIntRange(BoundA: Integer; BoundB: Integer): Integer; // @addr 0x0080246C @note "Accepts either endpoint order."
function SeededRandomIntRange(BoundA: Integer; BoundB: Integer; Seed: Cardinal): Integer; // @addr 0x00802494 @note "Chaotic mode ignores Seed."
function RandomUnitFloat: Single; // @addr 0x008024FC @note "One of 1000 discrete values from 0.001 through 1.0 inclusive."
function SeededRandomUnitFloat(Seed: Cardinal): Single; // @addr 0x0080252C @note "Chaotic mode ignores Seed."
function RandomFloatRange(BoundA: Double; BoundB: Double): Double; // @addr 0x00802560 @note "Endpoints are quantized as Trunc(bound*1000+1)/1000; results have 0.001 resolution."
function SeededRandomFloatRange(Seed: Cardinal; BoundA: Double; BoundB: Double): Double; // @addr 0x008025B8 @note "Uses RandomFloatRange's endpoint quantization; chaotic mode ignores Seed."
function StepRandomSeed(Seed: Cardinal): Cardinal; // @addr 0x00802614
function AdvanceRandomSeed(var Seed: Cardinal): Cardinal; // @addr 0x00802620
function NextRandomIntRange(BoundA: Integer; BoundB: Integer; var Seed: Cardinal): Integer; // @addr 0x00802668 @note "Chaotic mode leaves Seed unchanged."
function NextRandomFloatRange(BoundA: Double; BoundB: Double; var Seed: Cardinal): Double; // @addr 0x008026F8 @ida "double __userpurge $name@<st0>(unsigned int *Seed@<eax>, double BoundA@<^8>, double BoundB@<^0>);" @note "Uses RandomFloatRange's endpoint quantization; chaotic mode leaves Seed unchanged."
function NextRandomUnitFloat(var Seed: Cardinal): Double; // @addr 0x008027C4 @note "Normally in [0,1). Chaotic mode leaves Seed unchanged and instead yields 0.001..1.001."
function FractionalQuotient(Numerator: Integer; Denominator: Integer): Double; // @addr $802850
function RoundAndTruncateToFives(Value: Double): Integer; // @addr $802884
function RoundAndTruncateToTens(Value: Double): Integer; // @addr 0x008028A0 @note "Round(Value), then signed integer division by ten and multiplication by ten."
function RoundAndTruncateToHundreds(Value: Double): Integer; // @addr $8028C0
function PointFromRadiusAngle(Radius: Single; Angle: Single): TPointF; // @addr $8028DC @ida "void __userpurge $name(TPointF *Result@<eax>, float Radius@<^4>, float Angle@<^0>);" @note "Angle is in radians, measured from the positive X axis."
function OffsetPointByRadiusAngle(Origin: TPointF; Radius: Single; Angle: Single): TPointF; // @addr $8028FC @ida "void __userpurge $name(TPointF *Origin@<eax>, TPointF *Result@<edx>, float Radius@<^4>, float Angle@<^0>);"
function RotateAndTranslatePoint(Point: TPointF; Translation: TPointF; Angle: Single): TPointF; // @addr $802934 @ida "void __userpurge $name(TPointF *Point@<eax>, TPointF *Translation@<edx>, TPointF *Result@<ecx>, float Angle@<^0>);"
function PolarToPoint(Polar: TPolarPoint): TPointF; // @addr 0x00802988 @note "Copies the 16-byte input; X = sin(angle)*radius, Y = -cos(angle)*radius."
function IntegerPointToPolar(Point: TPoint): TPolarRadiansPoint; // @addr $8029C0 @note "Angle is ArcTan2(X,Y), measured from positive Y; squared radius uses signed 32-bit integer arithmetic."
function HeadingDegreesToByte(Angle: Double): Byte; // @addr $802A20
function ByteToHeadingDegrees(Angle: Byte): Double; // @addr $802A44
function RadiansToHeadingDegrees(Angle: Double): Double; // @addr 0x00802A68 @note "Adds 360 only once for negative angles; does not fully normalize arbitrary inputs."
function HeadingDegreesToRadians(Angle: Double): Double; // @addr 0x00802AB4 @note "Subtracts 360 only once for angles above 180; does not fully normalize arbitrary inputs."
function PointBearingDegrees(PointA: TPointF; PointB: TPointF): Double; // @addr 0x00802B00 @note "Bearing from A to B: zero points upward and angles increase clockwise in screen coordinates."
function HeadingDifferenceDegrees(FromHeading: Double; ToHeading: Double): Double; // @addr 0x00802B54 @note "Signed shortest turn from FromHeading to ToHeading; requires headings normalized to [0,360)."
function WrapHeadingDegrees(Angle: Single): Single; // @addr 0x00802BC4 @note "Repeatedly adds or subtracts 360 to reach [0,360); requires a finite value small enough for Single-precision steps to change it."
function WrapSignedHeadingDegrees(Angle: Single): Single; // @addr $802C1C @note "Normalizes finite angles to [-180,180)."
function HeadingWithinArc(ArcStart: Single; Heading: Single; ArcEnd: Single): Boolean; // @addr $802C78
function PushPointOutsideCircleBand(Point: TPointF; Radius: Single; Margin: Single): TPointF; // @addr $802D80 @ida "void __userpurge $name(TPointF *Point@<eax>, TPointF *Result@<edx>, float Radius@<^4>, float Margin@<^0>);" @note "Within Margin of Radius, scales Point to Radius+Margin; otherwise returns Point."
function RotatePointQuarterTurn(Center: TPointF; Point: TPointF): TPointF; // @addr $802DFC
function IntersectLines(A1: TPointF; A2: TPointF; B1: TPointF; B2: TPointF; out Intersection: TPointF): Boolean; // @addr $802E34
function SegmentIntersectsRectEdges(StartPoint: TPointF; EndPoint: TPointF; TopLeft: TPointF; BottomRight: TPointF; out Intersection: TPointF): Boolean; // @addr $802F14 @note "Tests top, bottom, left, then right; returns the first edge hit, not the nearest. Corners must be ordered."
function SegmentIntersectsCircle(StartPoint: TPointF; EndPoint: TPointF; Center: TPointF; Radius: Single): Boolean; // @addr $8031C4 @note "Accepts a start inside the circle; rejects tangencies."
function SegmentCrossesOriginCircle(StartPoint: TPointF; EndPoint: TPointF; Radius: Single): Boolean; // @addr $803398 @note "Requires both endpoints outside and segment length at least the start's distance from the origin."
function RayIntersectsOriginCircle(StartPoint: TPointF; ThroughPoint: TPointF; out Intersection: TPointF; Radius: Single): Boolean; // @addr 0x00803488 @note "Normalizes the ray direction, rejects tangencies, and returns whether the selected intersection is ahead of StartPoint. No segment-length bound."
function CalculateTangentArcOffset(StartPoint: TPointF; EndPoint: TPointF; Heading: Double; Angle: Double): Double; // @addr $8035F8 @note "Returns sin(Angle) times the radius of the circle through the endpoints tangent to Heading at StartPoint; angles are degrees."
procedure CircleTangentPoints(Point: TPointF; Radius: Single; out LeftPoint: TPointF; out RightPoint: TPointF); // @addr $80372C @ida "void __userpurge $name(TPointF *Point@<eax>, TPointF *LeftPoint@<edx>, TPointF *RightPoint@<ecx>, float Radius@<^0>);"
function PointBehindHeading(Origin: TPointF; Heading: Double; Distance: Double; Seed: Cardinal): TPointF; // @addr $803804 @ida "void __userpurge $name(TPointF *Origin@<eax>, unsigned int Seed@<edx>, TPointF *Result@<ecx>, double Heading@<^8>, double Distance@<^0>);" @note "Seed selects a heading offset in [90,269] degrees without advancing."
function PointDistanceSquared(PointA: TPointF; PointB: TPointF): Single; // @addr 0x00803894
function PointDistance(PointA: TPointF; PointB: TPointF): Double; // @addr 0x008038E4
function IntegerPointDistancePlusOne(PointA: TPoint; PointB: TPoint): Integer; // @addr $803940
function RemapClamped(Value: Double; InMin: Double; InMax: Double; OutMin: Double; OutMax: Double): Double; // @addr 0x0080399C
function MakeFloatPoint(X: Integer; Y: Integer): TPointF; // @addr $8039FC
// Original unit ownership of this formatting family (aMyFunction/MessageText) is unresolved.
// ColorTag is a complete opening tag; empty disables coloring. Replacements are
// case-sensitive and append </color> even when the replacement text is empty.
procedure ReplaceTextToken(var Text: WideString; Token: WideString; Replacement: WideString; ColorTag: WideString); // @addr 0x00803A14
function ReplaceColoredToken(Text: WideString; Token: WideString; Replacement: WideString; ColorTag: WideString): WideString; // @addr 0x00803AD8
function FormatText1(Text: WideString; ColorTag: WideString; Token: WideString; Replacement: WideString): WideString; // @addr 0x00803B94
// Multiple replacements run in order, including matches in text inserted earlier.
function FormatText2(Text: WideString; ColorTag: WideString; Token1: WideString; Replacement1: WideString; Token2: WideString; Replacement2: WideString): WideString; // @addr 0x00803C50
function FormatText3(Text: WideString; ColorTag: WideString; Token1: WideString; Replacement1: WideString; Token2: WideString; Replacement2: WideString; Token3: WideString; Replacement3: WideString): WideString; // @addr 0x00803D54
function WrapTextInColor(Text: WideString; ColorTag: WideString): WideString; // @addr 0x00803E94 @note "Returns Text unchanged when either argument is empty."
function NormalizeTextHighlightColors(Text: WideString): WideString; // @addr $803F3C
function IncrementWrapped(var Value: Integer; Minimum: Integer; Maximum: Integer): Integer; // @addr 0x00804124 @note "Increments Value, or resets it to Minimum when Value + 1 exceeds Maximum; returns the updated value."
function DecrementWrappedValue(Value: Integer; Minimum: Integer; Maximum: Integer): Integer; // @addr $804138 Returns a decremented value, wrapping below Minimum to Maximum. Value is passed by value.

implementation

// @unit-initialization $8079F4
// @unit-finalization $804148

uses EC_Str, aGalaxy, Math;

{ @routine $802404 TObjectList_Destroy }
destructor TObjectList.Destroy;
begin
  FreeItems;
  inherited Destroy;
end;
{ @end $802404 }

{ @routine $802430 TObjectList_FreeItems }
procedure TObjectList.FreeItems;
var
  i: Integer;
  Item: TObject;
begin
  for i := Count - 1 downto 0 do
  begin
    if List^[i] = nil then Continue;
    Item := List^[i];
    Delete(i);
    Item.Free;
  end;
  Clear;
end;
{ @end $802430 }

{ @routine $80246C RandomIntRange }
function RandomIntRange(BoundA, BoundB: Integer): Integer;
begin
  if BoundA <= BoundB then Result := Random(BoundB - BoundA + 1) + BoundA
  else Result := Random(BoundA - BoundB + 1) + BoundB;
end;
{ @end $80246C }

{ @routine $802494 SeededRandomIntRange }
function SeededRandomIntRange(BoundA, BoundB: Integer; Seed: Cardinal): Integer;
begin
  if (Galaxy <> nil) and Galaxy.IsChaoticRandomEnabled then
  begin
    if BoundA <= BoundB then Result := Random(BoundB - BoundA + 1) + BoundA
    else Result := Random(BoundA - BoundB + 1) + BoundB;
  end
  else if BoundA < BoundB then Result := Seed mod Cardinal(BoundB - BoundA + 1) + BoundA
  else Result := Seed mod Cardinal(BoundA - BoundB + 1) + BoundB;
end;
{ @end $802494 }

{ @routine $8024FC RandomUnitFloat }
function RandomUnitFloat: Single;
begin
  Result := RandomIntRange(1, RandomFloatResolution) / RandomFloatResolution;
end;
{ @end $8024FC }

{ @routine $80252C SeededRandomUnitFloat }
function SeededRandomUnitFloat(Seed: Cardinal): Single;
begin
  Result := SeededRandomIntRange(1, RandomFloatResolution, Seed) / RandomFloatResolution;
end;
{ @end $80252C }

{ @routine $802560 RandomFloatRange }
function RandomFloatRange(BoundA, BoundB: Double): Double;
begin
  Result := RandomIntRange(Trunc(BoundA * RandomFloatResolution + 1), Trunc(BoundB * RandomFloatResolution + 1)) / RandomFloatResolution;
end;
{ @end $802560 }

{ @routine $8025B8 SeededRandomFloatRange }
function SeededRandomFloatRange(Seed: Cardinal; BoundA, BoundB: Double): Double;
begin
  Result := SeededRandomIntRange(Trunc(BoundA * RandomFloatResolution + 1), Trunc(BoundB * RandomFloatResolution + 1), Seed) / RandomFloatResolution;
end;
{ @end $8025B8 }

{ @routine $802614 StepRandomSeed }
function StepRandomSeed(Seed: Cardinal): Cardinal;
begin
  Result := Seed * 7981 + 567;
end;
{ @end $802614 }

procedure AdvanceIntegerRandomSeed(var Seed: Cardinal); inline;
var OldSeed: Cardinal;
begin
  OldSeed := Seed;
  Seed := Seed * 7981 + 567 + Seed div 7981;
  if Seed = OldSeed then Seed := Seed * 7281 + 517 + Seed div 7181;
end;

{ @routine $802620 AdvanceRandomSeed }
function AdvanceRandomSeed(var Seed: Cardinal): Cardinal;
begin
  AdvanceIntegerRandomSeed(Seed);
  Result := Seed;
end;
{ @end $802620 }

{ @routine $802668 NextRandomIntRange }
function NextRandomIntRange(BoundA, BoundB: Integer; var Seed: Cardinal): Integer;
begin
  if (Galaxy <> nil) and Galaxy.IsChaoticRandomEnabled then
    Result := RandomIntRange(BoundA, BoundB)
  else
  begin
    AdvanceIntegerRandomSeed(Seed);
    if BoundA < BoundB then Result := Seed mod Cardinal(BoundB - BoundA + 1) + BoundA
    else Result := Seed mod Cardinal(BoundA - BoundB + 1) + BoundB;
  end;
end;
{ @end $802668 }

{ @routine $8026F8 NextRandomFloatRange }
function NextRandomFloatRange(BoundA, BoundB: Double; var Seed: Cardinal): Double;
var OldSeed: Cardinal;
begin
  if (Galaxy <> nil) and Galaxy.IsChaoticRandomEnabled then
    Result := RandomFloatRange(BoundA, BoundB)
  else
  begin
    OldSeed := Seed;
    Seed := Seed * 7981 + 567 + Seed div 7931;
    if Seed = OldSeed then Seed := Seed * 6281 + 317 + Seed div 7311;
    Result := SeededRandomIntRange(Trunc(BoundA * RandomFloatResolution + 1), Trunc(BoundB * RandomFloatResolution + 1), Seed) / RandomFloatResolution;
  end;
end;
{ @end $8026F8 }

{ @routine $8027C4 NextRandomUnitFloat }
function NextRandomUnitFloat(var Seed: Cardinal): Double;
var OldSeed: Cardinal;
begin
  if (Galaxy <> nil) and Galaxy.IsChaoticRandomEnabled then
    Result := RandomFloatRange(0, 1)
  else
  begin
    OldSeed := Seed;
    Seed := Seed * 7981 + 5671;
    if Seed = OldSeed then Seed := Seed * 5331 + 3417;
    Result := Frac(Seed / 10011001);
  end;
end;
{ @end $8027C4 }

{ @routine $802850 FractionalQuotient }
function FractionalQuotient(Numerator, Denominator: Integer): Double;
begin
  Result := Frac(Numerator / Denominator);
end;
{ @end $802850 }

{ @routine $802884 RoundAndTruncateToFives }
function RoundAndTruncateToFives(Value: Double): Integer;
begin
  Result := (Round(Value) div 5) * 5;
end;
{ @end $802884 }

{ @routine $8028A0 RoundAndTruncateToTens }
function RoundAndTruncateToTens(Value: Double): Integer;
begin
  Result := (Round(Value) div 10) * 10;
end;
{ @end $8028A0 }

{ @routine $8028C0 RoundAndTruncateToHundreds }
function RoundAndTruncateToHundreds(Value: Double): Integer;
begin
  Result := (Round(Value) div 100) * 100;
end;
{ @end $8028C0 }

{ @routine $8028DC PointFromRadiusAngle }
function PointFromRadiusAngle(Radius, Angle: Single): TPointF;
begin
  asm
  fld Angle
  fsincos
  mov eax, Result
  fld Radius
  fmul st(1), st(0)
  fmulp st(2), st(0)
  fstp [eax].TPointF.X
  fstp [eax].TPointF.Y
  end;
end;
{ @end $8028DC }

{ @routine $8028FC OffsetPointByRadiusAngle }
function OffsetPointByRadiusAngle(Origin: TPointF; Radius, Angle: Single): TPointF;
begin
  asm
  fld Angle
  fsincos
  mov eax, Result
  fld Radius
  fmul st(1), st(0)
  fmulp st(2), st(0)
  fld Origin.X
  faddp st(1), st(0)
  fstp [eax].TPointF.X
  fld Origin.Y
  faddp st(1), st(0)
  fstp [eax].TPointF.Y
  end;
end;
{ @end $8028FC }

{ @routine $802934 RotateAndTranslatePoint }
function RotateAndTranslatePoint(Point, Translation: TPointF; Angle: Single): TPointF;
begin
  asm
  fld Angle
  fsincos
  fxch st(1)
  mov eax, Result
  fld Point.X
  fmul st(0), st(2)
  fld Point.Y
  fmul st(0), st(2)
  fchs
  faddp st(1), st(0)
  fld Translation.X
  faddp st(1), st(0)
  fstp [eax].TPointF.X
  fld Point.Y
  fmulp st(2), st(0)
  fld Point.X
  fmulp st(1), st(0)
  faddp st(1), st(0)
  fld Translation.Y
  faddp st(1), st(0)
  fstp [eax].TPointF.Y
  end;
end;
{ @end $802934 }

{ @routine $802988 PolarToPoint }
function PolarToPoint(Polar: TPolarPoint): TPointF;
begin
  asm
  fld Polar.AngleDegrees
  fld PolarDegreesToRadians
  fmulp st(1), st(0)
  fsincos
  mov eax, Result
  fld Polar.Radius
  fmul st(1), st(0)
  fmulp st(2), st(0)
  fchs
  fstp [eax].TPointF.Y
  fstp [eax].TPointF.X
  end;
end;
{ @end $802988 }

{ @routine $8029C0 IntegerPointToPolar }
function IntegerPointToPolar(Point: TPoint): TPolarRadiansPoint;
begin
  Result.Radius := Sqrt(Point.X * Point.X + Point.Y * Point.Y);
  Result.AngleRadians := ArcTan2(Point.X, Point.Y);
end;
{ @end $8029C0 }

{ @routine $802A20 HeadingDegreesToByte }
function HeadingDegreesToByte(Angle: Double): Byte;
begin
  Result := Round(Angle * 256 / 360);
end;
{ @end $802A20 }

{ @routine $802A44 ByteToHeadingDegrees }
function ByteToHeadingDegrees(Angle: Byte): Double;
begin
  Result := Angle * (360 / 256);
end;
{ @end $802A44 }

{ @routine $802A68 RadiansToHeadingDegrees }
function RadiansToHeadingDegrees(Angle: Double): Double;
begin
  Result := Angle * (180 / GamePi);
  if Result < 0 then Result := 360 + Result;
end;
{ @end $802A68 }

{ @routine $802AB4 HeadingDegreesToRadians }
function HeadingDegreesToRadians(Angle: Double): Double;
begin
  if Angle > 180 then Angle := Angle - 360;
  Result := Angle * (GamePi / 180);
end;
{ @end $802AB4 }

{ @routine $802B00 PointBearingDegrees }
function PointBearingDegrees(PointA, PointB: TPointF): Double;
begin
  Result := RadiansToHeadingDegrees(ArcTan2(PointB.X - PointA.X, -(PointB.Y - PointA.Y)));
end;
{ @end $802B00 }

{ @routine $802B54 HeadingDifferenceDegrees }
function HeadingDifferenceDegrees(FromHeading, ToHeading: Double): Double;
begin
  Result := ToHeading - FromHeading;
  if FromHeading < 180 then
  begin
    if Result > 180 then Result := Result - 360;
  end
  else if Result < -180 then Result := 360 + Result;
end;
{ @end $802B54 }

{ @routine $802BC4 WrapHeadingDegrees }
function WrapHeadingDegrees(Angle: Single): Single;
begin
  while Angle >= 360 do Angle := Angle - 360;
  while Angle < 0 do Angle := 360 + Angle;
  Result := Angle;
end;
{ @end $802BC4 }

{ @routine $802C1C WrapSignedHeadingDegrees }
function WrapSignedHeadingDegrees(Angle: Single): Single;
begin
  while Angle >= 180 do Angle := Angle - 360;
  while Angle < -180 do Angle := 360 + Angle;
  Result := Angle;
end;
{ @end $802C1C }

{ @routine $802C78 HeadingWithinArc }
function HeadingWithinArc(ArcStart, Heading, ArcEnd: Single): Boolean;
var A, B: Single;
begin
  A := HeadingDifferenceDegrees(ArcStart, Heading);
  B := HeadingDifferenceDegrees(ArcStart, ArcEnd);
  if ((A < 0) and (B > 0)) or ((A > 0) and (B < 0)) then
  begin
    Result := False;
    Exit;
  end;
  A := HeadingDifferenceDegrees(ArcEnd, Heading);
  B := HeadingDifferenceDegrees(ArcEnd, ArcStart);
  if ((A < 0) and (B > 0)) or ((A > 0) and (B < 0)) then
  begin
    Result := False;
    Exit;
  end;
  Result := True;
end;
{ @end $802C78 }

{ @routine $802D80 PushPointOutsideCircleBand }
function PushPointOutsideCircleBand(Point: TPointF; Radius, Margin: Single): TPointF;
var Distance: Single;
begin
  Distance := Sqrt(Point.X * Point.X + Point.Y * Point.Y);
  if Abs(Radius - Distance) <= Margin then
  begin
    Result.X := (Point.X / Distance) * (Radius + Margin);
    Result.Y := (Point.Y / Distance) * (Radius + Margin);
  end
  else Result := Point;
end;
{ @end $802D80 }

{ @routine $802DFC RotatePointQuarterTurn }
function RotatePointQuarterTurn(Center, Point: TPointF): TPointF;
begin
  Result.X := Center.X - (Point.Y - Center.Y);
  Result.Y := Point.X - Center.X + Center.Y;
end;
{ @end $802DFC }

{ @routine $802E34 IntersectLines }
function IntersectLines(A1, A2, B1, B2: TPointF; out Intersection: TPointF): Boolean;
var AX, AY, BX, BY, Divisor: Double;
begin
  AX := A2.X - A1.X;
  AY := A2.Y - A1.Y;
  BX := B2.X - B1.X;
  BY := B2.Y - B1.Y;
  Divisor := AY * BX - BY * AX;
  if Divisor = 0 then
  begin
    Result := False;
    Exit;
  end;
  Intersection.X := ((B1.Y - A1.Y) * AX * BX + AY * BX * A1.X - BY * AX * B1.X) / Divisor;
  if AX <> 0 then Intersection.Y := (Intersection.X - A1.X) * AY / AX + A1.Y
  else Intersection.Y := (Intersection.X - B1.X) * BY / BX + B1.Y;
  Result := True;
end;
{ @end $802E34 }

{ @routine $802F14 SegmentIntersectsRectEdges }
function SegmentIntersectsRectEdges(StartPoint, EndPoint, TopLeft, BottomRight: TPointF; out Intersection: TPointF): Boolean;
var A, B: TPointF;
begin
  A.X := TopLeft.X;
  A.Y := TopLeft.Y;
  B.X := BottomRight.X;
  B.Y := TopLeft.Y;
  if IntersectLines(StartPoint, EndPoint, A, B, Intersection) then
    if (Intersection.X >= A.X) and (Intersection.X <= B.X) and
      (Intersection.Y >= Min(StartPoint.Y, EndPoint.Y)) and
      (Intersection.Y <= Max(StartPoint.Y, EndPoint.Y)) then
    begin
      Result := True;
      Exit;
    end;
  A.X := TopLeft.X;
  A.Y := BottomRight.Y;
  B.X := BottomRight.X;
  B.Y := BottomRight.Y;
  if IntersectLines(StartPoint, EndPoint, A, B, Intersection) then
    if (Intersection.X >= A.X) and (Intersection.X <= B.X) and
      (Intersection.Y >= Min(StartPoint.Y, EndPoint.Y)) and
      (Intersection.Y <= Max(StartPoint.Y, EndPoint.Y)) then
    begin
      Result := True;
      Exit;
    end;
  A.X := TopLeft.X;
  A.Y := TopLeft.Y;
  B.X := TopLeft.X;
  B.Y := BottomRight.Y;
  if IntersectLines(StartPoint, EndPoint, A, B, Intersection) then
    if (Intersection.Y >= A.Y) and (Intersection.Y <= B.Y) and
      (Intersection.X >= Min(StartPoint.X, EndPoint.X)) and
      (Intersection.X <= Max(StartPoint.X, EndPoint.X)) then
    begin
      Result := True;
      Exit;
    end;
  A.X := BottomRight.X;
  A.Y := TopLeft.Y;
  B.X := BottomRight.X;
  B.Y := BottomRight.Y;
  if IntersectLines(StartPoint, EndPoint, A, B, Intersection) then
    if (Intersection.Y >= A.Y) and (Intersection.Y <= B.Y) and
      (Intersection.X >= Min(StartPoint.X, EndPoint.X)) and
      (Intersection.X <= Max(StartPoint.X, EndPoint.X)) then
    begin
      Result := True;
      Exit;
    end;
  Result := False;
end;
{ @end $802F14 }

{ @routine $8031C4 SegmentIntersectsCircle }
function SegmentIntersectsCircle(StartPoint, EndPoint, Center: TPointF; Radius: Single): Boolean;
var DX, DY, T1, T2, CX, CY, Projection, Discriminant, CenterDistanceSquared, SegmentLength: Single;
begin
  if Sqr(StartPoint.X - Center.X) + Sqr(StartPoint.Y - Center.Y) < Radius * Radius then
  begin
    Result := True;
    Exit;
  end;
  DX := EndPoint.X - StartPoint.X;
  DY := EndPoint.Y - StartPoint.Y;
  T1 := Sqrt(DX * DX + DY * DY);
  if T1 = 0 then
  begin
    Result := False;
    Exit;
  end;
  T1 := 1 / T1;
  DX := DX * T1;
  DY := DY * T1;
  CX := Center.X - StartPoint.X;
  CY := Center.Y - StartPoint.Y;
  CenterDistanceSquared := CX * CX + CY * CY;
  Projection := CX * DX + CY * DY;
  Discriminant := Sqr(Radius) - CenterDistanceSquared + Projection * Projection;
  if Discriminant <= 0 then
  begin
    Result := False;
    Exit;
  end;
  Discriminant := Sqrt(Discriminant);
  if Projection < Discriminant then
  begin
    T1 := Projection + Discriminant;
    T2 := Projection - Discriminant;
  end
  else
  begin
    T1 := Projection - Discriminant;
    T2 := Projection + Discriminant;
  end;
  SegmentLength := Sqrt(Sqr(StartPoint.X - EndPoint.X) + Sqr(StartPoint.Y - EndPoint.Y));
  Result := ((T1 >= 0) and (T1 <= SegmentLength)) or ((T2 >= 0) and (T2 <= SegmentLength));
end;
{ @end $8031C4 }

{ @routine $803398 SegmentCrossesOriginCircle }
function SegmentCrossesOriginCircle(StartPoint, EndPoint: TPointF; Radius: Single): Boolean;
var Delta: TPointF;
  StartDistanceSquared, Projection, LengthSquared, RadiusSquared: Single;
begin
  Result := False;
  RadiusSquared := Radius * Radius;
  StartDistanceSquared := StartPoint.X * StartPoint.X + StartPoint.Y * StartPoint.Y;
  if StartDistanceSquared < RadiusSquared then Exit;
  if EndPoint.X * EndPoint.X + EndPoint.Y * EndPoint.Y < RadiusSquared then Exit;
  Delta.X := EndPoint.X - StartPoint.X;
  Delta.Y := EndPoint.Y - StartPoint.Y;
  LengthSquared := Delta.X * Delta.X + Delta.Y * Delta.Y;
  if LengthSquared < StartDistanceSquared then Exit;
  Projection := (-StartPoint.X * Delta.X - StartPoint.Y * Delta.Y) / Sqrt(LengthSquared);
  if Projection < 0 then Result := False
  else Result := StartDistanceSquared - Projection * Projection < Radius * Radius;
end;
{ @end $803398 }

{ @routine $803488 RayIntersectsOriginCircle }
function RayIntersectsOriginCircle(StartPoint, ThroughPoint: TPointF; out Intersection: TPointF; Radius: Single): Boolean;
var DX, DY, T1, T2, CX, CY, Projection, Discriminant, CenterDistanceSquared: Single;
begin
  DX := ThroughPoint.X - StartPoint.X;
  DY := ThroughPoint.Y - StartPoint.Y;
  T1 := 1 / Sqrt(DX * DX + DY * DY);
  DX := DX * T1;
  DY := DY * T1;
  CX := -StartPoint.X;
  CY := -StartPoint.Y;
  CenterDistanceSquared := CX * CX + CY * CY;
  Projection := CX * DX + CY * DY;
  Discriminant := Sqr(Radius) - CenterDistanceSquared + Projection * Projection;
  if Discriminant <= 0 then
  begin
    Result := False;
    Exit;
  end;
  Discriminant := Sqrt(Discriminant);
  if Projection < Discriminant then
  begin
    T1 := Projection + Discriminant;
    T2 := Projection - Discriminant;
  end
  else
  begin
    T1 := Projection - Discriminant;
    T2 := Projection + Discriminant;
  end;
  if Abs(T1) < 0.001 then T1 := T2;
  Intersection.X := DX * T1 + StartPoint.X;
  Intersection.Y := DY * T1 + StartPoint.Y;
  Result := T1 > 0.001;
end;
{ @end $803488 }

{ @routine $8035F8 CalculateTangentArcOffset }
function CalculateTangentArcOffset(StartPoint, EndPoint: TPointF; Heading, Angle: Double): Double;
var
  Center, Normal, Midpoint: TPointF;
  Radians, Radius, CentralAngle: Double;
begin
  Radians := HeadingDegreesToRadians(Heading);
  Normal.X := Sin(Radians) * 100 + StartPoint.X;
  Normal.Y := StartPoint.Y - Cos(Radians) * 100;
  Normal := RotatePointQuarterTurn(StartPoint, Normal);
  Midpoint.X := (StartPoint.X + EndPoint.X) / 2;
  Midpoint.Y := (StartPoint.Y + EndPoint.Y) / 2;
  if not IntersectLines(StartPoint, Normal, Midpoint, RotatePointQuarterTurn(Midpoint, StartPoint), Center) then
  begin
    Result := 0;
    Exit;
  end;
  Radius := PointDistance(StartPoint, Center);
  CentralAngle := 180 - (90 - Angle) * 2;
  Result := Sin(HeadingDegreesToRadians(CentralAngle / 2)) * Radius;
end;
{ @end $8035F8 }

{ @routine $80372C CircleTangentPoints }
procedure CircleTangentPoints(Point: TPointF; Radius: Single; out LeftPoint, RightPoint: TPointF);
var Angle, Spread, Distance: Single;
begin
  Distance := Sqrt(Point.X * Point.X + Point.Y * Point.Y);
  Spread := ArcCos(Radius / Distance);
  Angle := ArcTan2(Point.X, -Point.Y);
  LeftPoint.X := Sin(Angle + Spread) * Radius;
  LeftPoint.Y := -Cos(Angle + Spread) * Radius;
  RightPoint.X := Sin(Angle - Spread) * Radius;
  RightPoint.Y := -Cos(Angle - Spread) * Radius;
end;
{ @end $80372C }

{ @routine $803804 PointBehindHeading }
function PointBehindHeading(Origin: TPointF; Heading, Distance: Double; Seed: Cardinal): TPointF;
begin
  Heading := HeadingDegreesToRadians(WrapHeadingDegrees(Heading + 180 + (Integer(Seed mod 180) - 90)));
  Result.X := Sin(Heading) * Distance + Origin.X;
  Result.Y := Origin.Y - Cos(Heading) * Distance;
end;
{ @end $803804 }

{ @routine $803894 PointDistanceSquared }
function PointDistanceSquared(PointA, PointB: TPointF): Single;
var X, Y: Single;
begin
  X := PointA.X - PointB.X;
  Y := PointA.Y - PointB.Y;
  Result := X * X + Y * Y;
end;
{ @end $803894 }

{ @routine $8038E4 PointDistance }
function PointDistance(PointA, PointB: TPointF): Double;
var X, Y: Single;
begin
  X := PointA.X - PointB.X;
  Y := PointA.Y - PointB.Y;
  Result := Sqrt(X * X + Y * Y);
end;
{ @end $8038E4 }

{ @routine $803940 IntegerPointDistancePlusOne }
function IntegerPointDistancePlusOne(PointA, PointB: TPoint): Integer;
var X, Y: Integer;
begin
  X := PointA.X - PointB.X;
  Y := PointA.Y - PointB.Y;
  Result := Trunc(Sqrt(X * X + Y * Y) + 1);
end;
{ @end $803940 }

{ @routine $80399C RemapClamped }
function RemapClamped(Value: Double; InMin: Double; InMax: Double; OutMin: Double; OutMax: Double): Double;
begin
  if not (Value > InMin) then
  begin
    Result := OutMin;
    Exit;
  end;
  if not (Value < InMax) then
  begin
    Result := OutMax;
    Exit;
  end;
  Result := (Value - InMin) / (InMax - InMin) * (OutMax - OutMin) + OutMin;
end;
{ @end $80399C }

{ @routine $8039FC MakeFloatPoint }
function MakeFloatPoint(X, Y: Integer): TPointF;
begin
  Result.X := X;
  Result.Y := Y;
end;
{ @end $8039FC }

{ @routine $803A14 ReplaceTextToken }
procedure ReplaceTextToken(var Text: WideString; Token, Replacement, ColorTag: WideString);
begin
  if ColorTag <> '' then Replacement := ColorTag + Replacement + EndColorTag;
  Text := ReplaceAllWideString(Text, Token, Replacement);
end;
{ @end $803A14 }

{ @routine $803AD8 ReplaceColoredToken }
function ReplaceColoredToken(Text, Token, Replacement, ColorTag: WideString): WideString;
begin
  if ColorTag <> '' then Replacement := ColorTag + Replacement + EndColorTag;
  Result := ReplaceAllWideString(Text, Token, Replacement);
end;
{ @end $803AD8 }

{ @routine $803B94 FormatText1 }
function FormatText1(Text, ColorTag, Token, Replacement: WideString): WideString;
begin
  if ColorTag <> '' then Replacement := ColorTag + Replacement + EndColorTag;
  Result := ReplaceAllWideString(Text, Token, Replacement);
end;
{ @end $803B94 }

{ @routine $803C50 FormatText2 }
function FormatText2(Text, ColorTag, Token1, Replacement1, Token2, Replacement2: WideString): WideString;
begin
  if ColorTag <> '' then
  begin
    Replacement1 := ColorTag + Replacement1 + EndColorTag;
    Replacement2 := ColorTag + Replacement2 + EndColorTag;
  end;
  Result := ReplaceAllWideString(ReplaceAllWideString(Text, Token1, Replacement1), Token2, Replacement2);
end;
{ @end $803C50 }

{ @routine $803D54 FormatText3 }
function FormatText3(Text, ColorTag, Token1, Replacement1, Token2, Replacement2, Token3, Replacement3: WideString): WideString;
begin
  if ColorTag <> '' then
  begin
    Replacement1 := ColorTag + Replacement1 + EndColorTag;
    Replacement2 := ColorTag + Replacement2 + EndColorTag;
    Replacement3 := ColorTag + Replacement3 + EndColorTag;
  end;
  Result := ReplaceAllWideString(ReplaceAllWideString(ReplaceAllWideString(Text, Token1, Replacement1), Token2, Replacement2), Token3, Replacement3);
end;
{ @end $803D54 }

{ @routine $803E94 WrapTextInColor }
function WrapTextInColor(Text, ColorTag: WideString): WideString;
begin
  if (ColorTag <> '') and (Text <> '') then Result := ColorTag + Text + EndColorTag
  else Result := Text;
end;
{ @end $803E94 }

{ @routine $803F3C NormalizeTextHighlightColors }
function NormalizeTextHighlightColors(Text: WideString): WideString;
begin
  Result := FormatText1(Text, '', MicroModuleHighPriorityColorTag, TextHighlightColorTag);
  Result := FormatText1(Result, '', GrayColorTag, TextHighlightColorTag);
  Result := FormatText1(Result, '', '<color=191,185,128>', TextHighlightColorTag);
  Result := FormatText1(Result, '', InfoNameColorTag, TextHighlightColorTag);
  Result := FormatText1(Result, '', '<color=39,172,177>', TextHighlightColorTag);
  Result := FormatText1(Result, '', InfoHullSeriesColorTag, TextHighlightColorTag);
end;
{ @end $803F3C }

{ @routine $804124 IncrementWrapped }
function IncrementWrapped(var Value: Integer; Minimum, Maximum: Integer): Integer;
begin
  if Value + 1 > Maximum then Value := Minimum
  else Inc(Value);
  Result := Value;
end;
{ @end $804124 }

{ @routine $804138 DecrementWrappedValue }
function DecrementWrappedValue(Value, Minimum, Maximum: Integer): Integer;
begin
  if Value - 1 < Minimum then Value := Maximum
  else Dec(Value);
  Result := Value;
end;
{ @end $804138 }

end.
