unit aVector;
// Inferred aVector ownership: the contiguous 2D geometry/polygon contribution
// used by galaxy geometry; native PACKAGEINFO visits aVector in the model graph.
interface
uses Classes, EC_Struct, Types;

type
  PPolygonEdge = ^TPolygonEdge;
  TRectF = record // @size 0x10
    Left: Single; // @offset $00
    Top: Single; // @offset $04
    Right: Single; // @offset $08
    Bottom: Single; // @offset $0C
  end;

  TPolygonEdge = record // @size $1C
    First: TPointF; // @offset $00
    Last: TPointF; // @offset $08
    // The remaining twelve bytes are not initialized by edge extraction.
    Gap10: array[0..11] of Byte; { @offset 16 }
  end;

  TPolygon2D = class(TObject) // @size 0x3C
  public
    Next: TPolygon2D; // @offset 0x04
    Previous: TPolygon2D; // @offset 0x08
    Points: TList; // @offset 0x0C  Owns PPointF entries.
    GroupId: Integer; // @offset $10
    Unknown14: Integer; // @offset $14  Reset to -1; other meaning unresolved.
    Extent: TPointF; // @offset $18
    CachedArea: Single; // @offset $20
    AreaValid: Boolean; // @offset $24
    Bounds: TRectF; // @offset $28
    Gap38: array[0..0] of Byte; { @offset 56 }
    Flag39: Boolean; // @offset $39  Cleared on geometry changes; other meaning unresolved.
    constructor Create; // @addr 0x007CED1C
    constructor CreateTriangle(A: TPointF; B: TPointF; C: TPointF); // @addr $7CEDBC
    destructor Destroy; override; // @addr $7CEE88
    procedure Clear; // @addr $7CEEBC
    procedure SetRectangle(Rect: TRect); // @addr $7CEF48
    procedure TakePoints(NewPoints: TList); // @addr $7CF070 @note "Takes ownership of the list and its PPointF entries."
    procedure SetTriangle(A: TPointF; B: TPointF; C: TPointF); // @addr $7CF09C
    procedure RecalculateBounds; // @addr $7CF13C
    procedure Append(Polygon: TPolygon2D); // @addr 0x007CF214 @note "Appends at the tail and sets Polygon.Previous; requires nonnil Polygon."
    procedure InsertAfter(Polygon: TPolygon2D); // @addr $7CF230
    procedure SplitChainByLine(A: Single; B: Single; C: Single); // @addr $7CF248
    procedure SplitChainByPoints(First: TPointF; Last: TPointF); // @addr $7CF550
    function ExtractFollowingGroup(Id: Integer): TPolygon2D; // @addr $7CF59C
    function ContainsPoint(Point: TPointF): Boolean; // @addr $7CF608
    function ChainContainsPoint(Point: TPointF): Boolean; // @addr $7CF6D0
    function FindContainingPolygon(Point: TPointF): TPolygon2D; // @addr $7CF704
    function AssignGroupAtPoint(Point: TPointF; Id: Integer): Boolean; // @addr $7CF734
    function ExtractBoundaryEdges: TList; // @addr $7CF76C
    function MergeUnsharedEdges(First: TList; Second: TList): TList; // @addr $7CF7AC @note "Consumes both lists and frees their edge records."
    function ExtractEdges: TList; // @addr $7CF9BC @note "Caller owns the list and its PPolygonEdge entries."
    procedure ResetChainGroups; // @addr $7CFA54
    function CountChain: Integer; // @addr 0x007CFA70 @note "Includes Self; nil returns zero."
    function GetChainItem(Index: Integer): TPolygon2D; // @addr $7CFA84
    function GetArea: Single; // @addr $7CFA98 @note "The first uncached call fills CachedArea but returns zero; later calls return the cache."
    function GetChainArea: Single; // @addr $7CFC14
    function IntersectsPolygon(Polygon: TPolygon2D): Boolean; // @addr $7CFC3C
    function IntersectsEdge(Edge: PPolygonEdge): Boolean; // @addr $7CFCAC
    function IntersectsSegment(First: TPointF; Last: TPointF): Boolean; // @addr $7CFD48
    function ChainSelfIntersects: Boolean; // @addr $7CFD8C
    function IntersectsChain(Polygon: TPolygon2D): Boolean; // @addr $7CFDC8
  end;

const
  point_relation_left = 1;
  point_relation_right = 2;
  point_relation_before_first = 3;
  point_relation_after_last = 4;
  point_relation_interior = 5;
  point_relation_first_endpoint = 6;
  point_relation_last_endpoint = 7;
