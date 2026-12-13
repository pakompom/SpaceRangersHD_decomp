unit GI_PanelScrollBar;

interface

uses EC_BlockPar, GI_MessageLoop, GI_Panel, GI_ScrollBar, Types;

type
  TPanelScrollBarGI = class(TPanelGI) // @size 0x16C
  public
    HorizontalScrollBar: TScrollBarGI; // @offset 0x140
    VerticalScrollBar: TScrollBarGI; // @offset 0x144
    AutoHorizontalPlacement: Boolean; // @offset 0x148
    AutoVerticalPlacement: Boolean; // @offset 0x149
    HorizontalScrollBarRect: TRect; // @offset 0x14A
    VerticalScrollBarRect: TRect; // @offset 0x15A
    ScrollbarsOutside: Boolean; // @offset 0x16A
    UnlimitedWorld: Boolean; // @offset 0x16B
    procedure Clear; override; // @addr 0x00495000
    procedure SetDepth(NewDepth: Double); override; // @addr 0x00495244
    procedure SetSize(Size: TPoint); override; // @addr 0x004951B0
    procedure SetOrigin(Origin: TPoint); override; // @addr 0x004951D8
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x00495660
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x0049568C
    procedure SetScrollOffset(Offset: TPoint); override; // @addr 0x00495200
    constructor Create(Owner: TObjectGI); // @addr 0x00494E24
    destructor Destroy; override; // @addr 0x00494FAC @note "Frees both scrollbars, including when parented outside this panel."
    procedure SetVerticalScrollBarConfigPath(Path: WideString); // @addr 0x00495030
    procedure SetHorizontalScrollbarEnabled(Value: Boolean); // @addr 0x00495080
    function IsVerticalScrollbarEnabled: Boolean; // @addr $4950A8
    procedure SetVerticalScrollbarEnabled(Value: Boolean); // @addr 0x004950B4
    procedure SetScrollbarsOutside(Value: Boolean); // @addr 0x004950DC @note "The panel retains ownership of scrollbars parented outside it."
    procedure SetUnlimitedWorldEnabled(Value: Boolean); // @addr 0x00495190
    procedure UpdateScrollbarPlacement; // @addr 0x00495288
    procedure UpdateScrollRanges; // @addr 0x00495494 @note "Only active PositionModeW children contribute; scrollbars are excluded."
    procedure ScrollbarPositionChanged(Sender: TObjectGI); // @addr 0x004955A8
    procedure PanelScrollChanged(Sender: TObjectGI); // @addr 0x004955E0 @note "Clamps the panel back to scrollbar positions when UnlimitedWorld is false."
    procedure ScrollbarDestroyed(Sender: TObjectGI); // @addr 0x0049563C
    procedure LoadScrollbarPanelProperties(Block: TBlockParEC); // @addr 0x004956A8
  end;

implementation

uses Classes, EC_Str, EC_Struct, GI_Main, GR_Main;


{ @routine $494E24 TPanelScrollBarGI_Create }
constructor TPanelScrollBarGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  HorizontalScrollBar := TScrollBarGI.Create(Self);
  HorizontalScrollBar.UserValue := -1;
  VerticalScrollBar := TScrollBarGI.Create(Self);
  VerticalScrollBar.UserValue := -1;
  HorizontalScrollBar.DestroyNotify := ScrollbarDestroyed;
  VerticalScrollBar.DestroyNotify := ScrollbarDestroyed;
  HorizontalScrollBar.IsActive := False;
  HorizontalScrollBar.SetOrientation(scroll_axis_horizontal);
  HorizontalScrollBar.SetKindCalcMode(1);
  VerticalScrollBar.IsActive := False;
  VerticalScrollBar.SetOrientation(scroll_axis_vertical);
  VerticalScrollBar.SetKindCalcMode(1);
  HorizontalScrollBar.SetDepth(-1E30);
  VerticalScrollBar.SetDepth(-1E30);
  HorizontalScrollBar.PositionChangedCallback := ScrollbarPositionChanged;
  VerticalScrollBar.PositionChangedCallback := ScrollbarPositionChanged;
  AutoHorizontalPlacement := True;
  AutoVerticalPlacement := True;
  ScrollbarsOutside := False;
  UnlimitedWorld := True;
  ScrollChangedCallback := PanelScrollChanged;
end;
{ @end $494E24 }

