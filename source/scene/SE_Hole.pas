unit SE_Hole;

interface

uses Classes, EC_BlockPar, EC_Struct, GI_GAI, GI_Image, GI_MessageLoop, SE_Space, Types;

type
  THoleSE = class(TObjectSE) // @size $78
  public
    ImagePath: WideString; // @offset $4C Animation resource used by star-map information thumbnails.
    MapImagePath: WideString; // @offset $50
    Animation: TgaiGI; // @offset $54
    MapImage: TImageGI; // @offset $58
    SavedSequenceFrameIndex: Integer; // @offset $5C
    State: Integer; // @offset $60
    HitRadius: Integer; // @offset $64 Used by star-map film-object hit testing.
    GalaxyImagePath: WideString; // @offset $68
    GalaxyPriority: Integer; // @offset $6C
    NameTextPath: WideString; // @offset $70 Localization key read by TfStarMap.ShowFilmObjectInfo.
    InfoTextPath: WideString; // @offset $74 Localization key read by TfStarMap.ShowFilmObjectInfo.

    procedure AttachToSpace(ASpace: TSpaceSE); override; // @addr $717FB4
    procedure DetachFromSpace; override; // @addr $718194
    procedure SetPosition(APosition: TPointF); override; // @addr $718200
    function HitTestCursor: Boolean; override; // @addr $7182F4
    procedure DrawMap; override; // @addr $718284
    procedure LoadTemplate(Block: TBlockParEC); override; // @addr $718310
    procedure ApplyConfig(Block: TBlockParEC); override; // @addr $7185E0
    procedure QueueImageLoad(PendingLoads: TList; Owner: TObjectGI); override; // @addr $7186D0
    procedure SetState(Value: Integer); // @addr $7181DC Preserves state 1 when asked to reset an attached effect to state 0.
    procedure AnimationCycleComplete(Sender: TObjectGI); // @addr $7185E8
  end;

implementation

uses aMyFunction, Globals, GR_Main, GI_Main, EC_Str, SE_Process;

{ @routine $717FB4 THoleSE_AttachToSpace }
procedure THoleSE.AttachToSpace(ASpace: TSpaceSE);
begin
  if IsAttachedToSpace then Exit;
  ConfigureLoopSound('Hole');
  ConfigureRandomSound('Hole');
  inherited AttachToSpace(ASpace);
  Animation := TgaiGI.Create(Space.MapPanel);
  { Both native state branches load the same resource. }
  if State = 1 then Animation.SetImagePath(ImagePath)
  else Animation.SetImagePath(ImagePath);
  Animation.CycleCompleteCallback := AnimationCycleComplete;
  Animation.ObjectSize := Animation.GetContentSize;
  Animation.Sme := HalfPoint(Animation.ClientSize);
  Animation.SetDepthByName(DepthExpression);
  Animation.Pos := TruncatePointF(Position);
  Animation.World := True;
  if State = 1 then Animation.SequenceIndex := 0
  else Animation.SequenceIndex := 1;
  Animation.UpdateAutoGeometry;
  if State = 1 then SavedSequenceFrameIndex := 0;
  Animation.SetSequenceFrame(SavedSequenceFrameIndex);
  Animation.RestartPlayback;
  MapImage := TImageGI.Create(SpaceObjectUiLoop.ContentPanel);
  MapImage.World := True;
  MapImage.SetDepthByName(DepthExpression);
  MapImage.Pos := TruncatePointF(MakePointF(Position.X * Space.MinimapScale, Position.Y * Space.MinimapScale));
  MapImage.ImageSourcePath := MapImagePath;
  MapImage.ObjectSize := MapImage.GetContentSize;
  MapImage.Sme := HalfPoint(MapImage.GetContentSize);
end;
{ @end $717FB4 }

{ @routine $718194 THoleSE_DetachFromSpace }
procedure THoleSE.DetachFromSpace;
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
{ @end $718194 }

