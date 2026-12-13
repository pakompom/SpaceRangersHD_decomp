unit GI_PlanetButton;

interface

uses EC_BlockPar, GI_Label, GI_MessageLoop, GI_Panel, GI_Planet, Types;

type
  TPlanetButtonGI = class(TPanelGI) // @size 0x14C
  public
    NormalPlanet: TPlanetGI; // @offset 0x140
    HoverPlanet: TPlanetGI; // @offset 0x144
    TextLabel: TLabelGI; // @offset 0x148
    procedure Clear; override; // @addr 0x0049C27C @note "The native implementation is empty; it does not reset panel or child state."
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x0049C304
    procedure OnMouseEnter; override; // @addr 0x0049C280
    procedure OnMouseLeave; override; // @addr 0x0049C2A8
    procedure ProcessLeftButtonDown(KeyState: Cardinal; Point: TPoint); override; // @addr 0x0049C2D0
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x0049C30C
    constructor Create(Owner: TObjectGI); // @addr 0x0049C17C
    destructor Destroy; override; // @addr 0x0049C234
  end;

implementation

{ @routine $49C17C TPlanetButtonGI_Create }
constructor TPlanetButtonGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  NormalPlanet := TPlanetGI.Create(Self);
  NormalPlanet.SetDepth(2);
  HoverPlanet := TPlanetGI.Create(Self);
  HoverPlanet.SetDepth(2);
  HoverPlanet.IsActive := False;
  TextLabel := TLabelGI.Create(Self);
  TextLabel.SetDepth(1);
end;
{ @end $49C17C }

{ @routine $49C234 TPlanetButtonGI_Destroy }
destructor TPlanetButtonGI.Destroy;
begin
  NormalPlanet.Free;
  HoverPlanet.Free;
  TextLabel.Free;
  inherited Destroy;
end;
{ @end $49C234 }

{ @routine $49C27C TPlanetButtonGI_Clear }
procedure TPlanetButtonGI.Clear;
begin

end;
{ @end $49C27C }

{ @routine $49C280 TPlanetButtonGI_OnMouseEnter }
procedure TPlanetButtonGI.OnMouseEnter;
begin
  inherited OnMouseEnter;
  NormalPlanet.IsActive := False;
  HoverPlanet.IsActive := True;
end;
{ @end $49C280 }

{ @routine $49C2A8 TPlanetButtonGI_OnMouseLeave }
procedure TPlanetButtonGI.OnMouseLeave;
begin
  inherited OnMouseLeave;
  NormalPlanet.IsActive := True;
  HoverPlanet.IsActive := False;
end;
{ @end $49C2A8 }

{ @routine $49C2D0 TPlanetButtonGI_ProcessLeftButtonDown }
procedure TPlanetButtonGI.ProcessLeftButtonDown(KeyState: Cardinal; Point: TPoint);
begin
  inherited ProcessLeftButtonDown(KeyState, Point);
  DispatchNamedEvent(control_event_button_down, Point.X, Point.Y);
end;
{ @end $49C2D0 }

{ @routine $49C304 TPlanetButtonGI_LoadFromConfigPath }
procedure TPlanetButtonGI.LoadFromConfigPath(const Path: WideString);
begin
  inherited LoadFromConfigPath(Path);
end;
{ @end $49C304 }

{ @routine $49C30C TPlanetButtonGI_LoadFromBlock }
procedure TPlanetButtonGI.LoadFromBlock(Block: TBlockParEC);
begin
  TextLabel.IsActive := False;
  inherited LoadFromBlock(Block);
  NormalPlanet.SetImage(Block.GetParam('PN_Mask'), Block.GetParam('PN_Image'), Block.GetParam('PN_ImageLight'));
  ObjectSize := NormalPlanet.ClientSize;
  HoverPlanet.SetImage(Block.GetParam('PN_Mask'), Block.GetParam('PA_Image'), Block.GetParam('PA_ImageLight'));
  if Block.CountParams('Font') > 0 then TextLabel.SetFontName(Block.GetParam('Font'));
  if Block.CountParams('Text') > 0 then
  begin
    TextLabel.Text := Block.GetParam('Text');
    TextLabel.IsActive := True;
    TextLabel.ObjectSize := ClientSize;
  end;
end;
{ @end $49C30C }

end.