function PerpendicularVector(Point: TPointF): TPointF; // @addr $7CE3C8
function DotProductF(Left: TPointF; Right: TPointF): Single; // @addr $7CE3E8
function VectorLengthF(Point: TPointF): Single; // @addr $7CE41C
function IsRightOfDirectedLine(Point: TPointF; Origin: TPointF; Direction: TPointF): Boolean; // @addr $7CE44C
function IsLeftOfDirectedLine(Point: TPointF; Origin: TPointF; Direction: TPointF): Boolean; // @addr $7CE4C4
function MakeVectorF(X: Single; Y: Single): TPointF; // @addr $7CE53C @ida "void __userpurge $name(TPointF *Result@<eax>, float X@<^4>, float Y@<^0>);"
function VectorBetweenPoints(First: TPointF; Last: TPointF): TPointF; // @addr $7CE550
procedure GetLineEquation(First: TPointF; Last: TPointF; var A: Single; var B: Single; var C: Single); // @addr $7CE580
function IntersectLinesF(First1: TPointF; Last1: TPointF; First2: TPointF; Last2: TPointF): TPointF; // @addr $7CE620
function IntersectSegmentWithLine(First: TPointF; Last: TPointF; A: Single; B: Single; C: Single; var Intersection: TPointF): Boolean; // @addr $7CE70C @ida "bool __userpurge $name@<al>(TPointF *First@<eax>, TPointF *Last@<edx>, TPointF *Intersection@<ecx>, float A@<^8>, float B@<^4>, float C@<^0>);"
function IntersectSegmentWithDirectedLine(First: TPointF; Last: TPointF; LineFirst: TPointF; LineLast: TPointF; var Intersection: TPointF): Boolean; // @addr $7CE82C
function IntersectSegmentsF(First1: TPointF; Last1: TPointF; First2: TPointF; Last2: TPointF; var Intersection: TPointF): Boolean; // @addr $7CE8B8
function MakeRectF(Left: Single; Top: Single; Right: Single; Bottom: Single): TRectF; // @addr $7CE920 @ida "void __userpurge $name(TRectF *Result@<eax>, float Left@<^12>, float Top@<^8>, float Right@<^4>, float Bottom@<^0>);"
function RectFromPointsF(First: TPointF; Last: TPointF): TRectF; // @addr $7CE940
function PointsNearlyEqualF(First: TPointF; Last: TPointF): Boolean; // @addr $7CE974
function SegmentsNearlyEqualF(First1: TPointF; Last1: TPointF; First2: TPointF; Last2: TPointF): Boolean; // @addr $7CE9D0
function ScalarsNearlyEqualF(First: Single; Last: Single): Boolean; // @addr $7CEA40
function PointDistanceF(First: TPointF; Last: TPointF): Single; // @addr $7CEA70
function PointSegmentDistanceF(First: TPointF; Last: TPointF; Point: TPointF): Single; // @addr $7CEAAC
function ClassifyPointToSegment(First: TPointF; Last: TPointF; Point: TPointF): Integer; // @addr $7CEB8C

implementation

uses SysUtils;

const
  PointEqualityTolerance = 0.1;
  LineCoefficientTolerance = 0.0001;
  NoIntersectionCoordinate = 1e20;

{ @routine $7CE3C8 PerpendicularVector }
function PerpendicularVector(Point: TPointF): TPointF;
begin
  Result.X := -Point.Y;
  Result.Y := Point.X;
end;
{ @end $7CE3C8 }

{ @routine $7CE3E8 DotProductF }
function DotProductF(Left, Right: TPointF): Single;
begin
  Result := Left.X * Right.X + Left.Y * Right.Y;
end;
{ @end $7CE3E8 }

{ @routine $7CE41C VectorLengthF }
function VectorLengthF(Point: TPointF): Single;
begin
  Result := Sqrt(DotProductF(Point, Point));
end;
{ @end $7CE41C }

{ @routine $7CE44C IsRightOfDirectedLine }
function IsRightOfDirectedLine(Point, Origin, Direction: TPointF): Boolean;
var Normal, Offset: TPointF;
begin
  Normal := PerpendicularVector(Direction);
  Offset := MakeVectorF(Point.X - Origin.X, Point.Y - Origin.Y);
  if DotProductF(Offset, Normal) < 0 then Result := True
  else Result := False;
end;
{ @end $7CE44C }

{ @routine $7CE4C4 IsLeftOfDirectedLine }
function IsLeftOfDirectedLine(Point, Origin, Direction: TPointF): Boolean;
var Normal, Offset: TPointF;
begin
  Normal := PerpendicularVector(Direction);
  Offset := MakeVectorF(Point.X - Origin.X, Point.Y - Origin.Y);
  if DotProductF(Offset, Normal) > 0 then Result := True
  else Result := False;
end;
{ @end $7CE4C4 }

{ @routine $7CE53C MakeVectorF }
function MakeVectorF(X, Y: Single): TPointF;
begin
  Result.X := X;
  Result.Y := Y;
