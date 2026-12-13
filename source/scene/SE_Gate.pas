unit SE_Gate;

interface

uses SE_Space, Types, Classes, EC_BlockPar, GI_MessageLoop, GI_RotateImageGAI, GI_Label;

type
  {$Z4}
  TGateState = (gate_closed, gate_opening, gate_open, gate_closing); // @size $04
  TGateSE = class(TObjectSE) // @size $74
  public
    FAngle: Byte; // @offset $4C
    State: TGateState; // @offset $50
    StateStep: Integer; // @offset $54
    LabelText: WideString; // @offset $58
    Image: TRotateImageGaiGI; // @offset $5C
    TextLabel: TLabelGI; // @offset $60
    TextRed: Single; // @offset $64
    TextGreen: Single; // @offset $68
    TextBlue: Single; // @offset $6C
    TickCount: Integer; // @offset $70

    constructor Create(GraphKey: WideString; UnusedPosition: TPoint); // @addr $4C8BEC
    destructor Destroy; override; // @addr $4C8C90
    procedure AttachToSpace(ASpace: TSpaceSE); override; // @addr $4C8CB8
    procedure DetachFromSpace; override; // @addr $4C8ED8
    procedure SetSize(Value: TPoint); override; // @addr $4C8F24
    procedure Advance; override; // @addr $4C9294
    procedure LoadTemplate(Block: TBlockParEC); override; // @addr $4C92C0
    procedure ApplyConfig(Block: TBlockParEC); override; // @addr $4C92C8
    procedure QueueImageLoad(PendingLoads: TList; Owner: TObjectGI); override; // @addr $4C92D0
    procedure Open; // @addr $4C8FC0 Starts opening a closed gate.
    procedure Close; // @addr $4C8FEC Starts closing an open gate.
    procedure SetState(Value: TGateState); // @addr $4C9018 Resets StateStep and rebuilds attached graphics.
    procedure RebuildStateGraphics; // @addr $4C9038
    procedure AdvanceAnimation(UnusedTimer: Pointer; UnusedData: Integer); // @addr $4C91F8 Both native callers pass nil, 0; timer payload is unused.
    function GetAngle: Byte; override; // @addr $4C8F50
    procedure SetAngle(Value: Byte); override; // @addr $4C8F58
    function GetText: WideString; override; // @addr $4C8F7C
    procedure SetText(const Value: WideString); override; // @addr $4C8F90
  end;
  TGateEffectSE = class(TObjectSE) // @size $5C
  public
    FAngle: Byte; // @offset $4C
    StateStep: Integer; // @offset $50
    Image: TRotateImageGaiGI; // @offset $54
    TickCount: Integer; // @offset $58
    procedure AttachToSpace(ASpace: TSpaceSE); override; // @addr $4C9384
    procedure DetachFromSpace; override; // @addr $4C94BC
    function GetAngle: Byte; override; // @addr $4C951C
    procedure SetAngle(Value: Byte); override; // @addr $4C9524
    procedure Advance; override; // @addr $4C95B4
    procedure SetSize(Value: TPoint); override; // @addr $4C94F0
    procedure LoadTemplate(Block: TBlockParEC); override; // @addr $4C95E0
    procedure ApplyConfig(Block: TBlockParEC); override; // @addr $4C95E8
    procedure QueueImageLoad(PendingLoads: TList; Owner: TObjectGI); override; // @addr $4C95F0
    constructor Create(GraphKey: WideString; UnusedPosition: TPoint); // @addr $4C92D4
    destructor Destroy; override; // @addr $4C935C
    procedure RebuildStateGraphics; // @addr $4C9548
    procedure AdvanceAnimation(UnusedTimer: Pointer; UnusedData: Integer); // @addr $4C957C Both native callers pass nil, 0; timer payload is unused.
  end;

implementation

uses GI_Main, Math, GR_Main, GR_GraphBuf, GlobalsV;

{ @routine $4C8BEC TGateSE_Create }
constructor TGateSE.Create(GraphKey: WideString; UnusedPosition: TPoint);
begin
  inherited Create(GraphKey, UnusedPosition);
  State := gate_closed;
  TextRed := 1;
  TextGreen := 1;
  TextBlue := 1;
end;
{ @end $4C8BEC }

