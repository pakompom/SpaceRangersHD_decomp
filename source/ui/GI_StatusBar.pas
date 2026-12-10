unit GI_StatusBar;

interface

uses EC_BlockPar, GI_Image, GI_MessageLoop, GI_Panel, Types;

type
  TStatusBarGI = class(TPanelGI) // @size 0x164
  public
    Minimum: Double; // @offset 0x140
    Maximum: Double; // @offset 0x148
    Value: Double; // @offset 0x150
    LeftImage: TImageGI; // @offset 0x158
    CenterImage: TImageGI; // @offset 0x15C
    RightImage: TImageGI; // @offset 0x160
    procedure Clear; override; // @addr 0x0049C7A4 @note "Preserves Value; resets the range to 0..100."
    procedure SetSize(Size: TPoint); override; // @addr 0x0049C8C4
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x0049CB84
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x0049CBB0
    constructor Create(Owner: TObjectGI); // @addr 0x0049C644
    destructor Destroy; override; // @addr 0x0049C75C
    procedure SetRange(MinValue: Double; MaxValue: Double); // @addr 0x0049C7CC @note "If MinValue exceeds MaxValue, lowers MinValue to MaxValue. Does not clamp the stored Value."
    procedure SetValue(NewValue: Double); // @addr 0x0049C844
    procedure UpdateImageLayout; // @addr 0x0049C8F4
    procedure LoadStatusProperties(Block: TBlockParEC); // @addr 0x0049CBCC
  end;

implementation

uses GR_Main, Classes, EC_Str, GI_Main;

{ @routine $49C644 TStatusBarGI_Create }
constructor TStatusBarGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  LeftImage := TImageGI.Create(Self);
  CenterImage := TImageGI.Create(Self);
  RightImage := TImageGI.Create(Self);
  LeftImage.SetDepth(1);
  LeftImage.KindX := image_x_left;
  LeftImage.KindY := image_y_center;
  CenterImage.SetDepth(1);
  CenterImage.KindX := image_x_tile_left;
  CenterImage.KindY := image_y_center;
  RightImage.SetDepth(1);
  RightImage.KindX := image_x_left;
  RightImage.KindY := image_y_center;
  Minimum := 0;
  Maximum := 100;
end;
{ @end $49C644 }

{ @routine $49C75C TStatusBarGI_Destroy }
destructor TStatusBarGI.Destroy;
begin
  LeftImage.Free;
  CenterImage.Free;
  RightImage.Free;
  inherited Destroy;
end;
{ @end $49C75C }

{ @routine $49C7A4 TStatusBarGI_Clear }
procedure TStatusBarGI.Clear;
begin
  Minimum := 0;
  Maximum := 100;
  inherited Clear;
end;
{ @end $49C7A4 }

{ @routine $49C7CC TStatusBarGI_SetRange }
procedure TStatusBarGI.SetRange(MinValue, MaxValue: Double);
begin
  if MinValue > MaxValue then MinValue := MaxValue;
  if (MinValue <> Minimum) or (MaxValue <> Maximum) then
  begin
    Minimum := MinValue;
    Maximum := MaxValue;
    UpdateImageLayout;
    Invalidate;
  end;
end;
{ @end $49C7CC }

{ @routine $49C844 TStatusBarGI_SetValue }
procedure TStatusBarGI.SetValue(NewValue: Double);
begin
  if NewValue < Minimum then NewValue := Minimum;
  if NewValue > Maximum then NewValue := Maximum;
  if NewValue <> Value then
  begin
    Value := NewValue;
    UpdateImageLayout;
    Invalidate;
  end;
end;
{ @end $49C844 }

{ @routine $49C8C4 TStatusBarGI_SetSize }
procedure TStatusBarGI.SetSize(Size: TPoint);
begin
  inherited SetSize(Size);
  UpdateImageLayout;
  Invalidate;
end;
{ @end $49C8C4 }

{ @routine $49C8F4 TStatusBarGI_UpdateImageLayout }
procedure TStatusBarGI.UpdateImageLayout;
var Width: Integer;
begin
  if Maximum - Minimum = 0 then Width := 0
  else Width := Round((Value - Minimum) / (Maximum - Minimum) * ClientSize.X);
  if Minimum = Value then
  begin
    LeftImage.ObjectSize := Classes.Point(0, ClientSize.Y);
    CenterImage.ObjectSize := Classes.Point(0, ClientSize.Y);
    RightImage.ObjectSize := Classes.Point(0, ClientSize.Y);
  end
  else if LeftImage.GetContentSize.X + RightImage.GetContentSize.X >= Width then
  begin
    LeftImage.ObjectSize := Classes.Point(LeftImage.GetContentSize.X, ClientSize.Y);
    CenterImage.ObjectSize := Classes.Point(0, ClientSize.Y);
    RightImage.ObjectSize := Classes.Point(RightImage.GetContentSize.X, ClientSize.Y);
    LeftImage.Pos := Classes.Point(0, 0);
    CenterImage.Pos := Classes.Point(LeftImage.ClientSize.X, 0);
    RightImage.Pos := Classes.Point(LeftImage.ClientSize.X, 0);
  end
  else
  begin
    LeftImage.ObjectSize := Classes.Point(LeftImage.GetContentSize.X, ClientSize.Y);
    CenterImage.ObjectSize := Classes.Point(Width - LeftImage.ClientSize.X - RightImage.ClientSize.X, ClientSize.Y);
    RightImage.ObjectSize := Classes.Point(RightImage.GetContentSize.X, ClientSize.Y);
    LeftImage.Pos := Classes.Point(0, 0);
    CenterImage.Pos := Classes.Point(LeftImage.ClientSize.X, 0);
    RightImage.Pos := Classes.Point(LeftImage.ClientSize.X + CenterImage.ClientSize.X, 0);
    CenterImage.KindX := image_x_tile_left;
  end;
end;
{ @end $49C8F4 }

{ @routine $49CB84 TStatusBarGI_LoadFromConfigPath }
procedure TStatusBarGI.LoadFromConfigPath(const Path: WideString);
begin
  inherited LoadFromConfigPath(Path);
  LoadStatusProperties(UiStyleConfig.GetBlockByPath(Path));
end;
{ @end $49CB84 }

{ @routine $49CBB0 TStatusBarGI_LoadFromBlock }
procedure TStatusBarGI.LoadFromBlock(Block: TBlockParEC);
begin
  inherited LoadFromBlock(Block);
  LoadStatusProperties(Block);
end;
{ @end $49CBB0 }

{ @routine $49CBCC TStatusBarGI_LoadStatusProperties }
procedure TStatusBarGI.LoadStatusProperties(Block: TBlockParEC);
begin
  if Block.CountParams('ImageLeft') > 0 then LeftImage.ImageSourcePath := Block.GetParam('ImageLeft');
  if Block.CountParams('ImageMiddle') > 0 then CenterImage.ImageSourcePath := Block.GetParam('ImageMiddle');
  if Block.CountParams('ImageRight') > 0 then RightImage.ImageSourcePath := Block.GetParam('ImageRight');
  if (Block.CountParams('Min') > 0) and (Block.CountParams('Max') > 0) then
    SetRange(ExtractDecimalToSingleW(Block.GetParam('Min')), ExtractDecimalToSingleW(Block.GetParam('Max')));
  if Block.CountParams('Cur') > 0 then SetValue(ExtractDecimalToSingleW(Block.GetParam('Cur')));
  UpdateImageLayout;
end;
{ @end $49CBCC }

end.