end;
{ @end $7CE53C }

{ @routine $7CE550 VectorBetweenPoints }
function VectorBetweenPoints(First, Last: TPointF): TPointF;
begin
  Result.X := Last.X - First.X;
  Result.Y := Last.Y - First.Y;
end;
{ @end $7CE550 }

{ @routine $7CE580 GetLineEquation }
procedure GetLineEquation(First, Last: TPointF; var A, B, C: Single);
begin
  if Abs(First.X - Last.X) < Abs(First.Y - Last.Y) then
  begin
    A := 1;
    B := (First.X - Last.X) * A / (Last.Y - First.Y);
    C := -A * First.X - B * First.Y;
  end
  else
  begin
    B := 1;
    A := (First.Y - Last.Y) * B / (Last.X - First.X);
    C := -A * First.X - B * First.Y;
  end;
end;
{ @end $7CE580 }

{ @routine $7CE620 IntersectLinesF }
function IntersectLinesF(First1, Last1, First2, Last2: TPointF): TPointF;
var A1, B1, C1, A2, B2, C2: Single;
begin
  GetLineEquation(First1, Last1, A1, B1, C1);
  GetLineEquation(First2, Last2, A2, B2, C2);
  if A2 * B1 - A1 * B2 = 0 then Result.X := NoIntersectionCoordinate
  else Result.X := (B2 * C1 - B1 * C2) / (A2 * B1 - A1 * B2);
  if A1 * B2 - A2 * B1 = 0 then Result.Y := NoIntersectionCoordinate
  else Result.Y := (A2 * C1 - A1 * C2) / (A1 * B2 - A2 * B1);
end;
{ @end $7CE620 }

{ @routine $7CE70C IntersectSegmentWithLine }
function IntersectSegmentWithLine(First, Last: TPointF; A, B, C: Single; var Intersection: TPointF): Boolean;
var LineA, LineB, LineC: Single; Point: TPointF;
begin
  GetLineEquation(First, Last, LineA, LineB, LineC);
  Result := False;
  if (Abs(LineA - A) < LineCoefficientTolerance) and (Abs(LineB - B) < LineCoefficientTolerance) then Exit;
  Point.X := (B * LineC - LineB * C) / (A * LineB - LineA * B);
  Point.Y := (A * LineC - LineA * C) / (LineA * B - A * LineB);
  if (DotProductF(VectorBetweenPoints(Point, First), VectorBetweenPoints(Point, Last)) < 0)
    or PointsNearlyEqualF(Point, First) or PointsNearlyEqualF(Point, Last) then
  begin
    Result := True;
    Intersection := Point;
  end;
end;
{ @end $7CE70C }

{ @routine $7CE82C IntersectSegmentWithDirectedLine }
function IntersectSegmentWithDirectedLine(First, Last, LineFirst, LineLast: TPointF; var Intersection: TPointF): Boolean;
var Direction: TPointF;
begin
  Direction := VectorBetweenPoints(LineFirst, LineLast);
  if IsLeftOfDirectedLine(First, LineFirst, Direction) <> IsLeftOfDirectedLine(Last, LineFirst, Direction) then
  begin
    Intersection := IntersectLinesF(First, Last, LineFirst, LineLast);
    Result := True;
  end
  else Result := False;
end;
{ @end $7CE82C }

{ @routine $7CE8B8 IntersectSegmentsF }
function IntersectSegmentsF(First1, Last1, First2, Last2: TPointF; var Intersection: TPointF): Boolean;
begin
  Result := True;
  if not IntersectSegmentWithDirectedLine(First1, Last1, First2, Last2, Intersection)
    or not IntersectSegmentWithDirectedLine(First2, Last2, First1, Last1, Intersection) then Result := False;
end;
{ @end $7CE8B8 }

{ @routine $7CE920 MakeRectF }
function MakeRectF(Left, Top, Right, Bottom: Single): TRectF;
begin
  Result.Left := Left;
  Result.Top := Top;
  Result.Right := Right;
  Result.Bottom := Bottom;
end;
{ @end $7CE920 }

{ @routine $7CE940 RectFromPointsF }
function RectFromPointsF(First, Last: TPointF): TRectF;
begin
  Result.Left := First.X;
  Result.Top := First.Y;
  Result.Right := Last.X;
  Result.Bottom := Last.Y;
end;
{ @end $7CE940 }

{ @routine $7CE974 PointsNearlyEqualF }
function PointsNearlyEqualF(First, Last: TPointF): Boolean;
begin
  if (Abs(First.X - Last.X) < PointEqualityTolerance) and (Abs(First.Y - Last.Y) < PointEqualityTolerance) then Result := True
  else Result := False;
end;
{ @end $7CE974 }