{ @routine $4C8C90 TGateSE_Destroy }
destructor TGateSE.Destroy;
begin
  inherited Destroy;
end;
{ @end $4C8C90 }

{ @routine $4C8CB8 TGateSE_AttachToSpace }
procedure TGateSE.AttachToSpace(ASpace: TSpaceSE);
var
  ImageSize: Integer;
begin
  if IsAttachedToSpace then Exit;
  ConfigureLoopSound('Gate');
  ConfigureRandomSound('Gate');
  inherited AttachToSpace(ASpace);
  TickCount := 0;
  Image := TRotateImageGaiGI.Create(Space.MapPanel);
  Image.World := True;
  Image.SetDepthByName(DepthExpression);
  Image.Pos := Classes.Point(Round(Position.X), Round(Position.Y));
  Image.SetAngle(FAngle + 128);
  Image.SetAlpha(255);
  ImageSize := GiScalePixels(Min(200, Size.X));
  Image.SetImage('Bm.Gate2.00?NoConvertPF', Classes.Point(ImageSize, ImageSize), Classes.Point(ImageSize div 2, ImageSize div 2));
  TextLabel := TLabelGI.Create(Space.MapPanel);
  TextLabel.IsActive := False;
  TextLabel.SetFontName(NormalFontName);
  TextLabel.World := True;
  TextLabel.SetDepthByName(DepthExpression);
  TextLabel.ObjectSize := Classes.Point(150, 20);
  TextLabel.Pos := Classes.Point(Round(Position.X - TextLabel.ClientSize.X / 2), Round(Position.Y + 50 + ImageSize div 2 - 40));
  TextLabel.Text := LabelText;
  TextLabel.SetWordWrapEnabled(False);
  TextLabel.SetTextAlignX(text_x_center);
  TextLabel.SetTextAlignY(text_y_fit_height);
  RebuildStateGraphics;
end;
{ @end $4C8CB8 }

{ @routine $4C8ED8 TGateSE_DetachFromSpace }
procedure TGateSE.DetachFromSpace;
begin
  if IsAttachedToSpace then
  begin
    Image.IsActive := False;
    Image.Free;
    Image := nil;
    if TextLabel <> nil then
    begin
      TextLabel.IsActive := False;
      TextLabel.Free;
      TextLabel := nil;
    end;
    inherited DetachFromSpace;
  end;
end;
{ @end $4C8ED8 }

{ @routine $4C8F24 TGateSE_SetSize }
procedure TGateSE.SetSize(Value: TPoint);
begin
  if (Size.X <> Value.X) or (Size.Y <> Value.Y) then inherited SetSize(Value);
end;
{ @end $4C8F24 }

{ @routine $4C8F50 TGateSE_GetAngle }
function TGateSE.GetAngle: Byte;
begin
  Result := FAngle;
end;
{ @end $4C8F50 }

{ @routine $4C8F58 TGateSE_SetAngle }
procedure TGateSE.SetAngle(Value: Byte);
begin
  FAngle := Value;
  if IsAttachedToSpace then Image.SetAngle(FAngle + 128);
end;
{ @end $4C8F58 }

{ @routine $4C8F7C TGateSE_GetText }
function TGateSE.GetText: WideString;
begin
  Result := LabelText;
end;
{ @end $4C8F7C }

{ @routine $4C8F90 TGateSE_SetText }
procedure TGateSE.SetText(const Value: WideString);
begin
  LabelText := Value;
  if IsAttachedToSpace then
    if TextLabel <> nil then TextLabel.Text := LabelText;
end;
{ @end $4C8F90 }

{ @routine $4C8FC0 TGateSE_Open }
procedure TGateSE.Open;
begin
  if State = gate_closed then
  begin
    State := gate_opening;
    StateStep := 0;
    if IsAttachedToSpace then RebuildStateGraphics;
  end;
end;
{ @end $4C8FC0 }

{ @routine $4C8FEC TGateSE_Close }
procedure TGateSE.Close;
begin
  if State = gate_open then
  begin
    State := gate_closing;
    StateStep := 0;
    if IsAttachedToSpace then RebuildStateGraphics;
  end;
end;
{ @end $4C8FEC }