{ @routine $494FAC TPanelScrollBarGI_Destroy }
destructor TPanelScrollBarGI.Destroy;
begin
  if HorizontalScrollBar <> nil then
  begin
    HorizontalScrollBar.Free;
    HorizontalScrollBar := nil;
  end;
  if VerticalScrollBar <> nil then
  begin
    VerticalScrollBar.Free;
    VerticalScrollBar := nil;
  end;
  inherited Destroy;
end;
{ @end $494FAC }

{ @routine $495000 TPanelScrollBarGI_Clear }
procedure TPanelScrollBarGI.Clear;
begin
  inherited Clear;
  if (HorizontalScrollBar <> nil) and (VerticalScrollBar <> nil) then SetScrollbarsOutside(False);
  UnlimitedWorld := True;
end;
{ @end $495000 }

{ @routine $495030 TPanelScrollBarGI_SetVerticalScrollBarConfigPath }
procedure TPanelScrollBarGI.SetVerticalScrollBarConfigPath(Path: WideString);
begin
  VerticalScrollBar.Style := Path;
end;
{ @end $495030 }

{ @routine $495080 TPanelScrollBarGI_SetHorizontalScrollbarEnabled }
procedure TPanelScrollBarGI.SetHorizontalScrollbarEnabled(Value: Boolean);
begin
  HorizontalScrollBar.IsActive := Value;
  if Value = True then HorizontalScrollBar.UpdateSizeForOrientation;
end;
{ @end $495080 }

{ @routine $4950A8 TPanelScrollBarGI_IsVerticalScrollbarEnabled }
function TPanelScrollBarGI.IsVerticalScrollbarEnabled: Boolean;
begin
  Result := VerticalScrollBar.Active;
end;
{ @end $4950A8 }

{ @routine $4950B4 TPanelScrollBarGI_SetVerticalScrollbarEnabled }
procedure TPanelScrollBarGI.SetVerticalScrollbarEnabled(Value: Boolean);
begin
  VerticalScrollBar.IsActive := Value;
  if Value = True then VerticalScrollBar.UpdateSizeForOrientation;
end;
{ @end $4950B4 }

{ @routine $4950DC TPanelScrollBarGI_SetScrollbarsOutside }
procedure TPanelScrollBarGI.SetScrollbarsOutside(Value: Boolean);
begin
  if Value = ScrollbarsOutside then Exit;
  ScrollbarsOutside := Value;
  if not ScrollbarsOutside then
  begin
    HorizontalScrollBar.Reparent(Self);
    VerticalScrollBar.Reparent(Self);
    HorizontalScrollBar.SetDepth(-1E30);
    VerticalScrollBar.SetDepth(-1E30);
  end
  else
  begin
    HorizontalScrollBar.Reparent(Parent);
    VerticalScrollBar.Reparent(Parent);
    HorizontalScrollBar.SetDepth(Depth);
    VerticalScrollBar.SetDepth(Depth);
  end;
  UpdateScrollbarPlacement;
  Invalidate;
end;
{ @end $4950DC }

{ @routine $495190 TPanelScrollBarGI_SetUnlimitedWorldEnabled }
procedure TPanelScrollBarGI.SetUnlimitedWorldEnabled(Value: Boolean);
begin
  if Value = UnlimitedWorld then Exit;
  UnlimitedWorld := Value;
  Invalidate;
end;
{ @end $495190 }

{ @routine $4951B0 TPanelScrollBarGI_SetSize }
procedure TPanelScrollBarGI.SetSize(Size: TPoint);
begin
  inherited SetSize(Size);
  UpdateScrollbarPlacement;
end;
{ @end $4951B0 }

{ @routine $4951D8 TPanelScrollBarGI_SetOrigin }
procedure TPanelScrollBarGI.SetOrigin(Origin: TPoint);
begin
  inherited SetOrigin(Origin);
  UpdateScrollbarPlacement;
end;
{ @end $4951D8 }

{ @routine $495200 TPanelScrollBarGI_SetScrollOffset }
procedure TPanelScrollBarGI.SetScrollOffset(Offset: TPoint);
begin
  inherited SetScrollOffset(Offset);
  if HorizontalScrollBar <> nil then HorizontalScrollBar.SetPositionInternal(ScrollOffset.X);
  if VerticalScrollBar <> nil then VerticalScrollBar.SetPositionInternal(ScrollOffset.Y);
end;
{ @end $495200 }

{ @routine $495244 TPanelScrollBarGI_SetDepth }
procedure TPanelScrollBarGI.SetDepth(NewDepth: Double);
begin
  inherited SetDepth(NewDepth);
  if not ScrollbarsOutside then Exit;
  HorizontalScrollBar.SetDepth(NewDepth);
  VerticalScrollBar.SetDepth(NewDepth);
