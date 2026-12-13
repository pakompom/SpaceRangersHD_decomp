unit GI_RadioGroup;

interface

uses EC_BlockPar, GI_MessageLoop, Types;

type
  TRadioGroupGI = class(TObjectGI) // @size 0x128
  public
    SelectionChangedCallback: TObjectNotifyEventGI; // @offset $120
    procedure Clear; override; // @addr 0x004984BC @note "Empty implementation."
    procedure SetSize(Size: TPoint); override; // @addr 0x004984E0
    procedure SetConfigPath(const Path: WideString); override; // @addr 0x004984C0
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x004987C8
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x004987D0
    constructor Create(Owner: TObjectGI); // @addr 0x0049845C
    destructor Destroy; override; // @addr 0x00498494
    procedure AddItem(Name: WideString; Position: TPoint); // @addr 0x004984F8
    procedure RefreshItemImages; // @addr 0x004985DC
    procedure ClearSelection; // @addr 0x004986B8
    procedure SelectItem(Name: WideString); // @addr 0x004986E8
    procedure ItemClick(Sender: TObjectGI; MouseState: Cardinal; Point: TPoint); // @addr 0x00498788
  end;

implementation

uses Classes, SysUtils, EC_Str, GI_TransImage;

{ @routine $49845C TRadioGroupGI_Create }
constructor TRadioGroupGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
end;
{ @end $49845C }

{ @routine $498494 TRadioGroupGI_Destroy }
destructor TRadioGroupGI.Destroy;
begin
  inherited Destroy;
end;
{ @end $498494 }

{ @routine $4984BC TRadioGroupGI_Clear }
procedure TRadioGroupGI.Clear;
begin

end;
{ @end $4984BC }

{ @routine $4984C0 TRadioGroupGI_SetConfigPath }
procedure TRadioGroupGI.SetConfigPath(const Path: WideString);
begin
  inherited SetConfigPath(Path);
  RefreshItemImages;
  Invalidate;
end;
{ @end $4984C0 }

{ @routine $4984E0 TRadioGroupGI_SetSize }
procedure TRadioGroupGI.SetSize(Size: TPoint);
begin
  inherited SetSize(Size);
end;
{ @end $4984E0 }

{ @routine $4984F8 TRadioGroupGI_AddItem }
procedure TRadioGroupGI.AddItem(Name: WideString; Position: TPoint);
var Image: TTransImageGI;
begin
  Image := TTransImageGI.Create(Self);
  Image.Pos := Position;
  Image.SetName(Name);
  Image.UserValue := 0;
  Image.IsActive := True;
  Image.LeftButtonDownCallback := ItemClick;
  Image := TTransImageGI.Create(Self);
  Image.Pos := Position;
  Image.SetName(Name);
  Image.UserValue := 1;
  Image.IsActive := False;
  Image.LeftButtonDownCallback := ItemClick;
  RefreshItemImages;
end;
{ @end $4984F8 }

{ @routine $4985DC TRadioGroupGI_RefreshItemImages }
procedure TRadioGroupGI.RefreshItemImages;
var Item: TObjectGI;
begin
  Item := FirstChild;
  while Item <> nil do
  begin
    if Item.UserValue = 0 then (Item as TTransImageGI).SetImagePath(ConfigPath + '.IUnchecked')
    else (Item as TTransImageGI).SetImagePath(ConfigPath + '.IChecked');
    Item := Item.NextSibling;
  end;
end;
{ @end $4985DC }

{ @routine $4986B8 TRadioGroupGI_ClearSelection }
procedure TRadioGroupGI.ClearSelection;
var Item: TObjectGI;
begin
  Item := FirstChild;
  while Item <> nil do
  begin
    if Item.UserValue = 0 then Item.IsActive := True
    else Item.IsActive := False;
    Item := Item.NextSibling;
  end;
end;
{ @end $4986B8 }

{ @routine $4986E8 TRadioGroupGI_SelectItem }
procedure TRadioGroupGI.SelectItem(Name: WideString);
var Item: TObjectGI;
begin
  ClearSelection;
  Item := FirstChild;
  while Item <> nil do
  begin
    if Item.ControlName = Name then
    begin
      if Item.UserValue = 0 then Item.IsActive := False
      else Item.IsActive := True;
    end
    else
    begin
      if Item.UserValue = 0 then Item.IsActive := True
      else Item.IsActive := False;
    end;
    Item := Item.NextSibling;
  end;
end;
{ @end $4986E8 }

{ @routine $498788 TRadioGroupGI_ItemClick }
procedure TRadioGroupGI.ItemClick(Sender: TObjectGI; MouseState: Cardinal; Point: TPoint);
begin
  SelectItem(Sender.ControlName);
  if Assigned(SelectionChangedCallback) then SelectionChangedCallback(Self);
end;
{ @end $498788 }

{ @routine $4987C8 TRadioGroupGI_LoadFromConfigPath }
procedure TRadioGroupGI.LoadFromConfigPath(const Path: WideString);
begin
  inherited LoadFromConfigPath(Path);
end;
{ @end $4987C8 }

{ @routine $4987D0 TRadioGroupGI_LoadFromBlock }
procedure TRadioGroupGI.LoadFromBlock(Block: TBlockParEC);
var
  Items: TBlockParEC;
  Index, Count: Integer;
  Text: WideString;
begin
  inherited LoadFromBlock(Block);
  if Block.CountBlocks('RadioButton') > 0 then
  begin
    Items := Block.GetBlock('RadioButton');
    Count := Items.GetParamCount;
    for Index := 0 to Count - 1 do
    begin
      Text := Items.GetParamValue(Index);
      AddItem(Items.GetParamName(Index), Classes.Point(
        StrToInt(AnsiString(ExtractDelimitedPartW(Text, 0, ','))),
        StrToInt(AnsiString(ExtractDelimitedPartW(Text, 1, ',')))));
    end;
  end;
  if Block.CountParams('Checked') > 0 then SelectItem(TrimWideString(Block.GetParam('Checked')));
end;
{ @end $4987D0 }

end.
