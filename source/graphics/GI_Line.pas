unit GI_Line;

interface

uses EC_BlockPar, GI_MessageLoop, Types;

type
  TLineGI = class(TObjectGI) // @size 0x124
  public
    Color: Cardinal; // @offset 0x120
    procedure Clear; override; // @addr 0x0048294C
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x00482994
    procedure Draw(ClipRect: TRect); override; // @addr 0x00482A54
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x004829C0
    constructor Create(Owner: TObjectGI); // @addr 0x004828D4
    destructor Destroy; override; // @addr 0x00482924
    procedure SetColor(Value: Cardinal); // @addr 0x00482974
    procedure LoadLineProperties(Block: TBlockParEC); // @addr 0x004829DC
  end;

implementation

uses GlobalsV, Classes, GI_Main, GR_DX, GR_Main;

{ @routine $4828D4 TLineGI_Create }
constructor TLineGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  Color := CurrentPixelFormat.PackRgbBytes(255, 255, 255);
end;
{ @end $4828D4 }

{ @routine $482924 TLineGI_Destroy }
destructor TLineGI.Destroy;
begin
  inherited Destroy;
end;
{ @end $482924 }

{ @routine $48294C TLineGI_Clear }
procedure TLineGI.Clear;
begin
  Color := CurrentPixelFormat.PackRgbBytes(255, 255, 255);
  inherited Clear;
end;
{ @end $48294C }

{ @routine $482974 TLineGI_SetColor }
procedure TLineGI.SetColor(Value: Cardinal);
begin
  if Color = Value then Exit;
  Color := Value;
  Invalidate;
end;
{ @end $482974 }

{ @routine $482994 TLineGI_LoadFromConfigPath }
procedure TLineGI.LoadFromConfigPath(const Path: WideString);
var Block: TBlockParEC;
begin
  inherited LoadFromConfigPath(Path);
  Block := UiStyleConfig.GetBlockByPath(Path);
  LoadLineProperties(Block);
end;
{ @end $482994 }

{ @routine $4829C0 TLineGI_LoadFromBlock }
procedure TLineGI.LoadFromBlock(Block: TBlockParEC);
begin
  inherited LoadFromBlock(Block);
  LoadLineProperties(Block);
end;
{ @end $4829C0 }

{ @routine $4829DC TLineGI_LoadLineProperties }
procedure TLineGI.LoadLineProperties(Block: TBlockParEC);
begin
  if Block.CountParams('Color') > 0 then Color := GetColorGI(Block.GetParam('Color'));
end;
{ @end $4829DC }

{ @routine $482A54 TLineGI_Draw }
procedure TLineGI.Draw(ClipRect: TRect);
begin
  if HardwareRenderingEnabled then
    DrawAlphaLine(HitTestBounds.Left, HitTestBounds.Top, HitTestBounds.Right - 1,
      HitTestBounds.Bottom - 1, Color565ToArgb(Color), 255, @ClipRect)
  else
    ScreenRenderBuffer.DrawLine16Clipped(Classes.Point(HitTestBounds.Left, HitTestBounds.Top),
      Classes.Point(HitTestBounds.Right - 1, HitTestBounds.Bottom - 1), Color, ClipRect);
end;
{ @end $482A54 }

end.
