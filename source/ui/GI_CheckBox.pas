unit GI_CheckBox;

interface

uses EC_BlockPar, GI_MessageLoop, GI_TransImage, Types;

type
  TCheckBoxGI = class(TObjectGI) // @size 0x138
  public
    CheckedImage: TTransImageGI; // @offset 0x120
    UncheckedImage: TTransImageGI; // @offset 0x124
    Checked: Boolean; // @offset 0x128
    ChangedCallback: TObjectNotifyEventGI; // @offset $130
    procedure Clear; override; // @addr 0x00498B90 @note "Does not refresh child activation or call inherited Clear."
    procedure SetSize(Size: TPoint); override; // @addr 0x00498BB8
    procedure SetConfigPath(const Path: WideString); override; // @addr 0x00498B98
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x00498E64
    procedure ProcessLeftButtonDown(KeyState: Cardinal; Point: TPoint); override; // @addr $498DE0
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x00498F30
    constructor Create(Owner: TObjectGI); // @addr 0x00498A9C
    destructor Destroy; override; // @addr 0x00498B54
    procedure RefreshStateImages; // @addr 0x00498C68
  end;

implementation

uses GR_Main, Classes, EC_Str, GI_Main;

{ @routine $498A9C TCheckBoxGI_Create }
constructor TCheckBoxGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  CheckedImage := TTransImageGI.Create(Self);
  CheckedImage.KindX := image_x_center;
  CheckedImage.KindY := image_y_center;
  CheckedImage.IsActive := False;
  UncheckedImage := TTransImageGI.Create(Self);
  UncheckedImage.KindX := image_x_center;
  UncheckedImage.KindY := image_y_center;
  UncheckedImage.IsActive := True;
  Checked := False;
end;
{ @end $498A9C }

{ @routine $498B54 TCheckBoxGI_Destroy }
destructor TCheckBoxGI.Destroy;
begin
  CheckedImage.Free;
  UncheckedImage.Free;
  inherited Destroy;
end;
{ @end $498B54 }

{ @routine $498B90 TCheckBoxGI_Clear }
procedure TCheckBoxGI.Clear;
begin
  Checked := False;
end;
{ @end $498B90 }

{ @routine $498B98 TCheckBoxGI_SetConfigPath }
procedure TCheckBoxGI.SetConfigPath(const Path: WideString);
begin
  inherited SetConfigPath(Path);
  RefreshStateImages;
  Invalidate;
end;
{ @end $498B98 }

{ @routine $498BB8 TCheckBoxGI_SetSize }
procedure TCheckBoxGI.SetSize(Size: TPoint);
begin
  inherited SetSize(Size);
  CheckedImage.Pos := Classes.Point(Size.X div 2 - CheckedImage.ClientSize.X div 2, Size.Y div 2 - CheckedImage.ClientSize.Y div 2);
  UncheckedImage.Pos := Classes.Point(Size.X div 2 - UncheckedImage.ClientSize.X div 2, Size.Y div 2 - UncheckedImage.ClientSize.Y div 2);
end;
{ @end $498BB8 }

{ @routine $498C68 TCheckBoxGI_RefreshStateImages }
procedure TCheckBoxGI.RefreshStateImages;
begin
  CheckedImage.SetImagePath(ConfigPath + '.IChecked');
  CheckedImage.ObjectSize := CheckedImage.GetContentSize;
  UncheckedImage.SetImagePath(ConfigPath + '.IUnchecked');
  UncheckedImage.ObjectSize := UncheckedImage.GetContentSize;
  CheckedImage.Pos := Classes.Point(ClientSize.X div 2 - CheckedImage.ClientSize.X div 2, ClientSize.Y div 2 - CheckedImage.ClientSize.Y div 2);
  UncheckedImage.Pos := Classes.Point(ClientSize.X div 2 - UncheckedImage.ClientSize.X div 2, ClientSize.Y div 2 - UncheckedImage.ClientSize.Y div 2);
end;
{ @end $498C68 }

{ @routine $498DE0 TCheckBoxGI_ProcessLeftButtonDown }
procedure TCheckBoxGI.ProcessLeftButtonDown(KeyState: Cardinal; Point: TPoint);
begin
  inherited ProcessLeftButtonDown(KeyState, Point);
  if Checked = True then
  begin
    Checked := False;
    CheckedImage.IsActive := False;
    UncheckedImage.IsActive := True;
  end
  else
  begin
    Checked := True;
    CheckedImage.IsActive := True;
    UncheckedImage.IsActive := False;
  end;
  if Assigned(ChangedCallback) then ChangedCallback(Self);
end;
{ @end $498DE0 }

{ @routine $498E64 TCheckBoxGI_LoadFromConfigPath }
procedure TCheckBoxGI.LoadFromConfigPath(const Path: WideString);
var Block: TBlockParEC;
begin
  inherited LoadFromConfigPath(Path);
  Block := UiStyleConfig.GetBlockByPath(Path);
  if Block.CountParams('Checked') > 0 then
    if TrimWideString(Block.GetParam('Checked')) = 'True' then Checked := True
    else Checked := False;
end;
{ @end $498E64 }

{ @routine $498F30 TCheckBoxGI_LoadFromBlock }
procedure TCheckBoxGI.LoadFromBlock(Block: TBlockParEC);
begin
  inherited LoadFromBlock(Block);
  if Block.CountParams('Checked') > 0 then
    if TrimWideString(Block.GetParam('Checked')) = 'True' then Checked := True
    else Checked := False;
  RefreshStateImages;
end;
{ @end $498F30 }

end.
