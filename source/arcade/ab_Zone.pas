unit ab_Zone;
// Original source-unit boundary is unresolved.

interface

uses Classes, EC_Buf, EC_Struct, GI_PolyLine, GI_Tail, ab_Global, ab_WorldImage, ab_WorldLine;

type
  PabZone = ^TabZone;
  PabZoneLink = ^TabZoneLink;
  TabZone = record // @size $90
    Prev: PabZone; // @offset $00
    Next: PabZone; // @offset $04
    RouteIndex: Integer; // @offset $08
    Longitude: Double; // @offset $10
    PolarAngle: Double; // @offset $18
    RadiusDegrees: Double; // @offset $20
    Radius: Double; // @offset $28
    Position: TVector3D; // @offset $30
    RouteDistance: Double; // @offset $48
    Routes: TList; // @offset $50
    WorldLines: array of PabWorldLine; // @offset $54
    WorldImage: PabWorldImage; // @offset $58
    Name: WideString; // @offset $5C
    BarrierHealth: Integer; // @offset $60  Initial wall health for kinds 5..8; TfAB.EnterCurrentSpace ($65CDE4).
    GravityStrength: Integer; // @offset $64  Signed attraction/repulsion strength.
    DamagePerTick: Integer; // @offset $68  Negative values heal.
    BonusFlags: Cardinal; // @offset $6C Low eight bits select bonuses; bit 31 conceals the bonus icon.
    BonusRespawnClass: Integer; // @offset $70 Selects a min/max pair in BonusRespawnSeconds (three intervals).
    NextBonusTick: Integer; // @offset $74 -1 while a spawned bonus is present.
    Kind: Integer; // @offset $78  Native numeric tags retained; <5 participates in route tables.
    Segments: array[0..3] of PPolyLineSegmentGI; // @offset $7C
  end;
  TabZoneLink = record // @size $28
    Prev: PabZoneLink; // @offset $00
    Next: PabZoneLink; // @offset $04
    First: PabZone; // @offset $08
    Last: PabZone; // @offset $0C
    Distance: Double; // @offset $10
    BarrierLinkMode: Integer; // @offset $18  Mode 1 creates collidable links between compatible barrier zones ($65CDE4).
    WorldLine: PabWorldLine; // @offset $1C
    Segments: array[0..1] of PPolyLineSegmentGI; // @offset $20
  end;

var
  ZoneHeap: Cardinal = 0; // @addr $80F778
  FirstZone: PabZone = nil; // @addr $80F77C
  LastZone: PabZone = nil; // @addr $80F780
  SelectedZone: PabZone = nil; // @addr $80F784
  ZoneLinkHeap: Cardinal = 0; // @addr $80F788
  FirstZoneLink: PabZoneLink = nil; // @addr $80F78C
  LastZoneLink: PabZoneLink = nil; // @addr $80F790
  SelectedZoneLink: PabZoneLink = nil; // @addr $80F794
procedure ab_Zone_Clear; // @addr $65409C
function ab_Zone_Add: PabZone; // @addr $6540D0
procedure ab_Zone_Delete(Zone: PabZone); // @addr $654170
procedure ab_Zone_UpdatePosition(Zone: PabZone); // @addr $654270
procedure ab_Zone_UpdateImages(Zone: PabZone); // @addr $6542EC
procedure ab_Zone_ClearImages; // @addr $654650
procedure ab_Zone_ClearSegments(Zone: PabZone); // @addr $6546C0
function ab_Zone_CountKind(Kind: Integer): Integer; // @addr $6546F4
function ab_Zone_Get(Index: Integer): PabZone; // @addr $654710
function ab_Zone_GetKind(Kind: Integer; Index: Integer): PabZone; // @addr $654730
procedure ab_ZoneLink_Clear; // @addr $654758
function ab_ZoneLink_Add: PabZoneLink; // @addr $65478C
procedure ab_ZoneLink_Delete(Link: PabZoneLink); // @addr $654830
procedure ab_ZoneLink_UpdateDistance(Link: PabZoneLink); // @addr $6548A8
procedure ab_ZoneLink_ClearImages; // @addr $6548EC
procedure ab_ZoneLink_ClearSegments(Link: PabZoneLink); // @addr $654918
procedure ab_Zone_Load(Buffer: TBufEC); // @addr $65494C
function ab_Zone_RandomKind(Kind: Integer): PabZone; // @addr $654A74
function ab_Zone_RandomPosition(Zone: PabZone): TSphericalBearingState; // @addr $654A94
function ab_Zone_FindContainingOrNearest(Longitude: Double; PolarAngle: Double; var Nearest: PabZone): Boolean; // @addr $654B08
function ab_Zone_FindNearestOutside(Longitude: Double; PolarAngle: Double): PabZone; // @addr $654BB4
function ab_Zone_FindNearestEnabled(Longitude: Double; PolarAngle: Double): PabZone; // @addr $654C44
function ab_Zone_IsInsideKind10(Longitude: Double; PolarAngle: Double): Boolean; // @addr $654CE8
function ab_Zone_FindRoute(Source: PabZone; Target: PabZone): PabZone; // @addr $654DD4
procedure ab_Zone_BuildRoutes(Zone: PabZone); // @addr $654EA8
procedure ab_Zone_BuildAllRoutes; // @addr $654EF8
function ab_Zone_GetRoute(Source: PabZone; Target: PabZone): PabZone; // @addr $654F24
function ab_Zone_IsHeadingInside(Source: TSphericalBearingState; Zone: PabZone; var BearingDelta: Double; var AngularRadius: Double): Boolean; // @addr $654F3C
function ab_Zone_FindReachableRouteZone(Source: PabZone): PabZone; // @addr $654FE8
function ab_Zone_RandomRoute(Source: PabZone; Steps: Integer): PabZone; // @addr $6550A0