{ @routine $7CE9D0 SegmentsNearlyEqualF }
function SegmentsNearlyEqualF(First1, Last1, First2, Last2: TPointF): Boolean;
begin
  if (PointsNearlyEqualF(First1, First2) and PointsNearlyEqualF(Last1, Last2))
    or (PointsNearlyEqualF(First1, Last2) and PointsNearlyEqualF(Last1, First2)) then Result := True
  else Result := False;
end;
{ @end $7CE9D0 }

{ @routine $7CEA40 ScalarsNearlyEqualF }
function ScalarsNearlyEqualF(First, Last: Single): Boolean;
begin
  if Abs(First - Last) < PointEqualityTolerance then Result := True
  else Result := False;
end;
{ @end $7CEA40 }

{ @routine $7CEA70 PointDistanceF }
function PointDistanceF(First, Last: TPointF): Single;
begin
  Result := VectorLengthF(VectorBetweenPoints(First, Last));
end;
{ @end $7CEA70 }

{ @routine $7CEAAC PointSegmentDistanceF }
function PointSegmentDistanceF(First, Last, Point: TPointF): Single;
var Normal, Intersection: TPointF; FirstDistance, LastDistance: Single;
begin
  Normal := PerpendicularVector(VectorBetweenPoints(First, Last));
  if IntersectSegmentWithDirectedLine(First, Last, Point, MakePointF(Point.X + Normal.X, Point.Y + Normal.Y), Intersection) then
    Result := PointDistanceF(Point, Intersection)
  else
  begin
    FirstDistance := PointDistanceF(First, Point);
    LastDistance := PointDistanceF(Last, Point);
    if FirstDistance > LastDistance then Result := LastDistance
    else Result := FirstDistance;
  end;
end;
{ @end $7CEAAC }

{ @routine $7CEB8C ClassifyPointToSegment }
function ClassifyPointToSegment(First, Last, Point: TPointF): Integer;
var Direction, Offset: TPointF; Cross: Single;
begin
  Direction := MakePointF(Last.X - First.X, Last.Y - First.Y);
  Offset := MakePointF(Point.X - First.X, Point.Y - First.Y);
  Cross := Direction.X * Offset.Y - Direction.Y * Offset.X;
  if Cross > 0 then Result := point_relation_left
  else if Cross < 0 then Result := point_relation_right
  else if (Direction.X * Offset.X < 0) or (Direction.Y * Offset.Y < 0) then Result := point_relation_before_first
  else if Sqrt(Direction.X * Direction.X + Direction.Y * Direction.Y) < Sqrt(Offset.X * Offset.X + Offset.Y * Offset.Y) then Result := point_relation_after_last
  else if (First.X = Point.X) and (First.Y = Point.Y) then Result := point_relation_first_endpoint
  else if (Last.X = Point.X) and (Last.Y = Point.Y) then Result := point_relation_last_endpoint
  else Result := point_relation_interior;
end;
{ @end $7CEB8C }

{ @routine $7CED1C TPolygon2D_Create }
constructor TPolygon2D.Create;
begin
  Next := nil;
  Previous := nil;
  AreaValid := False;
  Flag39 := False;
  CachedArea := 0;
  Points := TList.Create;
  GroupId := -1;
  Unknown14 := -1;
  Extent := MakePointF(0, 0);
  Bounds := MakeRectF(0, 0, 0, 0);
end;
{ @end $7CED1C }

{ @routine $7CEDBC TPolygon2D_CreateTriangle }
constructor TPolygon2D.CreateTriangle(A, B, C: TPointF);
begin
  Next := nil;
  Previous := nil;
  AreaValid := False;
  Flag39 := False;
  CachedArea := 0;
  Points := TList.Create;
  GroupId := -1;
  Unknown14 := -1;
  Extent := MakePointF(0, 0);
  Bounds := MakeRectF(0, 0, 0, 0);
  SetTriangle(A, B, C);
end;
{ @end $7CEDBC }

{ @routine $7CEE88 TPolygon2D_Destroy }
destructor TPolygon2D.Destroy;
begin
  Clear;
  Points.Free;
  if Next <> nil then Next.Free;
end;
{ @end $7CEE88 }

{ @routine $7CEEBC TPolygon2D_Clear }
procedure TPolygon2D.Clear;
var Index: Integer; Point: PPointF;
begin
  for Index := 0 to Points.Count - 1 do
  begin
    Point := Points[Index];
    Dispose(Point);
  end;
  Points.Clear;
  GroupId := -1;
  Unknown14 := -1;
  Extent := MakePointF(0, 0);
  Bounds := MakeRectF(0, 0, 0, 0);
  AreaValid := False;
  Flag39 := False;
end;
{ @end $7CEEBC }

