unit SE_Ruins;

interface

uses Classes, EC_BlockPar, EC_Struct, GI_GAI, GI_Image, GI_MessageLoop, SE_Space, Types;

const
  ruins_initial = 0;
  ruins_idle = 1;
  ruins_disappearing = 2;
  ruins_appearing = 3;
  ruins_disappearing_animation = 4;

type
  TRuinsSE = class(TObjectSE) // @size $D8
  public
    ImagePath: WideString; // @offset $4C
    StaticImagePath: WideString; // @offset $50
    MinimapImagePath: WideString; // @offset $54
    Animation: TgaiGI; // @offset $58
    StaticImage: TImageGI; // @offset $5C
    MinimapImage: TImageGI; // @offset $60
    FrameIndex: Integer; // @offset $64
    Alpha: Byte; // @offset $68
    AlphaLimit: Byte; // @offset $69
    WeaponPortCount: Cardinal; // @offset $6C
    WeaponPorts: array[1..10] of TPointF; // @offset $70
    HasTransitionImages: Boolean; // @offset $C0
    State: Integer; // @offset $C4
    FadeTimer: TCallbackTimerIdGI; // @offset $C8

    procedure AttachToSpace(ASpace: TSpaceSE); override; // @addr $689C00
    procedure DetachFromSpace; override; // @addr $68A074
    procedure SetPosition(APosition: TPointF); override; // @addr $68A33C
    procedure SetDepth(Value: Single); override; // @addr $68A3E4
    function GetDepth: Single; override; // @addr $68A41C
    function GetAlpha: Byte; override; // @addr $68A444
    procedure SetAlpha(Value: Byte); override; // @addr $68A44C
    function HitTestCursor: Boolean; override; // @addr $68A55C
    procedure DrawMap; override; // @addr $68A4A8
    procedure LoadTemplate(Block: TBlockParEC); override; // @addr $68A7EC
    procedure ApplyConfig(Block: TBlockParEC); override; // @addr $68AAA8
    procedure QueueImageLoad(PendingLoads: TList; Owner: TObjectGI); override; // @addr $68AAB0
    constructor Create(GraphKey: WideString; UnusedPosition: TPoint); // @addr $689A84
    procedure SetState(Value: Integer); // @addr $68A0F4
    procedure AnimationCycleComplete(Sender: TObjectGI); // @addr $68A190
    procedure AdvanceFade(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $68A29C
    function GetWeaponPortPoint(Seed: Cardinal): TPointF; // @addr $68A4FC

  public
    KeepSize: Boolean; // @offset $CC
    PanelPartnerImage: WideString; // @offset $D0
    HideOnStarInfo: Boolean; // @offset $D4
  end;

implementation

uses Math, SysUtils, EC_Str, Globals, GlobalsV, GR_Main, SE_Process;

{ @routine $689A84 TRuinsSE_Create }
constructor TRuinsSE.Create(GraphKey: WideString; UnusedPosition: TPoint);
begin
  if CountDelimitedPartsW(GraphKey, ',') > 1 then
  begin
    inherited Create(ExtractDelimitedPartW(GraphKey, 0, ','), UnusedPosition);
    AlphaLimit := ExtractDigitsToIntW(ExtractDelimitedPartW(GraphKey, 1, ','));
  end
  else
  begin
    inherited Create(GraphKey, UnusedPosition);
    AlphaLimit := 255;
  end;
  HasTransitionImages := CacheDataRoot.FileExistsByPath(ImagePath + 'To') and CacheDataRoot.FileExistsByPath(ImagePath + 'From');
  State := ruins_initial;
  Alpha := 255;
end;
{ @end $689A84 }

{ @routine $689C00 TRuinsSE_AttachToSpace }
procedure TRuinsSE.AttachToSpace(ASpace: TSpaceSE);
begin
  if IsAttachedToSpace then Exit;
  ConfigureLoopSound('Ruins.' + ExtractDelimitedPartW(ImagePath, CountDelimitedPartsW(ImagePath, '.') - 1, '.'));
  ConfigureRandomSound('Ruins.' + ExtractDelimitedPartW(ImagePath, CountDelimitedPartsW(ImagePath, '.') - 1, '.'));
  inherited AttachToSpace(ASpace);
  if AnimShipFull or (CurrentScreenId = screen_arcade_battle) then
  begin
    Animation := TgaiGI.Create(Space.MapPanel);
    if State = ruins_appearing then
    begin
      Animation.SetImagePath(ImagePath + 'From');
      Animation.CycleCompleteCallback := AnimationCycleComplete;
      FrameIndex := 0;
    end
    else if State = ruins_disappearing then
    begin
      Animation.SetImagePath(ImagePath + 'To');
      Animation.CycleCompleteCallback := AnimationCycleComplete;
      State := ruins_disappearing_animation;
      FrameIndex := 0;
    end
    else Animation.SetImagePath(ImagePath);
    Animation.ObjectSize := Animation.GetContentSize;
    Animation.Sme := HalfPoint(Animation.ClientSize);
    Animation.SetDepthByName(DepthExpression);
    Animation.Pos := TruncatePointF(Position);
    Animation.World := True;
    Animation.SequenceIndex := 0;
    Animation.UpdateAutoGeometry;
    if not (State in [ruins_disappearing, ruins_appearing]) then FrameIndex := Random(Animation.SequenceFrameCount - 1);
    Animation.SetSequenceFrame(FrameIndex);
    Animation.RestartPlayback;
    Animation.SetAlpha(Math.Min(Alpha, AlphaLimit) shr Space.AlphaShift);
    if not KeepSize then Size := Animation.ClientSize;
  end
  else
  begin
    StaticImage := TImageGI.Create(Space.MapPanel);
    StaticImage.ImageSourcePath := StaticImagePath;
    StaticImage.ObjectSize := StaticImage.GetContentSize;
    StaticImage.Sme := HalfPoint(StaticImage.ClientSize);
    StaticImage.SetDepthByName(DepthExpression);
    StaticImage.Pos := TruncatePointF(Position);
    StaticImage.World := True;
    StaticImage.SetAlpha(Math.Min(Alpha, AlphaLimit) shr Space.AlphaShift);
    if State = ruins_appearing then
    begin
      FadeTimer := Space.Screen.ScheduleCallbackTimer(20, 20, AdvanceFade);
      SetAlpha(0);
    end
    else if State = ruins_disappearing then
    begin
      FadeTimer := Space.Screen.ScheduleCallbackTimer(20, 20, AdvanceFade);
      SetAlpha(255);
    end;
    if not KeepSize then Size := StaticImage.ClientSize;
  end;
  MinimapImage := TImageGI.Create(SpaceObjectUiLoop.ContentPanel);
  MinimapImage.World := True;
  MinimapImage.SetDepthByName(DepthExpression);
  MinimapImage.Pos := TruncatePointF(MakePointF(Position.X * Space.MinimapScale, Position.Y * Space.MinimapScale));
  MinimapImage.ImageSourcePath := MinimapImagePath;
  MinimapImage.ObjectSize := MinimapImage.GetContentSize;
  MinimapImage.Sme := HalfPoint(MinimapImage.ClientSize);
end;
{ @end $689C00 }

{ @routine $68A074 TRuinsSE_DetachFromSpace }
procedure TRuinsSE.DetachFromSpace;
begin
  if not IsAttachedToSpace then Exit;
  if FadeTimer <> 0 then
  begin
    Space.Screen.CancelCallbackTimer(FadeTimer);
    FadeTimer := 0;
  end;
  if Animation <> nil then
  begin
    FrameIndex := Animation.SequenceFrame;
    Animation.Free;
    Animation := nil;
  end;
  if StaticImage <> nil then
  begin
    StaticImage.IsActive := False;
    StaticImage.Free;
    StaticImage := nil;
  end;
  if MinimapImage <> nil then
  begin
    MinimapImage.Free;
    MinimapImage := nil;
  end;
  inherited DetachFromSpace;
end;
{ @end $68A074 }

{ @routine $68A0F4 TRuinsSE_SetState }
procedure TRuinsSE.SetState(Value: Integer);
begin
  if not IsAttachedToSpace then
  begin
    State := Value;
  end
  else
  begin
    if State = Value then Exit;
    State := Value;
    if Animation <> nil then
    begin
      if not (State in [ruins_initial, ruins_idle]) then Animation.CycleCompleteCallback := AnimationCycleComplete;
    end
    else if StaticImage <> nil then
    begin
      if State in [ruins_disappearing, ruins_appearing] then FadeTimer := Space.Screen.ScheduleCallbackTimer(20, 20, AdvanceFade)
      else if FadeTimer <> 0 then
      begin
        Space.Screen.CancelCallbackTimer(FadeTimer);
        FadeTimer := 0;
      end;
    end;
  end;
end;
{ @end $68A0F4 }

{ @routine $68A190 TRuinsSE_AnimationCycleComplete }
procedure TRuinsSE.AnimationCycleComplete(Sender: TObjectGI);
begin
  if State = ruins_disappearing then
  begin
    Animation.SetImagePath(ImagePath + 'To');
    Animation.SequenceIndex := 0;
    Animation.UpdateAutoGeometry;
    Animation.SetSequenceFrame(0);
    Animation.RestartPlayback;
    State := ruins_disappearing_animation;
  end
  else if (State = ruins_appearing) or (State = ruins_idle) then
  begin
    Animation.SetImagePath(ImagePath);
    Animation.SequenceIndex := 0;
    Animation.UpdateAutoGeometry;
    Animation.SetSequenceFrame(0);
    Animation.RestartPlayback;
    Animation.CycleCompleteCallback := nil;
    State := ruins_idle;
  end
  else
  begin
    Animation.CycleCompleteCallback := nil;
    DetachFromSpace;
  end;
end;
{ @end $68A190 }

{ @routine $68A29C TRuinsSE_AdvanceFade }
procedure TRuinsSE.AdvanceFade(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  if State = ruins_disappearing then
  begin
    SetAlpha(Math.Max(0, GetAlpha - 5));
    if GetAlpha = 0 then
    begin
      State := ruins_idle;
      DetachFromSpace;
    end;
  end
  else
  begin
    SetAlpha(Math.Min(255, GetAlpha + 5));
    if GetAlpha = 255 then
    begin
      State := ruins_idle;
      if FadeTimer <> 0 then
      begin
        Space.Screen.CancelCallbackTimer(FadeTimer);
        FadeTimer := 0;
      end;
    end;
  end;
end;
{ @end $68A29C }

{ @routine $68A33C TRuinsSE_SetPosition }
procedure TRuinsSE.SetPosition(APosition: TPointF);
begin
  inherited SetPosition(APosition);
  if not IsAttachedToSpace then Exit;
  if StaticImage <> nil then StaticImage.Pos := TruncatePointF(APosition);
  if Animation <> nil then Animation.Pos := TruncatePointF(APosition);
  MinimapImage.Pos := TruncatePointF(MakePointF(APosition.X * Space.MinimapScale, APosition.Y * Space.MinimapScale));
end;
{ @end $68A33C }

{ @routine $68A3E4 TRuinsSE_SetDepth }
procedure TRuinsSE.SetDepth(Value: Single);
begin
  if Animation <> nil then Animation.SetDepth(Value);
  if StaticImage <> nil then StaticImage.SetDepth(Value);
end;
{ @end $68A3E4 }

{ @routine $68A41C TRuinsSE_GetDepth }
function TRuinsSE.GetDepth: Single;
begin
  Result := 0;
  if Animation <> nil then Result := Animation.Depth;
  if StaticImage <> nil then Result := StaticImage.Depth;
end;
{ @end $68A41C }

{ @routine $68A444 TRuinsSE_GetAlpha }
function TRuinsSE.GetAlpha: Byte;
begin
  Result := Alpha;
end;
{ @end $68A444 }

{ @routine $68A44C TRuinsSE_SetAlpha }
procedure TRuinsSE.SetAlpha(Value: Byte);
begin
  Alpha := Value;
  if not IsAttachedToSpace then Exit;
  if Animation <> nil then Animation.SetAlpha(Math.Min(Alpha, AlphaLimit) shr Space.AlphaShift);
  if StaticImage <> nil then StaticImage.SetAlpha(Math.Min(Alpha, AlphaLimit) shr Space.AlphaShift);
end;
{ @end $68A44C }

{ @routine $68A4A8 TRuinsSE_DrawMap }
procedure TRuinsSE.DrawMap;
var
  CurrentProcess: TProcessSE;
begin
  CurrentProcess := Space.Process as TProcessSE;
  if CurrentProcess.RadarRange > 0 then
    MinimapImage.Draw(Classes.Rect(0, 0, RenderScratchBuffer.Width, RenderScratchBuffer.Height));
end;
{ @end $68A4A8 }

{ @routine $68A4FC TRuinsSE_GetWeaponPortPoint }
function TRuinsSE.GetWeaponPortPoint(Seed: Cardinal): TPointF;
var
  Point: TPointF;
begin
  if WeaponPortCount < 1 then
  begin
    Result := Position;
    Exit;
  end;
  Point := WeaponPorts[1 + (Sqr(Seed) div 11) mod WeaponPortCount];
  Result.X := Position.X + Point.X;
  Result.Y := Position.Y + Point.Y;
end;
{ @end $68A4FC }

{ @routine $68A55C TRuinsSE_HitTestCursor }
function TRuinsSE.HitTestCursor: Boolean;
begin
  Result := False;
  if IsAttachedToSpace then
  begin
    if Animation <> nil then Result := Animation.HitTestPixel(Animation.MessageLoop.GetCursorPoint)
    else if StaticImage <> nil then Result := StaticImage.HitTestPixel(StaticImage.MessageLoop.GetCursorPoint);
  end;
end;
{ @end $68A55C }





{ @routine $68A7EC TRuinsSE_LoadTemplate }
procedure TRuinsSE.LoadTemplate(Block: TBlockParEC);
var
  Index: Integer;
  // @nested $68A5B4 ParseRuinsPoint
  function ParseRuinsPoint(PointText: WideString): TPoint; // @addr $68A5B4 @calls "0x0068A988"
  begin
    if CountDelimitedPartsW(PointText, ',') < 2 then raise Exception.Create('GetPointGI. tstr=' + PointText);
    Result := Classes.Point(StrToInt(ExtractDelimitedPartW(PointText, 0, ',')), StrToInt(ExtractDelimitedPartW(PointText, 1, ',')));
  end;

  // @nested $68A6F8 ParseRuinsEnabled
  function ParseRuinsEnabled(Name: WideString): Boolean; // @addr $68A6F8 @calls "0x0068A915"
  begin
    if (Name = 'Yes') or (Name = 'yes') or (Name = 'True') or (Name = 'true') or (Name = 'TRUE') or (Name = '1') then Result := True
    else Result := False;
  end;

begin
  inherited LoadTemplate(Block);
  ImagePath := Block.GetParam('Image');
  StaticImagePath := Block.GetParam('ImageI');
  MinimapImagePath := Block.GetParam('ImageMap');
  HasTransitionImages := CacheDataRoot.FileExistsByPath(ImagePath + 'To') and CacheDataRoot.FileExistsByPath(ImagePath + 'From');
  if Block.CountParams('PanelPartnerImage') > 0 then PanelPartnerImage := Block.GetParam('PanelPartnerImage')
  else PanelPartnerImage := '';
  if Block.CountParams('HideOnStarInfo') > 0 then HideOnStarInfo := ParseRuinsEnabled(Block.GetParam('HideOnStarInfo'))
  else HideOnStarInfo := False;
  WeaponPortCount := 0;
  for Index := Low(WeaponPorts) to High(WeaponPorts) do
  begin
    if Block.CountParams('WeaponPort' + IntToWideString(Index)) <= 0 then Break;
    WeaponPorts[Index] := PointToPointF(ParseRuinsPoint(Block.GetParam('WeaponPort' + IntToWideString(Index))));
    Inc(WeaponPortCount);
  end;
end;
{ @end $68A7EC }

{ @routine $68AAA8 TRuinsSE_ApplyConfig }
procedure TRuinsSE.ApplyConfig(Block: TBlockParEC);
begin
  inherited ApplyConfig(Block);
end;
{ @end $68AAA8 }

{ @routine $68AAB0 TRuinsSE_QueueImageLoad }
procedure TRuinsSE.QueueImageLoad(PendingLoads: TList; Owner: TObjectGI);
var
  Anim: TgaiGI;
  Image, MapImage: TImageGI;
begin
  if AnimShipFull or (CurrentScreenId = screen_arcade_battle) then
  begin
    Anim := TgaiGI.Create(Owner);
    Anim.SetImagePath(ImagePath);
    Anim.QueueImageLoad(PendingLoads);
    Anim.Free;
  end
  else
  begin
    Image := TImageGI.Create(Owner);
    Image.ImageSourcePath := StaticImagePath;
    Image.QueueImageLoad(PendingLoads);
    Image.Free;
  end;
  MapImage := TImageGI.Create(Owner);
  MapImage.ImageSourcePath := MinimapImagePath;
  MapImage.QueueImageLoad(PendingLoads);
  MapImage.Free;
end;
{ @end $68AAB0 }

end.
