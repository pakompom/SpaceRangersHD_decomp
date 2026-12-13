unit PathClass;

interface

uses Classes, EC_Buf, EC_Struct, EventClass, ParameterDeltaClass, SequenceClass, TextFieldClass;

type
  TPath = class(TObjectEx) // @size 0xE8
  public
    ParameterChanges: TList; // @offset 0x04
    Priority: Double; // @offset 0x08
    IsAutomatic: Boolean; // @offset 0x10
    UnknownFlag: Byte; // @offset 0x11  Only reset; its purpose is unresolved.
    AlwaysShow: Boolean; // @offset 0x12
    Available: Boolean; // @offset 0x13
    Days: Integer; // @offset 0x14
    DisplayOrder: Integer; // @offset 0x18
    Id: Integer; // @offset 0x1C
    TraversalLimit: Integer; // @offset 0x20
    TraversalCount: Integer; // @offset 0x24
    FromLocationId: Integer; // @offset 0x28
    ToLocationId: Integer; // @offset 0x2C
    Caption: TTextField; // @offset 0x30
    Event: TEvent; // @offset 0x34
    ConditionExpression: TTextField; // @offset 0x38
    Gap3C: array[0..167] of Byte; { @offset 60 }
    // No recovered routine accesses +0x3C..+0xE3.
    Sequence: TSequence; // @offset 0xE4

    constructor Create; // @addr 0x004D3564
    destructor Destroy; override; // @addr 0x004D35F4 @note "Frees the sequence and containers without calling Reset."
    procedure Reset; // @addr 0x004D365C
    function GetParameterChangeCount: Integer; // @addr 0x004D371C
    function GetParameterChange(Index: Integer): TParameterDelta; // @addr 0x004D3724 @note "Index is one-based."
    procedure AddParameterChange(Change: TParameterDelta); // @addr 0x004D3738
    procedure ApplyParameterChanges(var Parameters: TList); // @addr 0x004D3744 @note "Evaluates every expression before applying any change."
    procedure PruneParameterChanges(Parameters: TList); // @addr 0x004D37A0 @note "Removed entries are not freed."
    function CheckAvailable(Parameters: TList): Boolean; // @addr 0x004D3820 @note "Updates Available. Invalid condition expressions are ignored; parameter constraints still apply."
    function FindParameterChange(ParameterIndex: Integer): TParameterDelta; // @addr 0x004D392C
    procedure LoadFromReader(Reader: TBufEC; Parameters: TList); // @addr 0x004D396C @note "Path format used by quest versions 1111111125 and later."
    procedure LoadLegacyV9FromReader(Reader: TBufEC); // @addr 0x004D3B48 @note "Quest version 1111111124."
    procedure LoadLegacyV8FromReader(Reader: TBufEC); // @addr 0x004D3C78 @note "Quest version 1111111123."
    procedure LoadLegacyV7FromReader(Reader: TBufEC); // @addr 0x004D3DA8 @note "Quest version 1111111122."
    procedure LoadLegacyV6FromReader(Reader: TBufEC); // @addr 0x004D3ED8 @note "Quest versions 1111111119..1111111121."
    procedure LoadLegacyV5FromReader(Reader: TBufEC); // @addr 0x004D4000 @note "Quest versions 1111111117..1111111118."
    procedure LoadLegacyV4FromReader(Reader: TBufEC); // @addr 0x004D411C @note "Quest version 1111111116."
    procedure LoadLegacyV3FromReader(Reader: TBufEC); // @addr 0x004D4238 @note "Quest version 1111111115."
    procedure LoadLegacyV2FromReader(Reader: TBufEC); // @addr 0x004D4340 @note "Quest version 1111111114."
    procedure LoadLegacyV1FromReader(Reader: TBufEC); // @addr 0x004D4448 @note "Quest versions 1111111112..1111111113."
    // Legacy readers derive IsAutomatic from the trimmed caption.
    procedure LoadLegacyV0FromReader(Reader: TBufEC); // @addr 0x004D4548 @note "Quest version 1111111111."
  end;

implementation

uses CalcParseClass, EC_Str, ParameterClass;

{ @routine $4D3564 TPath_Create }
constructor TPath.Create;
begin
  inherited Create;
  Caption := TTextField.Create;
  Event := TEvent.Create;
  ConditionExpression := TTextField.Create;
  ParameterChanges := TList.Create;
  Sequence := nil;
  Reset;
  Id := 0;
  ToLocationId := 0;
  FromLocationId := 0;