end;
{ @end $495244 }

{ @routine $495288 TPanelScrollBarGI_UpdateScrollbarPlacement }
procedure TPanelScrollBarGI.UpdateScrollbarPlacement;
begin
  if not ScrollbarsOutside then
  begin
    if AutoHorizontalPlacement then
    begin
      HorizontalScrollBar.Pos := Classes.Point(0, ClientSize.Y - HorizontalScrollBar.ClientSize.Y);
      HorizontalScrollBar.ObjectSize := Classes.Point(ClientSize.X - VerticalScrollBar.ClientSize.X, HorizontalScrollBar.ClientSize.Y);
    end
    else
    begin
      HorizontalScrollBar.Pos := HorizontalScrollBarRect.TopLeft;
      HorizontalScrollBar.ObjectSize := SubtractPoints(HorizontalScrollBarRect.BottomRight, HorizontalScrollBarRect.TopLeft);
    end;
    if AutoVerticalPlacement then
    begin
      VerticalScrollBar.Pos := Classes.Point(ClientSize.X - VerticalScrollBar.ClientSize.X, 0);
      VerticalScrollBar.ObjectSize := Classes.Point(VerticalScrollBar.ClientSize.X, ClientSize.Y - HorizontalScrollBar.ClientSize.Y);
    end
    else
    begin
      VerticalScrollBar.Pos := VerticalScrollBarRect.TopLeft;
      VerticalScrollBar.ObjectSize := SubtractPoints(VerticalScrollBarRect.BottomRight, VerticalScrollBarRect.TopLeft);
    end;
  end
  else
  begin
    if AutoHorizontalPlacement then
    begin
      HorizontalScrollBar.Pos := Classes.Point(LocalPosition.X, LocalPosition.Y + ClientSize.Y);
      HorizontalScrollBar.ObjectSize := Classes.Point(ClientSize.X, HorizontalScrollBar.ClientSize.Y);
    end
    else
    begin
      HorizontalScrollBar.Pos := HorizontalScrollBarRect.TopLeft;
      HorizontalScrollBar.ObjectSize := SubtractPoints(HorizontalScrollBarRect.BottomRight, HorizontalScrollBarRect.TopLeft);
    end;
    if AutoVerticalPlacement then
    begin
      VerticalScrollBar.Pos := Classes.Point(LocalPosition.X + ClientSize.X, LocalPosition.Y);
      VerticalScrollBar.ObjectSize := Classes.Point(VerticalScrollBar.ClientSize.X, ClientSize.Y);
    end
    else
    begin
      VerticalScrollBar.Pos := VerticalScrollBarRect.TopLeft;
      VerticalScrollBar.ObjectSize := SubtractPoints(VerticalScrollBarRect.BottomRight, VerticalScrollBarRect.TopLeft);
    end;
  end;
end;
{ @end $495288 }

{ @routine $495494 TPanelScrollBarGI_UpdateScrollRanges }
procedure TPanelScrollBarGI.UpdateScrollRanges;
var Child: TObjectGI; Bounds, ChildBounds: TRect;
begin
  if not Active then Exit;
  Bounds.Left := $7FFFFFF0;
  Bounds.Top := $7FFFFFF0;
  Bounds.Right := -$7FFFFFF0;
  Bounds.Bottom := -$7FFFFFF0;
  Child := FirstChild;
  while Child <> nil do
  begin
    if (Child <> HorizontalScrollBar) and (Child <> VerticalScrollBar) and
      (Child.PositionModeW = True) and (Child.Active = True) then
    begin
      ChildBounds := Child.GetLocalBounds;
      if ChildBounds.Left < Bounds.Left then Bounds.Left := ChildBounds.Left;
      if ChildBounds.Top < Bounds.Top then Bounds.Top := ChildBounds.Top;
      if ChildBounds.Right > Bounds.Right then Bounds.Right := ChildBounds.Right;
      if ChildBounds.Bottom > Bounds.Bottom then Bounds.Bottom := ChildBounds.Bottom;
    end;
    Child := Child.NextSibling;
  end;
  if HorizontalScrollBar <> nil then
  begin
    HorizontalScrollBar.SetRange(Bounds.Left, Bounds.Right - 1);
    HorizontalScrollBar.SetPageSize(ClientSize.X);
    HorizontalScrollBar.SetPositionInternal(ScrollOffset.X);
  end;
  if VerticalScrollBar <> nil then
  begin
    VerticalScrollBar.SetRange(Bounds.Top, Bounds.Bottom - 1);
    VerticalScrollBar.SetPageSize(ClientSize.Y);
    VerticalScrollBar.SetPositionInternal(ScrollOffset.Y);
  end;