{ @routine $7CEF48 TPolygon2D_SetRectangle }
procedure TPolygon2D.SetRectangle(Rect: TRect);
var Point: PPointF;
begin
  Clear;
  GetMem(Point, SizeOf(TPointF));
  Point.X := Rect.Left;
  Point.Y := Rect.Top;
  Points.Add(Point);
  GetMem(Point, SizeOf(TPointF));
  Point.X := Rect.Right;
  Point.Y := Rect.Top;
  Points.Add(Point);
  GetMem(Point, SizeOf(TPointF));
  Point.X := Rect.Right;
  Point.Y := Rect.Bottom;
  Points.Add(Point);
  GetMem(Point, SizeOf(TPointF));
  Point.X := Rect.Left;
  Point.Y := Rect.Bottom;
  Points.Add(Point);
  Bounds := MakeRectF(Rect.Left, Rect.Top, Rect.Right, Rect.Bottom);
  Extent := MakePointF(Rect.Right - Rect.Left, Rect.Bottom - Rect.Top);
  AreaValid := False;
  Flag39 := False;
end;
{ @end $7CEF48 }

{ @routine $7CF070 TPolygon2D_TakePoints }
procedure TPolygon2D.TakePoints(NewPoints: TList);
begin
  Clear;
  Points.Free;
  Points := NewPoints;
  AreaValid := False;
  Flag39 := False;
  RecalculateBounds;
end;
{ @end $7CF070 }

{ @routine $7CF09C TPolygon2D_SetTriangle }
procedure TPolygon2D.SetTriangle(A, B, C: TPointF);
var Point: PPointF;
begin
  Clear;
  GetMem(Point, SizeOf(TPointF));
  Point.X := A.X;
  Point.Y := A.Y;
  Points.Add(Point);
  GetMem(Point, SizeOf(TPointF));
  Point.X := B.X;
  Point.Y := B.Y;
  Points.Add(Point);
  GetMem(Point, SizeOf(TPointF));
  Point.X := C.X;
  Point.Y := C.Y;
  Points.Add(Point);
  AreaValid := False;
  Flag39 := False;
  RecalculateBounds;
end;
{ @end $7CF09C }

{ @routine $7CF13C TPolygon2D_RecalculateBounds }
procedure TPolygon2D.RecalculateBounds;
var Index: Integer; Point: PPointF;
begin
  if Points.Count = 0 then Exit;
  Point := Points[0];
  Bounds := RectFromPointsF(Point^, Point^);
  for Index := 0 to Points.Count - 1 do
  begin
    Point := Points[Index];
    if Point.X < Bounds.Left then Bounds.Left := Point.X;
    if Point.X > Bounds.Right then Bounds.Right := Point.X;
    if Point.Y < Bounds.Top then Bounds.Top := Point.Y;
    if Point.Y > Bounds.Bottom then Bounds.Bottom := Point.Y;
  end;
  Extent := MakePointF(Bounds.Right - Bounds.Left, Bounds.Bottom - Bounds.Top);
  GetArea;
end;
{ @end $7CF13C }

{ @routine $7CF214 TPolygon2D_Append }
procedure TPolygon2D.Append(Polygon: TPolygon2D);
var Tail: TPolygon2D;
begin
  if Next = nil then
  begin
    Next := Polygon;
    Polygon.Previous := Self;
    Exit;
  end;
  Tail := Self;
  while Tail.Next <> nil do Tail := Tail.Next;
  Tail.Append(Polygon);
end;
{ @end $7CF214 }

{ @routine $7CF230 TPolygon2D_InsertAfter }
procedure TPolygon2D.InsertAfter(Polygon: TPolygon2D);
begin
  Polygon.Previous := Self;
  Polygon.Next := Next;
  if Next <> nil then Next.Previous := Polygon;
  Next := Polygon;
end;
{ @end $7CF230 }

{ @routine $7CF248 TPolygon2D_SplitChainByLine }
procedure TPolygon2D.SplitChainByLine(A, B, C: Single);
var
  Index: Integer;
  Point, Last: PPointF;
  FirstIndex, LastIndex: Integer;
  FirstIntersection, LastIntersection, Intersection: TPointF;
  NewPolygon, Following: TPolygon2D;
  FirstPoints, LastPoints: TList;
  Current: TPolygon2D;