end;
{ @end $4D3564 }

{ @routine $4D35F4 TPath_Destroy }
destructor TPath.Destroy;
begin
  if Sequence <> nil then Sequence.Free;
  Caption.Free;
  Caption := nil;
  Event.Free;
  Event := nil;
  ConditionExpression.Free;
  ConditionExpression := nil;
  // Native destruction frees the list without resetting its owned entries.
  ParameterChanges.Free;
  ParameterChanges := nil;
  inherited Destroy;
end;
{ @end $4D35F4 }

{ @routine $4D365C TPath_Reset }
procedure TPath.Reset;
var
  i: Integer;
begin
  Days := 0;
  DisplayOrder := 5;
  Priority := 1;
  TraversalLimit := 0;
  TraversalCount := 0;
  Id := 0;
  FromLocationId := 0;
  ToLocationId := 0;
  Caption.Text := '';
  Event.Text.Text := '';
  Event.Picture.Text := '';
  Event.Sound.Text := '';
  Event.Music.Text := '';
  ConditionExpression.Text := '';
  for i := 1 to GetParameterChangeCount do GetParameterChange(i).Free;
  ParameterChanges.Clear;
  IsAutomatic := True;
  UnknownFlag := 0;
  AlwaysShow := False;
end;
{ @end $4D365C }

{ @routine $4D371C TPath_GetParameterChangeCount }
function TPath.GetParameterChangeCount: Integer;
begin
  Result := ParameterChanges.Count;
end;
{ @end $4D371C }

{ @routine $4D3724 TPath_GetParameterChange }
function TPath.GetParameterChange(Index: Integer): TParameterDelta;
begin
  Result := ParameterChanges[Index - 1];
end;
{ @end $4D3724 }

{ @routine $4D3738 TPath_AddParameterChange }
procedure TPath.AddParameterChange(Change: TParameterDelta);
begin
  ParameterChanges.Add(Change);
end;
{ @end $4D3738 }

{ @routine $4D3744 TPath_ApplyParameterChanges }
procedure TPath.ApplyParameterChanges(var Parameters: TList);
var
  i: Integer;
begin
  for i := 1 to GetParameterChangeCount do
    GetParameterChange(i).EvaluateChangeExpression(Parameters);
  for i := 1 to GetParameterChangeCount do
    GetParameterChange(i).ApplyChange(Parameters);
end;
{ @end $4D3744 }

{ @routine $4D37A0 TPath_PruneParameterChanges }
procedure TPath.PruneParameterChanges(Parameters: TList);
var
  i: Integer;
begin
  for i := GetParameterChangeCount downto 1 do
  begin
    if (GetParameterChange(i).ParameterIndex < 1) or (GetParameterChange(i).ParameterIndex > Parameters.Count) then
    begin
      ParameterChanges.Delete(i - 1);
      Continue;
    end;
    if not GetParameterChange(i).HasNoChange(Parameters) then Continue;
    if not GetParameterChange(i).HasNoValueConstraint(Parameters) then Continue;
    ParameterChanges.Delete(i - 1);
  end;
end;
{ @end $4D37A0 }

{ @routine $4D3820 TPath_CheckAvailable }
function TPath.CheckAvailable(Parameters: TList): Boolean;
var
  Calc: TCalcParse;
  i: Integer;
begin
  Available := False;
  Result := False;
  if TrimWideString(ConditionExpression.Text) <> '' then
  begin
    Calc := TCalcParse.Create;
    Calc.Reset;
    Calc.Prepare(TrimWideString(ConditionExpression.Text), 0);
    // Native cleanup occurs only after a successfully prepared expression.
    if not Calc.HasError and not Calc.UsesDefaultParameter then
    begin
      Calc.Evaluate(Parameters);
      if not Calc.HasError and (Calc.ResultValue = 0) then
      begin
        Calc.Destroy;
        Exit;
      end;
      Calc.Destroy;
    end;
  end;
  for i := 1 to GetParameterChangeCount do
    if not GetParameterChange(i).AcceptsParameter(Parameters) then Exit;
  Available := True;
  Result := True;
end;
{ @end $4D3820 }

{ @routine $4D392C TPath_FindParameterChange }
function TPath.FindParameterChange(ParameterIndex: Integer): TParameterDelta;
var
  i: Integer;
begin
  for i := 1 to GetParameterChangeCount do
  begin
    if GetParameterChange(i).ParameterIndex <> ParameterIndex then Continue;
    Result := GetParameterChange(i);
    Exit;
  end;
  Result := nil;