{$IFDEF DECOMP_METADATA}
type
  TabZoneWorldLines = array of PabWorldLine;
{$ENDIF}

implementation

uses Windows, SysUtils, Math, EC_Mem, GR_Main, Globals, aMyFunction, ab_StopLine;

{ @routine $65409C ab_Zone_Clear }
procedure ab_Zone_Clear;
begin
  while FirstZone <> nil do ab_Zone_Delete(LastZone);
  if ZoneHeap <> 0 then
  begin
    HeapDestroy(ZoneHeap);
    ZoneHeap := 0;
  end;
end;
{ @end $65409C }

{ @routine $6540D0 ab_Zone_Add }
function ab_Zone_Add: PabZone;
var
  Entry: PabZone;
begin
  if ZoneHeap = 0 then
  begin
    ZoneHeap := HeapCreate(1, $8000, 0);
    if ZoneHeap = 0 then raise Exception.Create('ab_Zone_Add.HeapCreate');
  end;
  Entry := AllocClearFromHeapEC(ZoneHeap, SizeOf(TabZone));
  if LastZone <> nil then LastZone.Next := Entry;
  Entry.Prev := LastZone;
  Entry.Next := nil;
  LastZone := Entry;
  if FirstZone = nil then FirstZone := Entry;
  Result := Entry;
end;
{ @end $6540D0 }

{ @routine $654170 ab_Zone_Delete }
procedure ab_Zone_Delete(Zone: PabZone);
var
  Index: Integer;
  Link, NextLink: PabZoneLink;
begin
  if Zone.Prev <> nil then Zone.Prev.Next := Zone.Next;
  if Zone.Next <> nil then Zone.Next.Prev := Zone.Prev;
  if LastZone = Zone then LastZone := Zone.Prev;
  if FirstZone = Zone then FirstZone := Zone.Next;
  Link := FirstZoneLink;
  while Link <> nil do
  begin
    NextLink := Link;
    Link := Link.Next;
    if (NextLink.First = Zone) or (NextLink.Last = Zone) then ab_ZoneLink_Delete(NextLink);
  end;
  if Zone.WorldLines <> nil then
  begin
    for Index := 0 to High(Zone.WorldLines) do
      if Zone.WorldLines[Index] <> nil then
      begin
        ab_WorldLine_Delete(Zone.WorldLines[Index]);
        Zone.WorldLines[Index] := nil;
      end;
    Zone.WorldLines := nil;
  end;
  if Zone.WorldImage <> nil then
  begin
    ab_WorldImage_Delete(Zone.WorldImage);
    Zone.WorldImage := nil;
  end;
  ab_Zone_ClearSegments(Zone);
  if Zone.Routes <> nil then
  begin
    Zone.Routes.Free;
    Zone.Routes := nil;
  end;
  if SelectedZone = Zone then SelectedZone := nil;
  Zone.WorldImage := nil;
  Zone.Name := '';
  if ZoneHeap <> 0 then FreeFromHeapEC(ZoneHeap, Zone);
