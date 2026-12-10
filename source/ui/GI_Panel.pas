unit GI_Panel;

interface

uses EC_BlockPar, GI_MessageLoop, Types;

type
  TPanelScrollModeGI = (panel_scroll_no_redraw = 0, panel_scroll_redraw_panel = 1, panel_scroll_redraw_children = 2, panel_scroll_copy_pixels = 3); // @size 1
  TPanelDragAxisGI = (panel_drag_horizontal = 0, panel_drag_vertical = 1, panel_drag_both = 2); // @size 1

  TPanelGI = class(TObjectGI) // @size 0x13C
  public
    DragScrollingEnabled: Boolean; // @offset 0x120
    ScrollType: TPanelScrollModeGI; // @offset 0x121
    Dragging: Boolean; // @offset 0x122
    LastDragPoint: TPoint; // @offset 0x123
    ScrollChangedCallback: TObjectNotifyEventGI; // @offset $130
    ScrollAxis: TPanelDragAxisGI; // @offset 0x138
    procedure Clear; override; // @addr 0x004AEC2C
    function GetChildAbsolutePosition(LocalPosition: TPoint; ModeW: Boolean): TPoint; override; // @addr 0x004AEC60 @note "Only ModeW children are affected by scrolling."
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x004AF3A0
    procedure ProcessMouseMove(KeyState: Cardinal; Point: TPoint); override; // @addr $4AF12C
    procedure OnMouseEnter; override; // @addr 0x004AF23C
    procedure OnMouseLeave; override; // @addr 0x004AF250
    procedure OnActivate; override; // @addr 0x004AF118
    procedure ProcessRightButtonDown(KeyState: Cardinal; Point: TPoint); override; // @addr $4AF2A8
    procedure ProcessRightButtonUp(KeyState: Cardinal; Point: TPoint); override; // @addr $4AF338
    function ToLocalPoint(Point: TPoint): TPoint; override; // @addr 0x004AECA8
    function ToAbsolutePoint(Point: TPoint): TPoint; override; // @addr 0x004AECD4
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x004AF500
    procedure SetScrollOffset(Offset: TPoint); virtual; // @addr 0x004AED2C @slot 0xC8
    constructor Create(Owner: TObjectGI); // @addr 0x004AEBB8
    destructor Destroy; override; // @addr 0x004AEC04
    procedure SetDragScrollingEnabled(Value: Boolean); // @addr 0x004AED00
    function GetVisibleContentRect: TRect; // @addr 0x004AF004
    procedure ScrollRectIntoView(Rect: TRect); // @addr 0x004AF028
  end;

implementation

uses Classes, EC_Str, GI_Main, GR_Main, SysUtils;


{ @routine $4AEBB8 TPanelGI_Create }
constructor TPanelGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  SkipOwnQueuedDraw := 1;
  DragScrollingEnabled := False;
  ScrollType := panel_scroll_redraw_panel;
end;
{ @end $4AEBB8 }

{ @routine $4AEC04 TPanelGI_Destroy }
destructor TPanelGI.Destroy;
begin
  inherited Destroy;
end;
{ @end $4AEC04 }

{ @routine $4AEC2C TPanelGI_Clear }
procedure TPanelGI.Clear;
begin
  inherited Clear;
  ScrollOffset.X := 0;
  ScrollOffset.Y := 0;
  Dragging := False;
  DragScrollingEnabled := False;
  ScrollType := panel_scroll_redraw_panel;
  ScrollAxis := panel_drag_both;
end;
{ @end $4AEC2C }

{ @routine $4AEC60 TPanelGI_GetChildAbsolutePosition }
function TPanelGI.GetChildAbsolutePosition(LocalPosition: TPoint; ModeW: Boolean): TPoint;
begin
  if not ModeW then
  begin
    Result.X := AbsolutePosition.X + LocalPosition.X;
    Result.Y := AbsolutePosition.Y + LocalPosition.Y;
  end
  else
  begin
    Result.X := AbsolutePosition.X + LocalPosition.X - ScrollOffset.X;
    Result.Y := AbsolutePosition.Y + LocalPosition.Y - ScrollOffset.Y;
  end;
