unit GI_ShrLight;

interface

uses EC_BlockPar, GI_MessageLoop, GR_GraphBuf, Types;

type
  TShrLightKindGI = (light_uniform=0, light_masked=1); // @size $01
  TShrLightGI = class(TObjectGI) // @size $138
  public
    Kind: TShrLightKindGI; // @offset $120
    LightShift: Integer; // @offset $124
    LightBuffer: TGraphBufGR; // @offset $128 Owned grayscale mask when Kind=light_masked.
    Gap12C: array[0..11] of Byte; { @offset 300 }
    procedure Clear; override; // @addr $481C80
    procedure SetSize(Size: TPoint); override; // @addr $481D44
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr $481D8C
    procedure Draw(ClipRect: TRect); override; // @addr $481EF0
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr $481DB8
    constructor Create(Owner: TObjectGI); // @addr $481BFC
    destructor Destroy; override; // @addr $481C44
    procedure SetKind(Value: TShrLightKindGI); // @addr $481CB4
    procedure SetLightShift(Value: Integer); // @addr $481D24
    procedure LoadLightProperties(Block: TBlockParEC); // @addr $481DD4
  end;

implementation

uses GlobalsV, EC_Mem, GR_DX, GR_Main, SysUtils;

{ @routine $481BFC TShrLightGI_Create }
constructor TShrLightGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  Kind := light_uniform;
  LightShift := 1;
end;
{ @end $481BFC }

{ @routine $481C44 TShrLightGI_Destroy }
destructor TShrLightGI.Destroy;
begin
  if LightBuffer <> nil then
  begin
    LightBuffer.Free;
    LightBuffer := nil;
  end;
  inherited Destroy;
end;
{ @end $481C44 }

{ @routine $481C80 TShrLightGI_Clear }
procedure TShrLightGI.Clear;
begin
  if LightBuffer <> nil then
  begin
    LightBuffer.Free;
    LightBuffer := nil;
  end;
  Kind := light_uniform;
  LightShift := 1;
  inherited Clear;
end;
{ @end $481C80 }

{ @routine $481CB4 TShrLightGI_SetKind }
procedure TShrLightGI.SetKind(Value: TShrLightKindGI);
begin
  if Kind = Value then Exit;
  Kind := Value;
  if Kind = light_masked then
  begin
    LightBuffer := TGraphBufGR.Create(False);
    LightBuffer.AllocateGrayscale(ClientSize.X, ClientSize.Y);
    LightBuffer.FillPixels(0);
  end
  else if LightBuffer <> nil then
  begin
    LightBuffer.Free;
    LightBuffer := nil;
  end;
  Invalidate;
end;
{ @end $481CB4 }

{ @routine $481D24 TShrLightGI_SetLightShift }
procedure TShrLightGI.SetLightShift(Value: Integer);
begin
  if LightShift = Value then Exit;
  LightShift := Value;
  Invalidate;
end;
{ @end $481D24 }

{ @routine $481D44 TShrLightGI_SetSize }
procedure TShrLightGI.SetSize(Size: TPoint);
begin
  inherited SetSize(Size);
  if Kind <> light_masked then Exit;
  LightBuffer.AllocateGrayscale(Size.X, Size.Y);
  LightBuffer.FillPixels(0);
end;
{ @end $481D44 }

{ @routine $481D8C TShrLightGI_LoadFromConfigPath }
procedure TShrLightGI.LoadFromConfigPath(const Path: WideString);
begin
  inherited LoadFromConfigPath(Path);
  LoadLightProperties(UiStyleConfig.GetBlockByPath(Path));
end;
{ @end $481D8C }

{ @routine $481DB8 TShrLightGI_LoadFromBlock }
procedure TShrLightGI.LoadFromBlock(Block: TBlockParEC);
begin
  inherited LoadFromBlock(Block);
  LoadLightProperties(Block);
end;
{ @end $481DB8 }

{ @routine $481DD4 TShrLightGI_LoadLightProperties }
procedure TShrLightGI.LoadLightProperties(Block: TBlockParEC);
var Text: WideString;
begin
  if Block.CountParams('ShrLight') > 0 then
    SetLightShift(StrToInt(Block.GetParam('ShrLight')));
  if Block.CountParams('Kind') > 0 then
  begin
    Text := Block.GetParam('Kind');
    if Text = 'All' then SetKind(light_uniform)
    else if Text = 'Buf' then SetKind(light_masked);
  end;
end;
{ @end $481DD4 }

{ @routine $481EF0 TShrLightGI_Draw }
procedure TShrLightGI.Draw(ClipRect: TRect);
var Alpha: Integer;
begin
  if HardwareRenderingEnabled then
  begin
    Alpha := 255;
    if LightShift = 2 then Alpha := 128
    else if LightShift = 0 then Exit
    else if LightShift = -2 then Alpha := 64
    else AppendLogLineThreadSafe('FShrLight=' + IntToStr(LightShift));
    if Kind = light_masked then
      DrawColoredRect(0, 0, GameScreenWidth, GameScreenHeight, 0, Alpha, True, @ClipRect)
    else if Kind = light_uniform then
      DrawColoredRect(0, 0, GameScreenWidth, GameScreenHeight, 0, Alpha, True, @ClipRect);
  end
  else if Kind = light_masked then
    Ex_OKGR_ShrLightMask_16(AddPointerOffset(ScreenRenderBuffer.GetPixels,
      ScreenRenderBuffer.PitchBytes * ClipRect.Top + ClipRect.Left * 2), ScreenRenderBuffer.PitchBytes,
      AddPointerOffset(LightBuffer.GetPixels,
        (ClipRect.Top - HitTestBounds.Top) * LightBuffer.PitchBytes + (ClipRect.Left - HitTestBounds.Left)),
      LightBuffer.PitchBytes, ClipRect.Right - ClipRect.Left, ClipRect.Bottom - ClipRect.Top)
  else if Kind = light_uniform then ScreenRenderBuffer.ShiftLight16(LightShift, ClipRect);
end;
{ @end $481EF0 }

end.