end;
{ @end $495494 }

{ @routine $4955A8 TPanelScrollBarGI_ScrollbarPositionChanged }
procedure TPanelScrollBarGI.ScrollbarPositionChanged(Sender: TObjectGI);
begin
  SetScrollOffset(Classes.Point(HorizontalScrollBar.Position, VerticalScrollBar.Position));
end;
{ @end $4955A8 }

{ @routine $4955E0 TPanelScrollBarGI_PanelScrollChanged }
procedure TPanelScrollBarGI.PanelScrollChanged(Sender: TObjectGI);
begin
  HorizontalScrollBar.SetPositionInternal(ScrollOffset.X);
  VerticalScrollBar.SetPositionInternal(ScrollOffset.Y);
  if not UnlimitedWorld then SetScrollOffset(Classes.Point(HorizontalScrollBar.Position, VerticalScrollBar.Position));
end;
{ @end $4955E0 }

{ @routine $49563C TPanelScrollBarGI_ScrollbarDestroyed }
procedure TPanelScrollBarGI.ScrollbarDestroyed(Sender: TObjectGI);
begin
  if HorizontalScrollBar = Sender then HorizontalScrollBar := nil;
  if VerticalScrollBar = Sender then VerticalScrollBar := nil;
end;
{ @end $49563C }

{ @routine $495660 TPanelScrollBarGI_LoadFromConfigPath }
procedure TPanelScrollBarGI.LoadFromConfigPath(const Path: WideString);
begin
  inherited LoadFromConfigPath(Path);
  LoadScrollbarPanelProperties(UiStyleConfig.GetBlockByPath(Path));
end;
{ @end $495660 }

{ @routine $49568C TPanelScrollBarGI_LoadFromBlock }
procedure TPanelScrollBarGI.LoadFromBlock(Block: TBlockParEC);
begin
  inherited LoadFromBlock(Block);
  LoadScrollbarPanelProperties(Block);
end;
{ @end $49568C }

{ @routine $4956A8 TPanelScrollBarGI_LoadScrollbarPanelProperties }
procedure TPanelScrollBarGI.LoadScrollbarPanelProperties(Block: TBlockParEC);
begin
  if Block.CountParams('StyleBarX') > 0 then HorizontalScrollBar.Style := Block.GetParam('StyleBarX');
  if Block.CountParams('StyleBarY') > 0 then VerticalScrollBar.Style := Block.GetParam('StyleBarY');
  if Block.CountParams('ActiveBarX') > 0 then
  begin
    if Block.GetParam('ActiveBarX') = 'True' then SetHorizontalScrollbarEnabled(True)
    else SetHorizontalScrollbarEnabled(False);
  end;
  if Block.CountParams('ActiveBarY') > 0 then
  begin
    if Block.GetParam('ActiveBarY') = 'True' then SetVerticalScrollbarEnabled(True)
    else SetVerticalScrollbarEnabled(False);
  end;
  if Block.CountParams('ExternalSB') > 0 then
  begin
    if TrimWideString(Block.GetParam('ExternalSB')) = 'True' then SetScrollbarsOutside(True)
    else SetScrollbarsOutside(False);
  end;
  if Block.CountParams('UnlimitedWorld') > 0 then
  begin
    if TrimWideString(Block.GetParam('UnlimitedWorld')) = 'True' then SetUnlimitedWorldEnabled(True)
    else SetUnlimitedWorldEnabled(False);
  end;
  if Block.CountParams('PosAutoBarX') > 0 then AutoHorizontalPlacement := ParseEnabledNameGI(Block.GetParam('PosAutoBarX'));
  if Block.CountParams('PosAutoBarY') > 0 then AutoVerticalPlacement := ParseEnabledNameGI(Block.GetParam('PosAutoBarY'));
  if Block.CountParams('RectBarX') > 0 then HorizontalScrollBarRect := GetRectGI(Block.GetParam('RectBarX'));
  if Block.CountParams('RectBarY') > 0 then VerticalScrollBarRect := GetRectGI(Block.GetParam('RectBarY'));
  UpdateScrollbarPlacement;
  UpdateScrollRanges;
end;
{ @end $4956A8 }

end.