end;
{ @end $4D392C }

{ @routine $4D396C TPath_LoadFromReader }
procedure TPath.LoadFromReader(Reader: TBufEC; Parameters: TList);
var
  i, ParameterIndex, Count: Integer;
  Change: TParameterDelta;
  Parameter: TParameter;
begin
  Reset;
  Priority := Reader.GetDouble;
  Days := Reader.GetInt32;
  Id := Reader.GetInt32;
  FromLocationId := Reader.GetInt32;
  ToLocationId := Reader.GetInt32;
  AlwaysShow := Reader.GetBoolean;
  TraversalLimit := Reader.GetInt32;
  DisplayOrder := Reader.GetInt32;
  Count := Reader.GetInt32;
  for i := 1 to Count do
  begin
    ParameterIndex := Reader.GetInt32;
    Change := FindParameterChange(ParameterIndex);
    if Change = nil then
    begin
      Change := TParameterDelta.Create;
      Change.ParameterIndex := ParameterIndex;
      Parameter := Parameters[ParameterIndex - 1];
      Change.MinValue := Parameter.MinValue;
      Change.MaxValue := Parameter.MaxValue;
      AddParameterChange(Change);
    end;
    Change.LoadValueConstraintsFromReader(Reader);
  end;
  Count := Reader.GetInt32;
  for i := 1 to Count do
  begin
    ParameterIndex := Reader.GetInt32;
    Change := FindParameterChange(ParameterIndex);
    if Change = nil then
    begin
      Change := TParameterDelta.Create;
      Change.ParameterIndex := ParameterIndex;
      Parameter := Parameters[ParameterIndex - 1];
      Change.MinValue := Parameter.MinValue;
      Change.MaxValue := Parameter.MaxValue;
      AddParameterChange(Change);
    end;
    Change.LoadChangeFromReader(Reader);
  end;
  ConditionExpression.LoadTextLinesFromReader(Reader);
  Caption.LoadTextLinesFromReader(Reader);
  Event.Text.LoadTextLinesFromReader(Reader);
  Event.Picture.LoadTextLinesFromReader(Reader);
  Event.Sound.LoadTextLinesFromReader(Reader);
  Event.Music.LoadTextLinesFromReader(Reader);
  IsAutomatic := TrimWideString(Caption.Text) = '';
end;
{ @end $4D396C }

{ @routine $4D3B48 TPath_LoadLegacyV9FromReader }
procedure TPath.LoadLegacyV9FromReader(Reader: TBufEC);
var
  i: Integer;
begin
  Reset;
  Priority := Reader.GetDouble;
  Days := Reader.GetInt32;
  Id := Reader.GetInt32;
  FromLocationId := Reader.GetInt32;
  ToLocationId := Reader.GetInt32;
  IsAutomatic := Reader.GetBoolean;
  AlwaysShow := Reader.GetBoolean;
  TraversalLimit := Reader.GetInt32;
  DisplayOrder := Reader.GetInt32;
  for i := 1 to 96 do
  begin
    AddParameterChange(TParameterDelta.Create);
    GetParameterChange(GetParameterChangeCount).LoadLegacyV3FromReader(Reader);
    GetParameterChange(GetParameterChangeCount).ParameterIndex := i;
  end;
  ConditionExpression.LoadTextLinesFromReader(Reader);
  Caption.LoadTextLinesFromReader(Reader);
  Event.ClearTextFields;
  Event.Text.LoadTextLinesFromReader(Reader);
  IsAutomatic := TrimWideString(Caption.Text) = '';
end;
{ @end $4D3B48 }

{ @routine $4D3C78 TPath_LoadLegacyV8FromReader }
procedure TPath.LoadLegacyV8FromReader(Reader: TBufEC);
var
  i: Integer;
begin
  Reset;
  Priority := Reader.GetDouble;
  Days := Reader.GetInt32;
  Id := Reader.GetInt32;
  FromLocationId := Reader.GetInt32;
  ToLocationId := Reader.GetInt32;
  IsAutomatic := Reader.GetBoolean;
  AlwaysShow := Reader.GetBoolean;
  TraversalLimit := Reader.GetInt32;
  DisplayOrder := Reader.GetInt32;
  for i := 1 to 48 do
  begin
    AddParameterChange(TParameterDelta.Create);
    GetParameterChange(GetParameterChangeCount).LoadLegacyV3FromReader(Reader);
    GetParameterChange(GetParameterChangeCount).ParameterIndex := i;
  end;
  ConditionExpression.LoadTextLinesFromReader(Reader);
  Caption.LoadTextLinesFromReader(Reader);
  Event.ClearTextFields;
  Event.Text.LoadTextLinesFromReader(Reader);
  IsAutomatic := TrimWideString(Caption.Text) = '';
