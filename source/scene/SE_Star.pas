unit SE_Star;

interface

uses Classes, EC_BlockPar, EC_Struct, GI_GAI, GI_Image, GI_gi, GI_MessageLoop, SE_Space, Types;

type
  TStarSE = class(TObjectSE) // @size $78 Used for the first minimap drawing pass.
  public
    AnimationPath: WideString; // @offset $4C
    StaticImagePath: WideString; // @offset $50 Used by TfAB.ShowSpaceInfo for the star thumbnail.
    ImageOrigin: TPoint; // @offset $54 Loaded from SmeImage; drawing centers the control instead.
    MapImagePath: WideString; // @offset $5C
    MapImageOrigin: TPoint; // @offset $60
    StaticImage: TImageGI; // @offset $68
    Animation: TgaiGI; // @offset $6C Native Terron transformation installs its cycle callback here.
    MapImage: TgiGI; // @offset $70
    SavedSequenceFrameIndex: Integer; // @offset $74
    procedure AttachToSpace(ASpace: TSpaceSE); override; // @addr $6B2820
    procedure DetachFromSpace; override; // @addr $6B2AB4
    procedure SetPosition(APosition: TPointF); override; // @addr $6B2B0C
    function HitTestCursor: Boolean; override; // @addr $6B2BDC
    procedure DrawMap; override; // @addr $6B2C14
    procedure LoadTemplate(Block: TBlockParEC); override; // @addr $6B2C50
    procedure QueueImageLoad(PendingLoads: TList; Owner: TObjectGI); override; // @addr $6B2DB4
    function GetSequenceFrameIndex: Integer; // @addr $6B2BB4
    procedure SetSequenceFrameIndex(FrameIndex: Integer); // @addr $6B2BC8
  end;

implementation

uses GlobalsV, Globals, GR_Main, GI_Main, EC_Str;
{ @routine $6B2820 TStarSE_AttachToSpace }
procedure TStarSE.AttachToSpace(ASpace: TSpaceSE);
begin
  if IsAttachedToSpace then Exit;
  ConfigureLoopSound('Star');
  ConfigureRandomSound('Star');
  inherited AttachToSpace(ASpace);
  if not AnimStar then
  begin
    StaticImage := TImageGI.Create(Space.MapPanel);
    StaticImage.ImageSourcePath := StaticImagePath;
    StaticImage.World := True;
    StaticImage.SetDepthByName(DepthExpression);
    StaticImage.Pos := TruncatePointF(Position);
    StaticImage.ObjectSize := StaticImage.GetContentSize;
    StaticImage.Sme := HalfPoint(StaticImage.ClientSize);
  end
  else
  begin
    Animation := TgaiGI.Create(Space.MapPanel);
    Animation.SetImagePath(AnimationPath);
    Animation.LoadFrameSequenceFromText('[65,0-' + IntToWideString(Animation.GetMainImageFrameCount - 1) + ']');
    Animation.World := True;
    Animation.SetDepthByName(DepthExpression);
    Animation.Pos := TruncatePointF(Position);
    Animation.ObjectSize := Animation.GetContentSize;
    Animation.Sme := HalfPoint(Animation.ClientSize);
    Animation.SetSequenceFrame(SavedSequenceFrameIndex);
    Animation.RestartPlayback;
  end;
  MapImage := TgiGI.Create(SpaceObjectUiLoop.ContentPanel);
  MapImage.World := True;
  MapImage.SetDepthByName(DepthExpression);
  MapImage.Pos := TruncatePointF(MakePointF(Position.X * Space.MinimapScale, Position.Y * Space.MinimapScale));
  MapImage.Sme := MapImageOrigin;
  MapImage.SetImagePath(MapImagePath);
  MapImage.ObjectSize := MapImage.GetContentSize;
end;
{ @end $6B2820 }

{ @routine $6B2AB4 TStarSE_DetachFromSpace }
procedure TStarSE.DetachFromSpace;
begin
  if not IsAttachedToSpace then Exit;
  if Animation <> nil then
  begin
    SavedSequenceFrameIndex := Animation.SequenceFrame;
    Animation.Free;
    Animation := nil;
  end;
  if StaticImage <> nil then
  begin
    StaticImage.Free;
    StaticImage := nil;
  end;
  if MapImage <> nil then
  begin
    MapImage.Free;
    MapImage := nil;
  end;
  inherited DetachFromSpace;
end;
{ @end $6B2AB4 }

{ @routine $6B2B0C TStarSE_SetPosition }
procedure TStarSE.SetPosition(APosition: TPointF);
begin
  inherited SetPosition(APosition);
  if IsAttachedToSpace then
  begin
    if StaticImage <> nil then StaticImage.Pos := TruncatePointF(APosition);
    if Animation <> nil then Animation.Pos := TruncatePointF(APosition);
    MapImage.Pos := TruncatePointF(MakePointF(APosition.X * Space.MinimapScale, APosition.Y * Space.MinimapScale));
  end;
end;
{ @end $6B2B0C }

{ @routine $6B2BB4 TStarSE_GetSequenceFrameIndex }
function TStarSE.GetSequenceFrameIndex: Integer;
begin
  if Animation = nil then Result := SavedSequenceFrameIndex
  else Result := Animation.SequenceFrame;
end;
{ @end $6B2BB4 }

{ @routine $6B2BC8 TStarSE_SetSequenceFrameIndex }
procedure TStarSE.SetSequenceFrameIndex(FrameIndex: Integer);
begin
  SavedSequenceFrameIndex := FrameIndex;
  if Animation <> nil then Animation.SetSequenceFrame(FrameIndex);
end;
{ @end $6B2BC8 }

{ @routine $6B2BDC TStarSE_HitTestCursor }
function TStarSE.HitTestCursor: Boolean;
begin
  Result := False;
  if not IsAttachedToSpace then
  begin
    Result := False;
    Exit;
  end;
  if StaticImage <> nil then Result := StaticImage.HitTestCursor;
  if Animation <> nil then Result := Animation.HitTestCursor;
end;
{ @end $6B2BDC }

{ @routine $6B2C14 TStarSE_DrawMap }
procedure TStarSE.DrawMap;
begin
  MapImage.Draw(Classes.Rect(0, 0, RenderScratchBuffer.Width, RenderScratchBuffer.Height));
end;
{ @end $6B2C14 }

{ @routine $6B2C50 TStarSE_LoadTemplate }
procedure TStarSE.LoadTemplate(Block: TBlockParEC);
begin
  inherited LoadTemplate(Block);
  StaticImagePath := Block.GetParam('Image');
  AnimationPath := Block.GetParam('Anim');
  MapImagePath := Block.GetParam('ImageMap');
  ImageOrigin := GetPointGI(Block.GetParam('SmeImage'));
  MapImageOrigin := GetPointGI(Block.GetParam('SmeImageMap'));
end;
{ @end $6B2C50 }

{ @routine $6B2DB4 TStarSE_QueueImageLoad }
procedure TStarSE.QueueImageLoad(PendingLoads: TList; Owner: TObjectGI);
begin
  if not AnimStar then
    with TImageGI.Create(Owner) do
    begin
      SetImagePath(StaticImagePath);
      QueueImageLoad(PendingLoads);
      Free;
    end
  else
    with TgaiGI.Create(Owner) do
    begin
      SetImagePath(AnimationPath);
      QueueImageLoad(PendingLoads);
      Free;
    end;
  with TgiGI.Create(Owner) do
  begin
    SetImagePath(MapImagePath);
    QueueImageLoad(PendingLoads);
    Free;
  end;
end;
{ @end $6B2DB4 }

end.