begin
  Current := Self;
  while Current <> nil do
  begin
    FirstIndex := -1;
    LastIndex := -1;
    for Index := 0 to Current.Points.Count - 1 do
    begin
      Point := Current.Points[Index];
      if Index = Current.Points.Count - 1 then Last := Current.Points[0]
      else Last := Current.Points[Index + 1];
      if IntersectSegmentWithLine(Point^, Last^, A, B, C, Intersection)
        and not PointsNearlyEqualF(Last^, Intersection) then
      begin
        if FirstIndex = -1 then
        begin
          FirstIndex := Index;
          FirstIntersection := Intersection;
        end
        else if LastIndex = -1 then
        begin
          LastIndex := Index;
          LastIntersection := Intersection;
        end
        else
          raise Exception.Create('Глюк! Линия пересекает полигон в трех точках');
      end;
    end;
    if (FirstIndex > -1) and (LastIndex > -1) then
    begin
      NewPolygon := TPolygon2D.Create;
      FirstPoints := TList.Create;
      for Index := 0 to FirstIndex do
      begin
        Point := Current.Points[Index];
        FirstPoints.Add(Point);
      end;
      Last := Current.Points[FirstIndex];
      if not PointsNearlyEqualF(Last^, FirstIntersection) then
      begin
        GetMem(Point, SizeOf(TPointF));
        Point.X := FirstIntersection.X;
        Point.Y := FirstIntersection.Y;
        FirstPoints.Add(Point);
      end;
      GetMem(Point, SizeOf(TPointF));
      Point.X := LastIntersection.X;
      Point.Y := LastIntersection.Y;
      FirstPoints.Add(Point);
      for Index := LastIndex + 1 to Current.Points.Count - 1 do
      begin
        Point := Current.Points[Index];
        FirstPoints.Add(Point);
      end;
      LastPoints := TList.Create;
      Last := Current.Points[LastIndex];
      if not PointsNearlyEqualF(LastIntersection, Last^) then
      begin
        GetMem(Point, SizeOf(TPointF));
        Point.X := LastIntersection.X;
        Point.Y := LastIntersection.Y;
        LastPoints.Add(Point);
      end;
      GetMem(Point, SizeOf(TPointF));
      Point.X := FirstIntersection.X;
      Point.Y := FirstIntersection.Y;
      LastPoints.Add(Point);
      for Index := FirstIndex + 1 to LastIndex do
      begin
        Point := Current.Points[Index];
        LastPoints.Add(Point);
      end;
      NewPolygon.TakePoints(FirstPoints);
      NewPolygon.GroupId := GroupId;
      NewPolygon.Flag39 := False;
      Current.Points.Free;
      Current.Points := LastPoints;
      Current.RecalculateBounds;
      Current.AreaValid := False;
      Current.Flag39 := False;
      Following := Current.Next;
      Current.InsertAfter(NewPolygon);
      Current := Following;
    end
    else Current := Current.Next;
  end;
end;
{ @end $7CF248 }

{ @routine $7CF550 TPolygon2D_SplitChainByPoints }
procedure TPolygon2D.SplitChainByPoints(First, Last: TPointF);
var A, B, C: Single;
begin
  GetLineEquation(First, Last, A, B, C);
  SplitChainByLine(A, B, C);
end;
{ @end $7CF550 }

{ @routine $7CF59C TPolygon2D_ExtractFollowingGroup }
function TPolygon2D.ExtractFollowingGroup(Id: Integer): TPolygon2D;
var Head, Current, Removed: TPolygon2D;
begin
  Flag39 := False;
  AreaValid := False;
  Head := nil;
  Current := Next;
  while Current <> nil do
  begin
    if Current.GroupId = Id then
    begin
      Removed := Current;
      Current := Current.Next;
      if Removed.Previous <> nil then Removed.Previous.Next := Removed.Next;
      if Removed.Next <> nil then Removed.Next.Previous := Removed.Previous;
      Removed.Next := nil;
      Removed.Previous := nil;
      if Head = nil then Head := Removed
      else Head.Append(Removed);
    end
    else Current := Current.Next;
  end;
  Result := Head;
end;
{ @end $7CF59C }

{ @routine $7CF608 TPolygon2D_ContainsPoint }
function TPolygon2D.ContainsPoint(Point: TPointF): Boolean;
var Index: Integer; First, Last: PPointF;
begin
  Result := False;
  if not ((Point.X >= Bounds.Left) and (Point.X <= Bounds.Right)
    and (Point.Y >= Bounds.Top) and (Point.Y <= Bounds.Bottom)) then Exit;
  for Index := 0 to Points.Count - 1 do
  begin
    First := Points[Index];
    if Index = Points.Count - 1 then Last := Points[0]
    else Last := Points[Index + 1];
    if IsRightOfDirectedLine(Point, First^, VectorBetweenPoints(First^, Last^)) then Exit;
  end;
  Result := True;
end;
{ @end $7CF608 }

{ @routine $7CF6D0 TPolygon2D_ChainContainsPoint }
function TPolygon2D.ChainContainsPoint(Point: TPointF): Boolean;
var Polygon: TPolygon2D;
begin
  Result := True;
  Polygon := Self;
  while Polygon <> nil do
  begin
    if Polygon.ContainsPoint(Point) then Exit;
    Polygon := Polygon.Next;
  end;
  Result := False;
end;
{ @end $7CF6D0 }