{ @routine $4C9018 TGateSE_SetState }
procedure TGateSE.SetState(Value: TGateState);
begin
  State := Value;
  StateStep := 0;
  if IsAttachedToSpace then RebuildStateGraphics;
end;
{ @end $4C9018 }

{ @routine $4C9038 TGateSE_RebuildStateGraphics }
procedure TGateSE.RebuildStateGraphics;
begin
  if State = gate_closed then
  begin
    Image.IsActive := False;
    if TextLabel <> nil then
      with TextLabel do IsActive := False;
  end
  else if State = gate_opening then
  begin
    Image.AnimationIndex := 0;
    Image.UpdateAutoGeometry;
    if (StateStep >= 0) and (Image.FrameCount > StateStep) then
    begin
      Image.IsActive := True;
      Image.SetFrame(StateStep);
      if TextLabel <> nil then
        with TextLabel do IsActive := False;
    end
    else
    begin
      Image.IsActive := False;
      if TextLabel <> nil then
        with TextLabel do IsActive := False;
    end;
  end
  else if State = gate_open then
  begin
    Image.AnimationIndex := 1;
    Image.UpdateAutoGeometry;
    if (StateStep >= 0) and (Image.FrameCount > StateStep) then
    begin
      Image.IsActive := True;
      Image.SetFrame(StateStep);
      repeat
        if TextLabel = nil then Break;
        TextLabel.SetTextColor(CurrentPixelFormat.PackNormalizedRgb(TextRed, TextGreen, TextBlue));
        TextLabel.IsActive := True;
      until True;
    end
    else
    begin
      Image.IsActive := False;
      if TextLabel <> nil then
        with TextLabel do IsActive := False;
    end;
  end
  else if State = gate_closing then
  begin
    Image.AnimationIndex := 2;
    Image.UpdateAutoGeometry;
    if (StateStep >= 0) and (Image.FrameCount > StateStep) then
    begin
      Image.IsActive := True;
      Image.SetFrame(StateStep);
      if TextLabel <> nil then
        with TextLabel do IsActive := False;
    end
    else
    begin
      Image.IsActive := False;
      if TextLabel <> nil then
        with TextLabel do IsActive := False;
    end;
  end;
end;
{ @end $4C9038 }

{ @routine $4C91F8 TGateSE_AdvanceAnimation }
procedure TGateSE.AdvanceAnimation(UnusedTimer: Pointer; UnusedData: Integer);
begin
  Inc(StateStep);
  if State = gate_closed then Exit
  else if State = gate_opening then
  begin
    if Image.FrameCount <= StateStep then
    begin
      State := gate_open;
      StateStep := 0;
      RebuildStateGraphics;
    end
    else Image.SetFrame(StateStep);
  end
  else if State = gate_open then
  begin
    if Image.FrameCount <= StateStep then
    begin
      StateStep := 0;
      RebuildStateGraphics;
    end
    else Image.SetFrame(StateStep);
  end
  else if State = gate_closing then
  begin
    if Image.FrameCount <= StateStep then
    begin
      State := gate_closed;
      StateStep := 0;
      RebuildStateGraphics;
    end
    else Image.SetFrame(StateStep);
  end;
end;
{ @end $4C91F8 }

{ @routine $4C9294 TGateSE_Advance }
procedure TGateSE.Advance;
begin
  inherited Advance;
  Inc(TickCount);
  if TickCount mod 5 = 0 then AdvanceAnimation(nil, 0);
end;
{ @end $4C9294 }

{ @routine $4C92C0 TGateSE_LoadTemplate }
procedure TGateSE.LoadTemplate(Block: TBlockParEC);
begin
  inherited LoadTemplate(Block);
end;
{ @end $4C92C0 }

{ @routine $4C92C8 TGateSE_ApplyConfig }
procedure TGateSE.ApplyConfig(Block: TBlockParEC);
begin
  inherited ApplyConfig(Block);
end;
{ @end $4C92C8 }

{ @routine $4C92D0 TGateSE_QueueImageLoad }
procedure TGateSE.QueueImageLoad(PendingLoads: TList; Owner: TObjectGI);
begin

end;
{ @end $4C92D0 }

{ @routine $4C92D4 TGateEffectSE_Create }
constructor TGateEffectSE.Create(GraphKey: WideString; UnusedPosition: TPoint);
begin
  inherited Create(GraphKey, UnusedPosition);