end;
{ @end $654170 }

{ @routine $654270 ab_Zone_UpdatePosition }
procedure ab_Zone_UpdatePosition(Zone: PabZone);
begin
  Zone.Radius := Pi * SphereRadius * Zone.RadiusDegrees / 180;
  Zone.Position := SphericalToVector3D(HeadingDegreesToRadians(Zone.Longitude), HeadingDegreesToRadians(Zone.PolarAngle), SphereRadius);
end;
{ @end $654270 }

{ @routine $6542EC ab_Zone_UpdateImages }
procedure ab_Zone_UpdateImages(Zone: PabZone);
var
  Index: Integer;
  Bearing, Step: Double;
  Color: Cardinal;
  Last, First: TVector3D;
  FirstState, LastState: TSphericalBearingState;
begin
  if Zone.Kind = 1 then Color := CurrentPixelFormat.PackRgbBytes(255, 255, 255)
  else if Zone.Kind = 2 then Color := CurrentPixelFormat.PackRgbBytes(255, 0, 0)
  else if Zone.Kind = 3 then Color := CurrentPixelFormat.PackRgbBytes(0, 255, 0)
  else if Zone.Kind = 4 then Color := CurrentPixelFormat.PackRgbBytes(0, 0, 255)
  else if Zone.Kind = 5 then Color := CurrentPixelFormat.PackRgbBytes(0, 155, 155)
  else if Zone.Kind = 6 then Color := CurrentPixelFormat.PackRgbBytes(0, 255, 255)
  else if Zone.Kind = 20 then Color := CurrentPixelFormat.PackRgbBytes(255, 255, 0)
  else Color := CurrentPixelFormat.PackRgbBytes(200, 200, 0);
  if Zone.WorldLines = nil then
  begin
    SetLength(Zone.WorldLines, 32);
    for Index := 0 to High(Zone.WorldLines) do Zone.WorldLines[Index] := nil;
  end;
  for Index := 0 to High(Zone.WorldLines) do
    if Zone.WorldLines[Index] = nil then
      Zone.WorldLines[Index] := ab_WorldLine_Create(MakeVector3D(0, 0, 0), MakeVector3D(0, 0, 0), 1, Color, 0, False);
  Step := 360 / ((High(Zone.WorldLines) + 1) - 1);
  Bearing := -Step;
  FirstState := AdvanceSphericalStateOnCurrentSphere(MakeSphericalBearingState(Zone.Longitude, Zone.PolarAngle, Bearing), Zone.Radius);
  First := SphericalToVector3D(HeadingDegreesToRadians(FirstState.LongitudeDegrees), HeadingDegreesToRadians(FirstState.PolarAngleDegrees), SphereRadius);
  for Index := 0 to High(Zone.WorldLines) do
  begin
    Bearing := Bearing + Step;
    LastState := AdvanceSphericalStateOnCurrentSphere(MakeSphericalBearingState(Zone.Longitude, Zone.PolarAngle, Bearing), Zone.Radius);
    Last := SphericalToVector3D(HeadingDegreesToRadians(LastState.LongitudeDegrees), HeadingDegreesToRadians(LastState.PolarAngleDegrees), SphereRadius);
    ab_WorldLine_Set(Zone.WorldLines[Index], First, Last, 1, Color, 0, False);
    First := Last;
  end;
  if Zone.Kind <> 20 then
  begin
    if Zone.WorldImage = nil then
      Zone.WorldImage := ab_WorldImage_Create(Zone.Position, 'GI,Bm.PI.Path4', '', False)
    else
      ab_WorldImage_Set(Zone.WorldImage, Zone.Position, 'GI,Bm.PI.Path4', '');
  end;
end;
{ @end $6542EC }

{ @routine $654650 ab_Zone_ClearImages }
procedure ab_Zone_ClearImages;
var
  Zone: PabZone;
  Index: Integer;
begin
  Zone := FirstZone;
  while Zone <> nil do
  begin
    if Zone.WorldLines <> nil then
    begin
      for Index := 0 to High(Zone.WorldLines) do
        if Zone.WorldLines[Index] <> nil then
        begin
          ab_WorldLine_Delete(Zone.WorldLines[Index]);
          Zone.WorldLines[Index] := nil;
        end;
      Zone.WorldLines := nil;
    end;
    if Zone.WorldImage <> nil then
    begin
      ab_WorldImage_Delete(Zone.WorldImage);
      Zone.WorldImage := nil;
    end;
    Zone := Zone.Next;
  end;