end;
{ @end $4D3C78 }

{ @routine $4D3DA8 TPath_LoadLegacyV7FromReader }
procedure TPath.LoadLegacyV7FromReader(Reader: TBufEC);
var
  i: Integer;
begin
  Reset;
  Priority := Reader.GetDouble;
  Days := Reader.GetInt32;
  Id := Reader.GetInt32;
  FromLocationId := Reader.GetInt32;
  ToLocationId := Reader.GetInt32;
  IsAutomatic := Reader.GetBoolean;
  AlwaysShow := Reader.GetBoolean;
  TraversalLimit := Reader.GetInt32;
  DisplayOrder := Reader.GetInt32;
  for i := 1 to 24 do
  begin
    AddParameterChange(TParameterDelta.Create);
    GetParameterChange(GetParameterChangeCount).LoadLegacyV3FromReader(Reader);
    GetParameterChange(GetParameterChangeCount).ParameterIndex := i;
  end;
  ConditionExpression.LoadTextLinesFromReader(Reader);
  Caption.LoadTextLinesFromReader(Reader);
  Event.ClearTextFields;
  Event.Text.LoadTextLinesFromReader(Reader);
  IsAutomatic := TrimWideString(Caption.Text) = '';
end;
{ @end $4D3DA8 }

{ @routine $4D3ED8 TPath_LoadLegacyV6FromReader }
procedure TPath.LoadLegacyV6FromReader(Reader: TBufEC);
var
  i: Integer;
begin
  Reset;
  Priority := Reader.GetDouble;
  Days := Reader.GetInt32;
  Id := Reader.GetInt32;
  FromLocationId := Reader.GetInt32;
  ToLocationId := Reader.GetInt32;
  IsAutomatic := Reader.GetBoolean;
  AlwaysShow := Reader.GetBoolean;
  TraversalLimit := Reader.GetInt32;
  for i := 1 to 24 do
  begin
    AddParameterChange(TParameterDelta.Create);
    GetParameterChange(GetParameterChangeCount).LoadLegacyV3FromReader(Reader);
    GetParameterChange(GetParameterChangeCount).ParameterIndex := i;
  end;
  ConditionExpression.LoadTextLinesFromReader(Reader);
  Caption.LoadTextLinesFromReader(Reader);
  Event.ClearTextFields;
  Event.Text.LoadTextLinesFromReader(Reader);
  IsAutomatic := TrimWideString(Caption.Text) = '';
end;
{ @end $4D3ED8 }

{ @routine $4D4000 TPath_LoadLegacyV5FromReader }
procedure TPath.LoadLegacyV5FromReader(Reader: TBufEC);
var
  i: Integer;
begin
  Reset;
  Priority := Reader.GetDouble;
  Days := Reader.GetInt32;
  Id := Reader.GetInt32;
  FromLocationId := Reader.GetInt32;
  ToLocationId := Reader.GetInt32;
  IsAutomatic := Reader.GetBoolean;
  AlwaysShow := Reader.GetBoolean;
  TraversalLimit := Reader.GetInt32;
  for i := 1 to 12 do
  begin
    AddParameterChange(TParameterDelta.Create);
    GetParameterChange(GetParameterChangeCount).LoadLegacyV2FromReader(Reader);
    GetParameterChange(GetParameterChangeCount).ParameterIndex := i;
  end;
  Caption.LoadTextLinesFromReader(Reader);
  Event.ClearTextFields;
  Event.Text.LoadTextLinesFromReader(Reader);
  IsAutomatic := TrimWideString(Caption.Text) = '';
end;
{ @end $4D4000 }

{ @routine $4D411C TPath_LoadLegacyV4FromReader }
procedure TPath.LoadLegacyV4FromReader(Reader: TBufEC);
var
  i: Integer;