{ @routine $7181DC THoleSE_SetState }
procedure THoleSE.SetState(Value: Integer);
begin
  if (State = 1) and (Value = 0) and IsAttachedToSpace then Exit;
  State := Value;
end;
{ @end $7181DC }

{ @routine $718200 THoleSE_SetPosition }
procedure THoleSE.SetPosition(APosition: TPointF);
begin
  inherited SetPosition(APosition);
  if IsAttachedToSpace then
  begin
    Animation.Pos := TruncatePointF(APosition);
    MapImage.Pos := TruncatePointF(MakePointF(APosition.X * Space.MinimapScale, APosition.Y * Space.MinimapScale));
  end;
end;
{ @end $718200 }

{ @routine $718284 THoleSE_DrawMap }
procedure THoleSE.DrawMap;
begin
  with Space.Process as TProcessSE do
    if PointDistanceSquared(Self.Position, RadarCenter) < Sqr(RadarRange) then
      MapImage.Draw(Classes.Rect(0, 0, RenderScratchBuffer.Width, RenderScratchBuffer.Height));
end;
{ @end $718284 }

{ @routine $7182F4 THoleSE_HitTestCursor }
function THoleSE.HitTestCursor: Boolean;
begin
  if not IsAttachedToSpace then Result := False
  else Result := Animation.HitTestCursor;
end;
{ @end $7182F4 }

{ @routine $718310 THoleSE_LoadTemplate }
procedure THoleSE.LoadTemplate(Block: TBlockParEC);
begin
  inherited LoadTemplate(Block);
  ImagePath := Block.GetParam('Image');
  MapImagePath := Block.GetParam('ImageMap');
  if Block.CountParams('Radius') > 0 then HitRadius := ExtractDigitsToIntW(Block.GetParam('Radius'))
  else HitRadius := 80;
  if Block.CountParams('GalaxyImage') > 0 then GalaxyImagePath := Block.GetParam('GalaxyImage')
  else GalaxyImagePath := 'GI,Bm.FormGalaxy.BlackHole';
  if Block.CountParams('GalaxyPriority') > 0 then GalaxyPriority := ExtractDigitsToIntW(Block.GetParam('GalaxyPriority'))
  else GalaxyPriority := 80;
  if Block.CountParams('NamePath') > 0 then NameTextPath := Block.GetParam('NamePath')
  else NameTextPath := 'FormInfo.HoleName';
  if Block.CountParams('TextPath') > 0 then InfoTextPath := Block.GetParam('TextPath')
  else InfoTextPath := 'FormInfo.HoleText';
end;
{ @end $718310 }

{ @routine $7185E0 THoleSE_ApplyConfig }
procedure THoleSE.ApplyConfig(Block: TBlockParEC);
begin
  inherited ApplyConfig(Block);
end;
{ @end $7185E0 }

{ @routine $7185E8 THoleSE_AnimationCycleComplete }
procedure THoleSE.AnimationCycleComplete(Sender: TObjectGI);
begin
  if State = 1 then
  begin
    Animation.SetImagePath(ImagePath);
    Animation.ObjectSize := Animation.GetContentSize;
    Animation.Sme := HalfPoint(Animation.ClientSize);
    Animation.SequenceIndex := 1;
    Animation.UpdateAutoGeometry;
    Animation.SetSequenceFrame(0);
    Animation.RestartPlayback;
  end
  else if State = 2 then
  begin
    if Animation.SequenceIndex = 2 then DetachFromSpace
    else
    begin
      Animation.SetImagePath(ImagePath);
      Animation.ObjectSize := Animation.GetContentSize;
      Animation.Sme := HalfPoint(Animation.ClientSize);
      Animation.SequenceIndex := 2;
      Animation.UpdateAutoGeometry;
      Animation.SetSequenceFrame(0);
      Animation.RestartPlayback;
    end;
  end;
end;
{ @end $7185E8 }

{ @routine $7186D0 THoleSE_QueueImageLoad }
procedure THoleSE.QueueImageLoad(PendingLoads: TList; Owner: TObjectGI);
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
{ @end $7186D0 }

end.