end;
{ @end $654650 }

{ @routine $6546C0 ab_Zone_ClearSegments }
procedure ab_Zone_ClearSegments(Zone: PabZone);
var
  Index: Integer;
begin
  for Index := 0 to 3 do
    if Zone.Segments[Index] <> nil then
    begin
      ArcadeBattleScreen.WorldLines.RetireSegment(Zone.Segments[Index]);
      Zone.Segments[Index] := nil;
    end;
end;
{ @end $6546C0 }

{ @routine $6546F4 ab_Zone_CountKind }
function ab_Zone_CountKind(Kind: Integer): Integer;
var
  Zone: PabZone;
begin
  Result := 0;
  Zone := FirstZone;
  while Zone <> nil do
  begin
    if Zone.Kind = Kind then Inc(Result);
    Zone := Zone.Next;
  end;
end;
{ @end $6546F4 }

{ @routine $654710 ab_Zone_Get }
function ab_Zone_Get(Index: Integer): PabZone;
var
  Zone: PabZone;
begin
  Zone := FirstZone;
  while Zone <> nil do
  begin
    if Index = 0 then
    begin
      Result := Zone;
      Exit;
    end;
    Dec(Index);
    Zone := Zone.Next;
  end;
  Result := nil;
end;
{ @end $654710 }

{ @routine $654730 ab_Zone_GetKind }
function ab_Zone_GetKind(Kind, Index: Integer): PabZone;
var
  Zone: PabZone;
begin
  Zone := FirstZone;
  while Zone <> nil do
  begin
    if Zone.Kind = Kind then
    begin
      if Index = 0 then
      begin
        Result := Zone;
        Exit;
      end;
      Dec(Index);
    end;
    Zone := Zone.Next;
  end;
  Result := nil;
end;
{ @end $654730 }

{ @routine $654758 ab_ZoneLink_Clear }
procedure ab_ZoneLink_Clear;
begin
  while FirstZoneLink <> nil do ab_ZoneLink_Delete(LastZoneLink);
  if ZoneLinkHeap <> 0 then
  begin
    HeapDestroy(ZoneLinkHeap);
    ZoneLinkHeap := 0;
  end;
end;
{ @end $654758 }

{ @routine $65478C ab_ZoneLink_Add }
function ab_ZoneLink_Add: PabZoneLink;
var
  Entry: PabZoneLink;
begin
  if ZoneLinkHeap = 0 then
  begin
    ZoneLinkHeap := HeapCreate(1, $8000, 0);
    if ZoneLinkHeap = 0 then raise Exception.Create('ab_ZoneLink_Add.HeapCreate');
  end;
  Entry := AllocClearFromHeapEC(ZoneLinkHeap, SizeOf(TabZoneLink));
  if LastZoneLink <> nil then LastZoneLink.Next := Entry;
  Entry.Prev := LastZoneLink;
  Entry.Next := nil;
  LastZoneLink := Entry;
  if FirstZoneLink = nil then FirstZoneLink := Entry;
  Result := Entry;
end;
{ @end $65478C }

{ @routine $654830 ab_ZoneLink_Delete }
procedure ab_ZoneLink_Delete(Link: PabZoneLink);
begin
  if Link.Prev <> nil then Link.Prev.Next := Link.Next;
  if Link.Next <> nil then Link.Next.Prev := Link.Prev;
  if LastZoneLink = Link then LastZoneLink := Link.Prev;
  if FirstZoneLink = Link then FirstZoneLink := Link.Next;
  if Link.WorldLine <> nil then
  begin
    ab_WorldLine_Delete(Link.WorldLine);
    Link.WorldLine := nil;
  end;
  ab_ZoneLink_ClearSegments(Link);
  if SelectedZoneLink = Link then SelectedZoneLink := nil;
  if ZoneLinkHeap <> 0 then FreeFromHeapEC(ZoneLinkHeap, Link);
end;
{ @end $654830 }

{ @routine $6548A8 ab_ZoneLink_UpdateDistance }
procedure ab_ZoneLink_UpdateDistance(Link: PabZoneLink);
var
  Bearing: Double;
begin
  ComputeSphericalBearingAndDistance(Link.First.Longitude, Link.First.PolarAngle, 0, Link.Last.Longitude, Link.Last.PolarAngle, SphereRadius, Bearing, Link.Distance);