begin
  Reset;
  Priority := Reader.GetDouble;
  Days := Reader.GetInt32;
  Id := Reader.GetInt32;
  FromLocationId := Reader.GetInt32;
  ToLocationId := Reader.GetInt32;
  IsAutomatic := Reader.GetBoolean;
  AlwaysShow := Reader.GetBoolean;
  TraversalLimit := Reader.GetInt32;
  for i := 1 to 12 do
  begin
    AddParameterChange(TParameterDelta.Create);
    GetParameterChange(GetParameterChangeCount).LoadLegacyV1FromReader(Reader);
    GetParameterChange(GetParameterChangeCount).ParameterIndex := i;
  end;
  Caption.LoadTextLinesFromReader(Reader);
  Event.ClearTextFields;
  Event.Text.LoadTextLinesFromReader(Reader);
  IsAutomatic := TrimWideString(Caption.Text) = '';
end;
{ @end $4D411C }

{ @routine $4D4238 TPath_LoadLegacyV3FromReader }
procedure TPath.LoadLegacyV3FromReader(Reader: TBufEC);
var
  i: Integer;
begin
  Reset;
  Id := Reader.GetInt32;
  FromLocationId := Reader.GetInt32;
  ToLocationId := Reader.GetInt32;
  IsAutomatic := Reader.GetBoolean;
  AlwaysShow := Reader.GetBoolean;
  TraversalLimit := Reader.GetInt32;
  for i := 1 to 12 do
  begin
    AddParameterChange(TParameterDelta.Create);
    GetParameterChange(GetParameterChangeCount).LoadLegacyV0FromReader(Reader);
    GetParameterChange(GetParameterChangeCount).ParameterIndex := i;
  end;
  Caption.LoadTextLinesFromReader(Reader);
  Event.ClearTextFields;
  Event.Text.LoadTextLinesFromReader(Reader);
  IsAutomatic := TrimWideString(Caption.Text) = '';
end;
{ @end $4D4238 }

{ @routine $4D4340 TPath_LoadLegacyV2FromReader }
procedure TPath.LoadLegacyV2FromReader(Reader: TBufEC);
var
  i: Integer;
begin
  Reset;
  Id := Reader.GetInt32;
  FromLocationId := Reader.GetInt32;
  ToLocationId := Reader.GetInt32;
  IsAutomatic := Reader.GetBoolean;
  AlwaysShow := Reader.GetBoolean;
  TraversalLimit := Reader.GetInt32;
  for i := 1 to 9 do
  begin
    AddParameterChange(TParameterDelta.Create);
    GetParameterChange(GetParameterChangeCount).LoadLegacyV0FromReader(Reader);
    GetParameterChange(GetParameterChangeCount).ParameterIndex := i;
  end;
  Caption.LoadTextLinesFromReader(Reader);
  Event.ClearTextFields;
  Event.Text.LoadTextLinesFromReader(Reader);
  IsAutomatic := TrimWideString(Caption.Text) = '';
end;
{ @end $4D4340 }

{ @routine $4D4448 TPath_LoadLegacyV1FromReader }
procedure TPath.LoadLegacyV1FromReader(Reader: TBufEC);
var
  i: Integer;
begin
  Reset;
  Id := Reader.GetInt32;
  FromLocationId := Reader.GetInt32;
  ToLocationId := Reader.GetInt32;
  IsAutomatic := Reader.GetBoolean;
  AlwaysShow := Reader.GetBoolean;
  for i := 1 to 9 do
  begin
    AddParameterChange(TParameterDelta.Create);
    GetParameterChange(GetParameterChangeCount).LoadLegacyV0FromReader(Reader);
    GetParameterChange(GetParameterChangeCount).ParameterIndex := i;
  end;
  Caption.LoadTextLinesFromReader(Reader);
  Event.ClearTextFields;
  Event.Text.LoadTextLinesFromReader(Reader);
  IsAutomatic := TrimWideString(Caption.Text) = '';
end;
{ @end $4D4448 }

{ @routine $4D4548 TPath_LoadLegacyV0FromReader }
procedure TPath.LoadLegacyV0FromReader(Reader: TBufEC);
var
  i: Integer;
begin
  Reset;
  Id := Reader.GetInt32;
  FromLocationId := Reader.GetInt32;
  ToLocationId := Reader.GetInt32;
  IsAutomatic := Reader.GetBoolean;
  for i := 1 to 9 do
  begin
    AddParameterChange(TParameterDelta.Create);
    GetParameterChange(GetParameterChangeCount).LoadLegacyV0FromReader(Reader);
    GetParameterChange(GetParameterChangeCount).ParameterIndex := i;
  end;
  Caption.LoadTextLinesFromReader(Reader);
  Event.ClearTextFields;
  Event.Text.LoadTextLinesFromReader(Reader);
  IsAutomatic := TrimWideString(Caption.Text) = '';
end;
{ @end $4D4548 }

end.