end;
{ @end $4AEC60 }

{ @routine $4AECA8 TPanelGI_ToLocalPoint }
function TPanelGI.ToLocalPoint(Point: TPoint): TPoint;
begin
  Result.X := Point.X - AbsolutePosition.X + ScrollOffset.X;
  Result.Y := Point.Y - AbsolutePosition.Y + ScrollOffset.Y;
end;
{ @end $4AECA8 }

{ @routine $4AECD4 TPanelGI_ToAbsolutePoint }
function TPanelGI.ToAbsolutePoint(Point: TPoint): TPoint;
begin
  Result.X := Point.X + AbsolutePosition.X - ScrollOffset.X;
  Result.Y := Point.Y + AbsolutePosition.Y - ScrollOffset.Y;
end;
{ @end $4AECD4 }

{ @routine $4AED00 TPanelGI_SetDragScrollingEnabled }
procedure TPanelGI.SetDragScrollingEnabled(Value: Boolean);
begin
  if Value = DragScrollingEnabled then Exit;
  DragScrollingEnabled := Value;
  UpdateAbsolutePosition;
  UpdateSubtreeHitBounds;
  Invalidate;
end;
{ @end $4AED00 }

{ @routine $4AED2C TPanelGI_SetScrollOffset }
procedure TPanelGI.SetScrollOffset(Offset: TPoint);
var Child: TObjectGI; Delta: TPoint; DestRect, SourceRect: TRect;
begin
  if (ScrollOffset.X = Offset.X) and (ScrollOffset.Y = Offset.Y) then Exit;
  if ScrollType = panel_scroll_no_redraw then
  begin
    ScrollOffset := Offset;
    UpdateAbsolutePosition;
    UpdateSubtreeHitBounds;
  end
  else if ScrollType = panel_scroll_redraw_panel then
  begin
    ScrollOffset := Offset;
    UpdateAbsolutePosition;
    UpdateSubtreeHitBounds;
    Invalidate;
  end
  else if ScrollType = panel_scroll_redraw_children then
  begin
    MessageLoop.RegionDrawPending := True;
    MessageLoop.InvalidateMouseViewControls;
    Child := FirstChild;
    while Child <> nil do
    begin
      if Child.PositionModeW then Child.Invalidate;
      Child := Child.NextSibling;
    end;
    ScrollOffset := Offset;
    UpdateAbsolutePosition;
    UpdateSubtreeHitBounds;
    Child := FirstChild;
    while Child <> nil do
    begin
      if Child.PositionModeW then Child.Invalidate;
      Child := Child.NextSibling;
    end;
  end
  else if ScrollType = panel_scroll_copy_pixels then
  begin
    Delta.X := ScrollOffset.X - Offset.X;
    Delta.Y := ScrollOffset.Y - Offset.Y;
    if (Abs(Delta.X) > ClientSize.X div 2) or (Abs(Delta.Y) > ClientSize.Y div 2) then
    begin
      ScrollOffset := Offset;
      UpdateAbsolutePosition;
      UpdateSubtreeHitBounds;
      Invalidate;
      Exit;
    end;
    MessageLoop.DrawQueuedUpdateRects;
    ScrollOffset := Offset;
    UpdateAbsolutePosition;
    UpdateSubtreeHitBounds;
    MessageLoop.RootUiObject.InvalidateScrollOverlap(HitTestBounds, Delta, Self);
    DestRect := GetLocalBounds;
    SourceRect := DestRect;
    if Delta.X > 0 then
    begin
      InvalidateRect(Classes.Rect(DestRect.Left, DestRect.Top, DestRect.Left + Delta.X, DestRect.Bottom));
      Inc(DestRect.Left, Delta.X);
      Dec(SourceRect.Right, Delta.X);
    end
    else if Delta.X < 0 then
    begin
      InvalidateRect(Classes.Rect(DestRect.Right + Delta.X, DestRect.Top, DestRect.Right, DestRect.Bottom));
      Inc(DestRect.Right, Delta.X);
      Dec(SourceRect.Left, Delta.X);
    end;
    if Delta.Y > 0 then
    begin
      InvalidateRect(Classes.Rect(DestRect.Left, DestRect.Top, DestRect.Right, DestRect.Top + Delta.Y));
      Inc(DestRect.Top, Delta.Y);
      Dec(SourceRect.Bottom, Delta.Y);
    end
    else if Delta.Y < 0 then
    begin
      InvalidateRect(Classes.Rect(DestRect.Left, DestRect.Bottom + Delta.Y, DestRect.Right, DestRect.Bottom));
      Inc(DestRect.Bottom, Delta.Y);
      Dec(SourceRect.Top, Delta.Y);
    end;
    Ex_OKGR_CopySingleBuf_XY_XY_WORD(ScreenRenderBuffer.GetPixels, ScreenRenderBuffer.PitchBytes,
      DestRect.Left, DestRect.Top, SourceRect.Left, SourceRect.Top,
      SourceRect.Right - SourceRect.Left, SourceRect.Bottom - SourceRect.Top);
  end;