end;
{ @end $6548A8 }

{ @routine $6548EC ab_ZoneLink_ClearImages }
procedure ab_ZoneLink_ClearImages;
var
  Link: PabZoneLink;
begin
  Link := FirstZoneLink;
  while Link <> nil do
  begin
    if Link.WorldLine <> nil then
    begin
      ab_WorldLine_Delete(Link.WorldLine);
      Link.WorldLine := nil;
    end;
    Link := Link.Next;
  end;
end;
{ @end $6548EC }

{ @routine $654918 ab_ZoneLink_ClearSegments }
procedure ab_ZoneLink_ClearSegments(Link: PabZoneLink);
var
  Index: Integer;
begin
  for Index := 0 to 1 do
    if Link.Segments[Index] <> nil then
    begin
      ArcadeBattleScreen.WorldLines.RetireSegment(Link.Segments[Index]);
      Link.Segments[Index] := nil;
    end;
end;
{ @end $654918 }

{ @routine $65494C ab_Zone_Load }
procedure ab_Zone_Load(Buffer: TBufEC);
var
  Index, Count: Integer;
  Zone: PabZone;
  Link: PabZoneLink;
begin
  ab_ZoneLink_Clear;
  ab_Zone_Clear;
  Count := Buffer.GetInt32;
  for Index := 0 to Count - 1 do
  begin
    Zone := ab_Zone_Add;
    Zone.Longitude := Buffer.GetSingle;
    Zone.PolarAngle := Buffer.GetSingle;
    Zone.RadiusDegrees := Buffer.GetSingle;
    Zone.Kind := Buffer.GetInt32;
    Zone.Name := Buffer.ReadWideString;
    Zone.BarrierHealth := Buffer.GetInt32;
    Zone.GravityStrength := Buffer.GetInt32;
    Zone.DamagePerTick := Buffer.GetInt32;
    Zone.BonusFlags := Buffer.GetUInt32;
    Zone.BonusRespawnClass := Buffer.GetInt32;
    ab_Zone_UpdatePosition(Zone);
  end;
  Count := Buffer.GetInt32;
  for Index := 0 to Count - 1 do
  begin
    Link := ab_ZoneLink_Add;
    Link.First := ab_Zone_Get(Buffer.GetInt32);
    Link.Last := ab_Zone_Get(Buffer.GetInt32);
    Link.BarrierLinkMode := Buffer.GetInt32;
    ab_ZoneLink_UpdateDistance(Link);
  end;
end;
{ @end $65494C }

{ @routine $654A74 ab_Zone_RandomKind }
function ab_Zone_RandomKind(Kind: Integer): PabZone;
begin
  Result := ab_Zone_GetKind(Kind, RandomIntRange(0, ab_Zone_CountKind(Kind) - 1));
end;
{ @end $654A74 }

{ @routine $654A94 ab_Zone_RandomPosition }
function ab_Zone_RandomPosition(Zone: PabZone): TSphericalBearingState;
begin
  Result := AdvanceSphericalStateOnCurrentSphere(MakeSphericalBearingState(Zone.Longitude, Zone.PolarAngle, RandomIntRange(0, 360)), Random * Zone.Radius / 2 + Zone.Radius / 4);
end;
{ @end $654A94 }

{ @routine $654B08 ab_Zone_FindContainingOrNearest }
function ab_Zone_FindContainingOrNearest(Longitude, PolarAngle: Double; var Nearest: PabZone): Boolean;
var
  Zone: PabZone;
  Distance, BestDistance: Double;
begin
  Result := False;
  Nearest := nil;
  if FirstZone <> nil then
  begin
    BestDistance := 1e20;
    Zone := FirstZone;
    while Zone <> nil do
    begin
      if Zone.Kind < 5 then
      begin
        ComputeSphericalDistance(Distance, Zone.Longitude, Zone.PolarAngle, 0, Longitude, PolarAngle, SphereRadius);
        if Distance < Zone.Radius then
        begin
          Result := True;
          Nearest := Zone;
          Exit;
        end;
        if Distance - Zone.Radius < BestDistance then
        begin
          BestDistance := Distance - Zone.Radius;
          Nearest := Zone;
        end;
      end;
      Zone := Zone.Next;
    end;
  end;
end;
{ @end $654B08 }