end;
{ @end $4C92D4 }

{ @routine $4C935C TGateEffectSE_Destroy }
destructor TGateEffectSE.Destroy;
begin
  inherited Destroy;
end;
{ @end $4C935C }

{ @routine $4C9384 TGateEffectSE_AttachToSpace }
procedure TGateEffectSE.AttachToSpace(ASpace: TSpaceSE);
var
  ImageSize: Integer;
begin
  if IsAttachedToSpace then Exit;
  inherited AttachToSpace(ASpace);
  TickCount := 0;
  Image := TRotateImageGaiGI.Create(Space.MapPanel);
  Image.World := True;
  Image.SetDepthByName(DepthExpression);
  Image.Pos := Classes.Point(Round(Position.X), Round(Position.Y));
  Image.SetAngle(FAngle + 128);
  Image.SetAlpha(255);
  Image.IsActive := True;
  ImageSize := GiScalePixels(Min(200, Size.X));
  Image.SetImage('Bm.Gate2.GateEffect?NoConvertPF', Classes.Point(ImageSize, ImageSize), Classes.Point(ImageSize div 2, ImageSize div 2));
  RebuildStateGraphics;
end;
{ @end $4C9384 }

{ @routine $4C94BC TGateEffectSE_DetachFromSpace }
procedure TGateEffectSE.DetachFromSpace;
begin
  if IsAttachedToSpace then
  begin
    Image.IsActive := False;
    Image.Free;
    Image := nil;
    StateStep := 0;
    inherited DetachFromSpace;
  end;
end;
{ @end $4C94BC }

{ @routine $4C94F0 TGateEffectSE_SetSize }
procedure TGateEffectSE.SetSize(Value: TPoint);
begin
  if (Size.X <> Value.X) or (Size.Y <> Value.Y) then inherited SetSize(Value);
end;
{ @end $4C94F0 }

{ @routine $4C951C TGateEffectSE_GetAngle }
function TGateEffectSE.GetAngle: Byte;
begin
  Result := FAngle;
end;
{ @end $4C951C }

{ @routine $4C9524 TGateEffectSE_SetAngle }
procedure TGateEffectSE.SetAngle(Value: Byte);
begin
  FAngle := Value;
  if IsAttachedToSpace then Image.SetAngle(FAngle + 128);
end;
{ @end $4C9524 }

{ @routine $4C9548 TGateEffectSE_RebuildStateGraphics }
procedure TGateEffectSE.RebuildStateGraphics;
begin
  Image.AnimationIndex := 0;
  Image.UpdateAutoGeometry;
  Image.IsActive := True;
  Image.SetFrame(StateStep);
end;
{ @end $4C9548 }

{ @routine $4C957C TGateEffectSE_AdvanceAnimation }
procedure TGateEffectSE.AdvanceAnimation(UnusedTimer: Pointer; UnusedData: Integer);
begin
  if IsAttachedToSpace then
  begin
    Inc(StateStep);
    if Image.FrameCount <= StateStep then
    begin
      StateStep := 0;
      DetachFromSpace;
    end
    else RebuildStateGraphics;
  end;
end;
{ @end $4C957C }

{ @routine $4C95B4 TGateEffectSE_Advance }
procedure TGateEffectSE.Advance;
begin
  inherited Advance;
  Inc(TickCount);
  if TickCount mod 5 = 0 then AdvanceAnimation(nil, 0);
end;
{ @end $4C95B4 }

{ @routine $4C95E0 TGateEffectSE_LoadTemplate }
procedure TGateEffectSE.LoadTemplate(Block: TBlockParEC);
begin
  inherited LoadTemplate(Block);
end;
{ @end $4C95E0 }

{ @routine $4C95E8 TGateEffectSE_ApplyConfig }
procedure TGateEffectSE.ApplyConfig(Block: TBlockParEC);
begin
  inherited ApplyConfig(Block);
end;
{ @end $4C95E8 }

{ @routine $4C95F0 TGateEffectSE_QueueImageLoad }
procedure TGateEffectSE.QueueImageLoad(PendingLoads: TList; Owner: TObjectGI);
begin

end;
{ @end $4C95F0 }

end.
