unit SE_Asteroid;

interface

uses Classes, EC_BlockPar, EC_Struct, GI_GAI, GI_Image, GI_MessageLoop, SE_Space;

type
  TAsteroidSE = class(TObjectSE) // @size 0x60
  public
    ImagePath: WideString; // @offset 0x4C
    MapImagePath: WideString; // @offset 0x50
    Animation: TgaiGI; // @offset 0x54
    MapImage: TImageGI; // @offset 0x58
    SavedSequenceFrameIndex: Integer; // @offset 0x5C

    procedure AttachToSpace(ASpace: TSpaceSE); override; // @addr 0x006865BC
    procedure DetachFromSpace; override; // @addr 0x00686764
    procedure SetPosition(APosition: TPointF); override; // @addr 0x006867AC
    function HitTestCursor: Boolean; override; // @addr 0x006868C8
    procedure DrawMap; override; // @addr 0x00686858 @note "Requires an attached space."
    procedure LoadTemplate(Block: TBlockParEC); override; // @addr 0x006868E4
    procedure ApplyConfig(Block: TBlockParEC); override; // @addr 0x0068698C
    procedure QueueImageLoad(PendingLoads: TList; Owner: TObjectGI); override; // @addr 0x00686994
    function GetSequenceFrameIndex: Integer; // @addr 0x00686830
    procedure SetSequenceFrameIndex(FrameIndex: Integer); // @addr 0x00686844
  end;

implementation

uses aMyFunction, Globals, GR_Main, GI_Main, SE_Process;
{ @routine $6865BC TAsteroidSE_AttachToSpace }
procedure TAsteroidSE.AttachToSpace(ASpace: TSpaceSE);
begin
  if IsAttachedToSpace then Exit;
  ConfigureLoopSound('Comet');
  ConfigureRandomSound('Comet');
  inherited AttachToSpace(ASpace);
  Animation := TgaiGI.Create(Space.MapPanel);
  Animation.SetImagePath(ImagePath);
  Animation.ObjectSize := Animation.GetContentSize;
  Animation.Sme := HalfPoint(Animation.ClientSize);
  Animation.SetDepthByName(DepthExpression);
  Animation.Pos := TruncatePointF(Position);
  Animation.World := True;
  Animation.SequenceIndex := 0;
  Animation.UpdateAutoGeometry;
  Animation.SetSequenceFrame(SavedSequenceFrameIndex);
  Animation.RestartPlayback;
  Size := Animation.ClientSize;
  MapImage := TImageGI.Create(SpaceObjectUiLoop.ContentPanel);
  MapImage.World := True;
  MapImage.SetDepthByName(DepthExpression);
  MapImage.Pos := TruncatePointF(MakePointF(Position.X * Space.MinimapScale, Position.Y * Space.MinimapScale));
  MapImage.ImageSourcePath := MapImagePath;
  MapImage.ObjectSize := MapImage.GetContentSize;
  MapImage.Sme := HalfPoint(MapImage.GetContentSize);
end;
{ @end $6865BC }

{ @routine $686764 TAsteroidSE_DetachFromSpace }
procedure TAsteroidSE.DetachFromSpace;
begin
  if not IsAttachedToSpace then Exit;
  if Animation <> nil then
  begin
    SavedSequenceFrameIndex := Animation.SequenceFrame;
    Animation.Free;
    Animation := nil;
  end;
  if MapImage <> nil then
  begin
    MapImage.Free;
    MapImage := nil;
  end;
  inherited DetachFromSpace;
end;
{ @end $686764 }

{ @routine $6867AC TAsteroidSE_SetPosition }
procedure TAsteroidSE.SetPosition(APosition: TPointF);
begin
  inherited SetPosition(APosition);
  if IsAttachedToSpace then
  begin
    Animation.Pos := TruncatePointF(APosition);
    MapImage.Pos := TruncatePointF(MakePointF(APosition.X * Space.MinimapScale, APosition.Y * Space.MinimapScale));
  end;
end;
{ @end $6867AC }

{ @routine $686830 TAsteroidSE_GetSequenceFrameIndex }
function TAsteroidSE.GetSequenceFrameIndex: Integer;
begin
  if Animation = nil then Result := SavedSequenceFrameIndex
  else Result := Animation.SequenceFrame;
end;
{ @end $686830 }

{ @routine $686844 TAsteroidSE_SetSequenceFrameIndex }
procedure TAsteroidSE.SetSequenceFrameIndex(FrameIndex: Integer);
begin
  SavedSequenceFrameIndex := FrameIndex;
  if Animation <> nil then Animation.SetSequenceFrame(FrameIndex);
end;
{ @end $686844 }

{ @routine $686858 TAsteroidSE_DrawMap }
procedure TAsteroidSE.DrawMap;
begin
  with Space.Process as TProcessSE do
    if PointDistanceSquared(Self.Position, RadarCenter) < Sqr(RadarRange) then
      MapImage.Draw(Classes.Rect(0, 0, RenderScratchBuffer.Width, RenderScratchBuffer.Height));
end;
{ @end $686858 }

{ @routine $6868C8 TAsteroidSE_HitTestCursor }
function TAsteroidSE.HitTestCursor: Boolean;
begin
  if not IsAttachedToSpace then Result := False
  else Result := Animation.HitTestCursor;
end;
{ @end $6868C8 }

{ @routine $6868E4 TAsteroidSE_LoadTemplate }
procedure TAsteroidSE.LoadTemplate(Block: TBlockParEC);
begin
  inherited LoadTemplate(Block);
  ImagePath := Block.GetParam('Image');
  MapImagePath := Block.GetParam('ImageMap');
end;
{ @end $6868E4 }

{ @routine $68698C TAsteroidSE_ApplyConfig }
procedure TAsteroidSE.ApplyConfig(Block: TBlockParEC);
begin
  inherited ApplyConfig(Block);
end;
{ @end $68698C }

{ @routine $686994 TAsteroidSE_QueueImageLoad }
procedure TAsteroidSE.QueueImageLoad(PendingLoads: TList; Owner: TObjectGI);
begin
  with TgaiGI.Create(Owner) do
  begin
    SetImagePath(Self.ImagePath);
    QueueImageLoad(PendingLoads);
    Free;
  end;
  with TImageGI.Create(Owner) do
  begin
    SetImagePath(MapImagePath);
    QueueImageLoad(PendingLoads);
    Free;
  end;
end;
{ @end $686994 }

end.