end;
{ @end $4AED2C }

{ @routine $4AF004 TPanelGI_GetVisibleContentRect }
function TPanelGI.GetVisibleContentRect: TRect;
begin
  Result.Left := ScrollOffset.X - OriginPoint.X;
  Result.Top := ScrollOffset.Y - OriginPoint.Y;
  Result.Right := Result.Left + ClientSize.X;
  Result.Bottom := Result.Top + ClientSize.Y;
end;
{ @end $4AF004 }

{ @routine $4AF028 TPanelGI_ScrollRectIntoView }
procedure TPanelGI.ScrollRectIntoView(Rect: TRect);
var Offset: TPoint; Visible: TRect;
begin
  Offset := ScrollOffset;
  Visible := GetVisibleContentRect;
  if Rect.Bottom > Visible.Bottom then
  begin
    Offset.Y := Rect.Bottom - (Visible.Bottom - Visible.Top);
    SetScrollOffset(Offset);
  end;
  Offset := ScrollOffset;
  Visible := GetVisibleContentRect;
  if Rect.Top < Visible.Top then
  begin
    Offset.Y := Rect.Top;
    SetScrollOffset(Offset);
  end;
  Offset := ScrollOffset;
  Visible := GetVisibleContentRect;
  if Rect.Right > Visible.Right then
  begin
    Offset.X := Rect.Right - (Visible.Right - Visible.Left);
    SetScrollOffset(Offset);
  end;
  Offset := ScrollOffset;
  Visible := GetVisibleContentRect;
  if Rect.Left < Visible.Left then
  begin
    Offset.X := Rect.Left;
    SetScrollOffset(Offset);
  end;
end;
{ @end $4AF028 }

{ @routine $4AF118 TPanelGI_OnActivate }
procedure TPanelGI.OnActivate;
begin
  inherited OnActivate;
  Dragging := False;
end;
{ @end $4AF118 }

{ @routine $4AF12C TPanelGI_ProcessMouseMove }
procedure TPanelGI.ProcessMouseMove(KeyState: Cardinal; Point: TPoint);
var X, Y: Integer;
begin
  inherited ProcessMouseMove(KeyState, Point);
  if Dragging <> True then Exit;
  if (Point.X = LastDragPoint.X) and (Point.Y = LastDragPoint.Y) then Exit;
  if MessageLoop.IsCursorImageSelected('Main') then MessageLoop.SetCursorByName('Scroll');
  if (ScrollAxis = panel_drag_horizontal) or (ScrollAxis = panel_drag_both) then X := ScrollOffset.X + LastDragPoint.X - Point.X
  else X := ScrollOffset.X;
  if (ScrollAxis = panel_drag_vertical) or (ScrollAxis = panel_drag_both) then Y := ScrollOffset.Y + LastDragPoint.Y - Point.Y
  else Y := ScrollOffset.Y;
  SetScrollOffset(Classes.Point(X, Y));
  LastDragPoint := Point;
  if Assigned(ScrollChangedCallback) then ScrollChangedCallback(Self);