{ @routine $654BB4 ab_Zone_FindNearestOutside }
function ab_Zone_FindNearestOutside(Longitude, PolarAngle: Double): PabZone;
var
  Zone: PabZone;
  Distance, BestDistance: Double;
begin
  BestDistance := 1e20;
  Result := nil;
  Zone := FirstZone;
  while Zone <> nil do
  begin
    if Zone.Kind <= 1 then
    begin
      ComputeSphericalDistance(Distance, Zone.Longitude, Zone.PolarAngle, 0, Longitude, PolarAngle, SphereRadius);
      if (Distance > Zone.Radius) and (Distance < BestDistance) then
      begin
        BestDistance := Distance;
        Result := Zone;
      end;
    end;
    Zone := Zone.Next;
  end;
end;
{ @end $654BB4 }

{ @routine $654C44 ab_Zone_FindNearestEnabled }
function ab_Zone_FindNearestEnabled(Longitude, PolarAngle: Double): PabZone;
var
  Zone: PabZone;
  Bearing, Distance, BestDistance: Double;
begin
  Result := nil;
  if FirstZone <> nil then
  begin
    BestDistance := 1e20;
    Zone := FirstZone;
    while Zone <> nil do
    begin
      if Zone.GravityStrength <> 0 then
      begin
        ComputeSphericalBearingAndDistance(Zone.Longitude, Zone.PolarAngle, 0, Longitude, PolarAngle, SphereRadius, Bearing, Distance);
        if Distance < Zone.Radius then
        begin
          Result := Zone;
          Exit;
        end;
        if Distance - Zone.Radius < BestDistance then
        begin
          BestDistance := Distance - Zone.Radius;
          Result := Zone;
        end;
      end;
      Zone := Zone.Next;
    end;
  end;
end;
{ @end $654C44 }

{ @routine $654CE8 ab_Zone_IsInsideKind10 }
function ab_Zone_IsInsideKind10(Longitude, PolarAngle: Double): Boolean;
var
  Zone: PabZone;
  Distance: Double;
begin
  Zone := FirstZone;
  while Zone <> nil do
  begin
    if Zone.Kind = 10 then
    begin
      ComputeSphericalDistance(Distance, Zone.Longitude, Zone.PolarAngle, 0, Longitude, PolarAngle, SphereRadius);
      if Distance < Zone.Radius then
      begin
        Result := True;
        Exit;
      end;
    end;
    Zone := Zone.Next;
  end;
  Result := False;
end;
{ @end $654CE8 }

{ @routine $654DD4 ab_Zone_FindRoute }
function ab_Zone_FindRoute(Source, Target: PabZone): PabZone;
var
  Zone: PabZone;
  Link: PabZoneLink;
  BestDistance: Double;

  // @nested $654D54 PropagateZoneDistances
  procedure PropagateZoneDistances(Zone: PabZone); // @addr $654D54 @calls "0x00654D93,0x00654DBF,0x00654E29"
  var
    Link: PabZoneLink;
  begin
    Link := FirstZoneLink;
    while Link <> nil do
    begin
      if Link.First = Zone then
      begin
        if Zone.RouteDistance + Link.Distance < Link.Last.RouteDistance then
        begin
          Link.Last.RouteDistance := Zone.RouteDistance + Link.Distance;
          PropagateZoneDistances(Link.Last);
        end;
      end
      else if Link.Last = Zone then
        if Zone.RouteDistance + Link.Distance < Link.First.RouteDistance then
        begin
          Link.First.RouteDistance := Zone.RouteDistance + Link.Distance;
          PropagateZoneDistances(Link.First);
        end;
      Link := Link.Next;
    end;
  end;

begin
  if (FirstZone = LastZone) or (FirstZoneLink = nil) or (Source = Target) then
  begin
    Result := nil;
    Exit;
  end;
  Zone := FirstZone;
  while Zone <> nil do
  begin
    Zone.RouteDistance := 1e20;
    Zone := Zone.Next;
  end;
  Target.RouteDistance := 0;
  PropagateZoneDistances(Target);
  Result := nil;
  BestDistance := 1e20;
  Link := FirstZoneLink;
  while Link <> nil do
  begin
    if Link.First = Source then
    begin
      if Link.Last.RouteDistance < BestDistance then
      begin
        BestDistance := Link.Last.RouteDistance;
        Result := Link.Last;
      end;
    end
    else if Link.Last = Source then
      if Link.First.RouteDistance < BestDistance then
      begin
        BestDistance := Link.First.RouteDistance;
        Result := Link.First;
      end;
    Link := Link.Next;
  end;