{ @routine $7CF704 TPolygon2D_FindContainingPolygon }
function TPolygon2D.FindContainingPolygon(Point: TPointF): TPolygon2D;
var Polygon: TPolygon2D;
begin
  Polygon := Self;
  while Polygon <> nil do
  begin
    if Polygon.ContainsPoint(Point) then Break;
    Polygon := Polygon.Next;
  end;
  Result := Polygon;
end;
{ @end $7CF704 }

{ @routine $7CF734 TPolygon2D_AssignGroupAtPoint }
function TPolygon2D.AssignGroupAtPoint(Point: TPointF; Id: Integer): Boolean;
var Polygon: TPolygon2D;
begin
  Result := False;
  Polygon := FindContainingPolygon(Point);
  if Polygon = nil then Exit;
  if Polygon.GroupId = Id then Result := True;
  if Polygon.GroupId = -1 then
  begin
    Result := True;
    Polygon.GroupId := Id;
  end;
end;
{ @end $7CF734 }

{ @routine $7CF76C TPolygon2D_ExtractBoundaryEdges }
function TPolygon2D.ExtractBoundaryEdges: TList;
var Edges, Boundary: TList; Polygon: TPolygon2D;
begin
  Boundary := TList.Create;
  Polygon := Self;
  while Polygon <> nil do
  begin
    Edges := Polygon.ExtractEdges;
    Boundary := MergeUnsharedEdges(Boundary, Edges);
    Polygon := Polygon.Next;
  end;
  Result := Boundary;
end;
{ @end $7CF76C }

{ @routine $7CF7AC TPolygon2D_MergeUnsharedEdges }
function TPolygon2D.MergeUnsharedEdges(First, Second: TList): TList;
var Index, OtherIndex: Integer; Source, Edge: PPolygonEdge; Edges: TList; Found: Boolean;
begin
  Edges := TList.Create;
  for Index := 0 to First.Count - 1 do
  begin
    Source := First[Index];
    Found := False;
    for OtherIndex := 0 to Second.Count - 1 do
    begin
      Edge := Second[OtherIndex];
      if SegmentsNearlyEqualF(Source.First, Source.Last, Edge.First, Edge.Last) then
      begin
        Found := True;
        Break;
      end;
    end;
    if not Found then
    begin
      GetMem(Edge, SizeOf(TPolygonEdge));
      Edge.First := Source.First;
      Edge.Last := Source.Last;
      Edges.Add(Edge);
    end;
  end;
  for Index := 0 to Second.Count - 1 do
  begin
    Source := Second[Index];
    Found := False;
    for OtherIndex := 0 to First.Count - 1 do
    begin
      Edge := First[OtherIndex];
      if SegmentsNearlyEqualF(Source.First, Source.Last, Edge.First, Edge.Last) then
      begin
        Found := True;
        Break;
      end;
    end;
    if not Found then
    begin
      GetMem(Edge, SizeOf(TPolygonEdge));
      Edge.First := Source.First;
      Edge.Last := Source.Last;
      Edges.Add(Edge);
    end;
  end;
  for Index := 0 to First.Count - 1 do
  begin
    Source := First[Index];
    Dispose(Source);
  end;
  for Index := 0 to Second.Count - 1 do
  begin
    Source := Second[Index];
    Dispose(Source);
  end;
  First.Free;
  Second.Free;
  Result := Edges;
end;
{ @end $7CF7AC }

{ @routine $7CF9BC TPolygon2D_ExtractEdges }
function TPolygon2D.ExtractEdges: TList;
var Edges: TList; Edge: PPolygonEdge; First, Last: PPointF; Index: Integer;
begin
  Edges := TList.Create;
  for Index := 0 to Points.Count - 1 do
  begin
    First := Points[Index];
    if Index = Points.Count - 1 then Last := Points[0]
    else Last := Points[Index + 1];
    GetMem(Edge, SizeOf(TPolygonEdge));
    Edge.First := First^;
    Edge.Last := Last^;
    Edges.Add(Edge);
  end;
  Result := Edges;
end;
{ @end $7CF9BC }

{ @routine $7CFA54 TPolygon2D_ResetChainGroups }
procedure TPolygon2D.ResetChainGroups;
var Polygon: TPolygon2D;
begin
  Polygon := Self;
  while Polygon <> nil do
  begin
    Polygon.GroupId := -1;
    Polygon.Unknown14 := -1;
    Polygon := Polygon.Next;
  end;
end;
{ @end $7CFA54 }

{ @routine $7CFA70 TPolygon2D_CountChain }
function TPolygon2D.CountChain: Integer;
var Polygon: TPolygon2D;
begin
  Result := 0;
  Polygon := Self;
  while Polygon <> nil do
  begin
    Inc(Result);
    Polygon := Polygon.Next;
  end;
end;
{ @end $7CFA70 }