end;
{ @end $4AF12C }

{ @routine $4AF23C TPanelGI_OnMouseEnter }
procedure TPanelGI.OnMouseEnter;
begin
  inherited OnMouseEnter;
  Dragging := False;
end;
{ @end $4AF23C }

{ @routine $4AF250 TPanelGI_OnMouseLeave }
procedure TPanelGI.OnMouseLeave;
begin
  inherited OnMouseLeave;
  Dragging := False;
  if MessageLoop.IsCursorImageSelected('Scroll') then MessageLoop.SetCursorByName('Main');
end;
{ @end $4AF250 }

{ @routine $4AF2A8 TPanelGI_ProcessRightButtonDown }
procedure TPanelGI.ProcessRightButtonDown(KeyState: Cardinal; Point: TPoint);
begin
  inherited ProcessRightButtonDown(KeyState, Point);
  if not IsOccludedAtPoint(Point) and (DragScrollingEnabled = True) then
  begin
    Dragging := True;
    LastDragPoint := Point;
    if MessageLoop.IsCursorImageSelected('Main') then MessageLoop.SetCursorByName('Scroll');
  end;
end;
{ @end $4AF2A8 }

{ @routine $4AF338 TPanelGI_ProcessRightButtonUp }
procedure TPanelGI.ProcessRightButtonUp(KeyState: Cardinal; Point: TPoint);
begin
  inherited ProcessRightButtonUp(KeyState, Point);
  Dragging := False;
  if MessageLoop.IsCursorImageSelected('Scroll') then MessageLoop.SetCursorByName('Main');
end;
{ @end $4AF338 }

{ @routine $4AF3A0 TPanelGI_LoadFromConfigPath }
procedure TPanelGI.LoadFromConfigPath(const Path: WideString);
var Block: TBlockParEC; Text: WideString;
begin
  inherited LoadFromConfigPath(Path);
  Block := UiStyleConfig.GetBlockByPath(Path);
  if Block.CountParams('CenterWorld') > 0 then
  begin
    Text := Block.GetParam('CenterWorld');
    ScrollOffset.X := StrToInt(ExtractDelimitedPartW(Text, 0, ','));
    ScrollOffset.Y := StrToInt(ExtractDelimitedPartW(Text, 1, ','));
  end;
  if Block.CountParams('MoveWorld') > 0 then DragScrollingEnabled := ParseEnabledNameGI(Block.GetParam('MoveWorld'));
end;
{ @end $4AF3A0 }

{ @routine $4AF500 TPanelGI_LoadFromBlock }
procedure TPanelGI.LoadFromBlock(Block: TBlockParEC);
var Text: WideString;
begin
  inherited LoadFromBlock(Block);
  if Block.CountParams('CenterWorld') > 0 then
  begin
    Text := Block.GetParam('CenterWorld');
    ScrollOffset.X := StrToInt(ExtractDelimitedPartW(Text, 0, ','));
    ScrollOffset.Y := StrToInt(ExtractDelimitedPartW(Text, 1, ','));
  end;
  if Block.CountParams('MoveWorld') > 0 then
    if TrimWideString(Block.GetParam('MoveWorld')) = 'True' then DragScrollingEnabled := True;
  if Block.CountParams('TypeScroll') > 0 then
  begin
    Text := Block.GetParam('TypeScroll');
    if Text = 'Simple' then ScrollType := panel_scroll_no_redraw
    else if Text = 'All' then ScrollType := panel_scroll_redraw_panel
    else if Text = 'Obj' then ScrollType := panel_scroll_redraw_children
    else if Text = 'View' then ScrollType := panel_scroll_copy_pixels;
  end;
end;
{ @end $4AF500 }

end.