end;
{ @end $654DD4 }

{ @routine $654EA8 ab_Zone_BuildRoutes }
procedure ab_Zone_BuildRoutes(Zone: PabZone);
var
  Target: PabZone;
begin
  if Zone.Routes = nil then Zone.Routes := TList.Create;
  Zone.Routes.Clear;
  Target := FirstZone;
  while Target <> nil do
  begin
    if Target.Kind < 5 then Zone.Routes.Add(ab_Zone_FindRoute(Zone, Target));
    Target := Target.Next;
  end;
end;
{ @end $654EA8 }

{ @routine $654EF8 ab_Zone_BuildAllRoutes }
procedure ab_Zone_BuildAllRoutes;
var
  Zone: PabZone;
  Index: Integer;
begin
  Index := 0;
  Zone := FirstZone;
  while Zone <> nil do
  begin
    if Zone.Kind < 5 then
    begin
      Zone.RouteIndex := Index;
      ab_Zone_BuildRoutes(Zone);
      Inc(Index);
    end;
    Zone := Zone.Next;
  end;
end;
{ @end $654EF8 }

{ @routine $654F24 ab_Zone_GetRoute }
function ab_Zone_GetRoute(Source, Target: PabZone): PabZone;
begin
  if Target.Kind >= 5 then Result := nil
  else Result := Source.Routes[Target.RouteIndex];
end;
{ @end $654F24 }

{ @routine $654F3C ab_Zone_IsHeadingInside }
function ab_Zone_IsHeadingInside(Source: TSphericalBearingState; Zone: PabZone; var BearingDelta, AngularRadius: Double): Boolean;
var
  Bearing, Distance: Double;
begin
  ComputeSphericalBearingAndDistance(Source.LongitudeDegrees, Source.PolarAngleDegrees, Source.BearingDegrees, Zone.Longitude, Zone.PolarAngle, SphereRadius, Bearing, Distance);
  if Zone.Radius >= Distance then
  begin
    Result := True;
    BearingDelta := 0;
    Exit;
  end;
  AngularRadius := RadiansToHeadingDegrees(Math.ArcSin(Zone.Radius / Distance));
  Result := Abs(Bearing) < AngularRadius;
  BearingDelta := Bearing;
end;
{ @end $654F3C }

{ @routine $654FE8 ab_Zone_FindReachableRouteZone }
function ab_Zone_FindReachableRouteZone(Source: PabZone): PabZone;
var
  Zone: PabZone;
  BestDistance, Distance: Double;
begin
  if Source.Kind < 5 then
  begin
    Result := Source;
    Exit;
  end;
  Result := nil;
  BestDistance := 1e20;
  Zone := FirstZone;
  while Zone <> nil do
  begin
    if (Zone <> Source) and (Zone.Kind < 5) then
    begin
      ComputeSphericalDistance(Distance, Source.Longitude, Source.PolarAngle, 0, Zone.Longitude, Zone.PolarAngle, SphereRadius);
      if (Distance < BestDistance) and not ab_StopLine_IsBlocked(Source.Longitude, Source.PolarAngle, Zone.Longitude, Zone.PolarAngle) then
      begin
        Result := Zone;
        BestDistance := Distance;
      end;
    end;
    Zone := Zone.Next;
  end;
end;
{ @end $654FE8 }

{ @routine $6550A0 ab_Zone_RandomRoute }
function ab_Zone_RandomRoute(Source: PabZone; Steps: Integer): PabZone;
var
  Current, Candidate: PabZone;
  Attempts: Integer;
begin
  Result := nil;
  if (Source.Routes = nil) or (Source.Routes.Count < 1) then Exit;
  Current := Source;
  while Steps > 0 do
  begin
    Dec(Steps);
    Attempts := 5;
    while Attempts > 0 do
    begin
      Dec(Attempts);
      Candidate := Current.Routes[RandomIntRange(0, Current.Routes.Count - 1)];
      if (Candidate <> nil) and (Candidate.Routes <> nil) and (Candidate.Routes.Count >= 1) and (Candidate <> Source) and (Candidate <> Current) then
      begin
        Current := Candidate;
        Break;
      end;
    end;
    if Attempts <= 0 then Exit;
  end;
  Result := Current;
end;
{ @end $6550A0 }

end.