{ @routine $7CFA84 TPolygon2D_GetChainItem }
function TPolygon2D.GetChainItem(Index: Integer): TPolygon2D;
var Polygon: TPolygon2D;
begin
  Polygon := Self;
  while Polygon <> nil do
  begin
    if Index <= 0 then Break;
    Dec(Index);
    Polygon := Polygon.Next;
  end;
  Result := Polygon;
end;
{ @end $7CFA84 }

{ @routine $7CFA98 TPolygon2D_GetArea }
function TPolygon2D.GetArea: Single;
var Index: Integer; TriangleFirst, Middle, Last: PPointF; A, B, C, Height, Square: Single;
begin
  if AreaValid then
  begin
    Result := CachedArea;
    Exit;
  end;
  Result := 0;
  CachedArea := 0;
  if Points.Count < 3 then Exit;
  TriangleFirst := Points[0];
  for Index := 1 to Points.Count - 2 do
  begin
    Middle := Points[Index];
    Last := Points[Index + 1];
    A := PointDistanceF(TriangleFirst^, Middle^);
    B := PointDistanceF(TriangleFirst^, Last^);
    C := PointDistanceF(Middle^, Last^);
    if A = 0 then A := 1;
    Square := A * A + B * B - C * C;
    if Square < 0 then Square := 0.01;
    Square := B * B - Sqr(Square) / (4 * A * A);
    if Square < 0 then Square := 0.01;
    Height := Sqrt(Square);
    CachedArea := 0.5 * Height * A + CachedArea;
  end;
  AreaValid := True;
end;
{ @end $7CFA98 }

{ @routine $7CFC14 TPolygon2D_GetChainArea }
function TPolygon2D.GetChainArea: Single;
var Polygon: TPolygon2D;
begin
  Result := 0;
  Polygon := Self;
  while Polygon <> nil do
  begin
    Result := Polygon.GetArea + Result;
    Polygon := Polygon.Next;
  end;
end;
{ @end $7CFC14 }

{ @routine $7CFC3C TPolygon2D_IntersectsPolygon }
function TPolygon2D.IntersectsPolygon(Polygon: TPolygon2D): Boolean;
var Index: Integer; First, Last: PPointF;
begin
  for Index := 0 to Points.Count - 1 do
  begin
    First := Points[Index];
    if Index = Points.Count - 1 then Last := Points[0]
    else Last := Points[Index + 1];
    if Polygon.IntersectsSegment(First^, Last^) then
    begin
      Result := True;
      Exit;
    end;
  end;
  Result := False;
end;
{ @end $7CFC3C }

{ @routine $7CFCAC TPolygon2D_IntersectsEdge }
function TPolygon2D.IntersectsEdge(Edge: PPolygonEdge): Boolean;
var Index: Integer; First, Last: PPointF; Intersection: TPointF;
begin
  for Index := 0 to Points.Count - 1 do
  begin
    First := Points[Index];
    if Index = Points.Count - 1 then Last := Points[0]
    else Last := Points[Index + 1];
    if IntersectSegmentsF(First^, Last^, Edge.First, Edge.Last, Intersection)
      and not PointsNearlyEqualF(First^, Intersection) and not PointsNearlyEqualF(Last^, Intersection) then
    begin
      Result := True;
      Exit;
    end;
  end;
  Result := False;
end;
{ @end $7CFCAC }

{ @routine $7CFD48 TPolygon2D_IntersectsSegment }
function TPolygon2D.IntersectsSegment(First, Last: TPointF): Boolean;
var Edge: TPolygonEdge;
begin
  Edge.First := First;
  Edge.Last := Last;
  Result := IntersectsEdge(@Edge);
end;
{ @end $7CFD48 }

{ @routine $7CFD8C TPolygon2D_ChainSelfIntersects }
function TPolygon2D.ChainSelfIntersects: Boolean;
var First, Last: TPolygon2D;
begin
  First := Self;
  while First <> nil do
  begin
    Last := First.Next;
    while Last <> nil do
    begin
      if (First <> Last) and First.IntersectsPolygon(Last) then
      begin
        Result := True;
        Exit;
      end;
      Last := Last.Next;
    end;
    First := First.Next;
  end;
  Result := False;
end;
{ @end $7CFD8C }

{ @routine $7CFDC8 TPolygon2D_IntersectsChain }
function TPolygon2D.IntersectsChain(Polygon: TPolygon2D): Boolean;
var First, Last: TPolygon2D;
begin
  First := Self;
  while First <> nil do
  begin
    Last := Polygon;
    while Last <> nil do
    begin
      if (First <> Last) and First.IntersectsPolygon(Last) then
      begin
        Result := True;
        Exit;
      end;
      Last := Last.Next;
    end;
    First := First.Next;
  end;
  Result := False;
end;
{ @end $7CFDC8 }

end.
