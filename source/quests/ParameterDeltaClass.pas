unit ParameterDeltaClass;

interface

uses Classes, EC_Buf, EC_Struct, EventClass, TextFieldClass, ValueListClass;

type
  {$Z4}
  TParameterVisibilityChange = (parameter_keep_visibility = 0, parameter_show = 1,
    parameter_hide = 2); // @size 0x04
  TParameterDelta = class(TObjectEx) // @size 0x30
  public
    ParameterIndex: Integer; // @offset 0x04
    ValueConstraint: TValuesList; // @offset 0x08
    MultipleConstraint: TValuesList; // @offset 0x0C
    MinValue: Integer; // @offset 0x10
    MaxValue: Integer; // @offset 0x14
    ChangeValue: Integer; // @offset 0x18
    ChangeByPercent: Boolean; // @offset 0x1C
    SetValue: Boolean; // @offset 0x1D
    UseExpression: Boolean; // @offset 0x1E
    ExpressionText: TTextField; // @offset 0x20
    CriticalEvent: TEvent; // @offset 0x24
    VisibilityChange: TParameterVisibilityChange; // @offset 0x28
    // Loaded and cleared, but not read by the execution routines.
    LegacyFlag: Boolean; // @offset 0x2C

    constructor Create; // @addr 0x004D173C
    destructor Destroy; override; // @addr 0x004D17B4
    procedure Reset; // @addr 0x004D1814
    procedure ClearValueConstraints; // @addr 0x004D182C
    procedure ClearChange; // @addr 0x004D1850
    function HasNoValueConstraint(Parameters: TList): Boolean; // @addr 0x004D1884
    function HasNoChange(Parameters: TList): Boolean; // @addr 0x004D18DC
    procedure EvaluateChangeExpression(var Parameters: TList); // @addr 0x004D1960 @note "An empty or invalid expression preserves the current parameter value."
    procedure ApplyChange(var Parameters: TList); // @addr 0x004D1A44
    function AcceptsParameter(Parameters: TList): Boolean; // @addr 0x004D1B54 @note "Invalid indices and disabled parameters pass; full noncritical bounds impose no constraint."
    // Legacy readers leave ParameterIndex zero; the location/path reader assigns it.
    procedure LoadLegacyV0FromReader(Reader: TBufEC); // @addr 0x004D1BCC @note "Quest versions 1111111111..1111111115."
    procedure LoadLegacyV1FromReader(Reader: TBufEC); // @addr 0x004D1C30 @note "Quest version 1111111116."
    procedure LoadLegacyV2FromReader(Reader: TBufEC); // @addr 0x004D1CAC @note "Quest versions 1111111117..1111111118."
    procedure LoadLegacyV3FromReader(Reader: TBufEC); // @addr 0x004D1D34 @note "Quest versions 1111111119..1111111124."
    procedure LoadValueConstraintsFromReader(Reader: TBufEC); // @addr 0x004D1DD0
    procedure LoadChangeFromReader(Reader: TBufEC); // @addr 0x004D1E08
  end;

implementation

uses CalcParseClass, EC_Str, ParameterClass, TextQuestInterface;

{ @routine $4D173C TParameterDelta_Create }
constructor TParameterDelta.Create;
begin
  inherited Create;
  CriticalEvent := TEvent.Create;
  ValueConstraint := TValuesList.Create;
  MultipleConstraint := TValuesList.Create;
  ExpressionText := TTextField.Create;
  Reset;
end;
{ @end $4D173C }

{ @routine $4D17B4 TParameterDelta_Destroy }
destructor TParameterDelta.Destroy;
begin
  Reset;
  CriticalEvent.Free;
  CriticalEvent := nil;
  ValueConstraint.Free;
  ValueConstraint := nil;
  MultipleConstraint.Free;
  MultipleConstraint := nil;
  ExpressionText.Free;
  ExpressionText := nil;
  inherited Destroy;
end;
{ @end $4D17B4 }

{ @routine $4D1814 TParameterDelta_Reset }
procedure TParameterDelta.Reset;
begin
  ParameterIndex := 0;
  ClearValueConstraints;
  ClearChange;
end;
{ @end $4D1814 }

{ @routine $4D182C TParameterDelta_ClearValueConstraints }
procedure TParameterDelta.ClearValueConstraints;
begin
  MinValue := 0;
  MaxValue := 1;
  ValueConstraint.Clear;
  MultipleConstraint.Clear;
end;
{ @end $4D182C }

{ @routine $4D1850 TParameterDelta_ClearChange }
procedure TParameterDelta.ClearChange;
begin
  ChangeValue := 0;
  VisibilityChange := parameter_keep_visibility;
  CriticalEvent.ClearTextFields;
  LegacyFlag := False;
  ChangeByPercent := False;
  SetValue := False;
  UseExpression := False;
  ExpressionText.Text := '';
end;
{ @end $4D1850 }

{ @routine $4D1884 TParameterDelta_HasNoValueConstraint }
function TParameterDelta.HasNoValueConstraint(Parameters: TList): Boolean;
var
  Parameter: TParameter;
begin
  Result := True;
  if (ParameterIndex <= 0) or (Parameters.Count < ParameterIndex) then Exit;
  Parameter := Parameters[ParameterIndex - 1];
  Result := False;
  if Parameter.GetNonCriticalMinimum < MinValue then Exit;
  if Parameter.GetNonCriticalMaximum > MaxValue then Exit;
  if ValueConstraint.Count > 0 then Exit;
  if MultipleConstraint.Count > 0 then Exit;
  Result := True;
end;
{ @end $4D1884 }

{ @routine $4D18DC TParameterDelta_HasNoChange }
function TParameterDelta.HasNoChange(Parameters: TList): Boolean;
begin
  if (ParameterIndex <= 0) or (Parameters.Count < ParameterIndex) then
  begin
    Result := True;
    Exit;
  end;

  Result := False;
  if VisibilityChange <> parameter_keep_visibility then Exit;
  if UseExpression then
  begin
    if TrimWideString(ExpressionText.Text) <> '' then Exit;
  end
  else if SetValue or (ChangeValue <> 0) then Exit;
  Result := True;
end;
{ @end $4D18DC }

{ @routine $4D1960 TParameterDelta_EvaluateChangeExpression }
procedure TParameterDelta.EvaluateChangeExpression(var Parameters: TList);
var
  Text: WideString;
  Calc: TCalcParse;
  Parameter: TParameter;
begin
  if (ParameterIndex <= 0) or (Parameters.Count < ParameterIndex) then Exit;
  Parameter := Parameters[ParameterIndex - 1];
  if not Parameter.Enabled or not UseExpression then Exit;
  ChangeValue := Parameter.Value;
  Text := TrimWideString(ExpressionText.Text);
  if Text <> '' then
  begin
    Calc := TCalcParse.Create;
    Calc.Expression := Calc.NormalizeTokens(Text);
    Calc.Evaluate(Parameters);
    if not Calc.HasError then ChangeValue := Calc.ResultValue;
    Calc.Destroy;
  end;
end;
{ @end $4D1960 }

{ @routine $4D1A44 TParameterDelta_ApplyChange }
procedure TParameterDelta.ApplyChange(var Parameters: TList);
var
  Parameter: TParameter;
  NewValue: Integer;
begin
  if (ParameterIndex <= 0) or (Parameters.Count < ParameterIndex) then Exit;
  Parameter := Parameters[ParameterIndex - 1];
  if not Parameter.Enabled then Exit;
  if UseExpression then NewValue := ChangeValue
  else if SetValue then NewValue := ChangeValue
  else if ChangeByPercent then NewValue := System.Round(Parameter.Value * 0.01 * ChangeValue) + Parameter.Value
  else NewValue := Parameter.Value + ChangeValue;
  Parameter.SetValue(NewValue);
  if Parameter.CriticalOutcome <> quest_outcome_none then
  begin
    if TrimWideString(CriticalEvent.Text.Text) <> '' then Parameter.CriticalEventOverride := CriticalEvent
    else Parameter.CriticalEventOverride := nil;
  end;
  if VisibilityChange = parameter_show then Parameter.Hidden := False
  else if VisibilityChange = parameter_hide then Parameter.Hidden := True;
end;
{ @end $4D1A44 }

{ @routine $4D1B54 TParameterDelta_AcceptsParameter }
function TParameterDelta.AcceptsParameter(Parameters: TList): Boolean;
var
  Parameter: TParameter;
begin
  Result := True;
  if (ParameterIndex <= 0) or (Parameters.Count < ParameterIndex) then Exit;
  Parameter := Parameters[ParameterIndex - 1];
  if Parameter.Enabled then
  begin
    Result := False;
    if (Parameter.GetNonCriticalMaximum > MaxValue) and (Parameter.Value > MaxValue) then Exit;
    if (Parameter.GetNonCriticalMinimum < MinValue) and (Parameter.Value < MinValue) then Exit;
    if not ValueConstraint.AcceptsValue(Parameter.Value) then Exit;
    if not MultipleConstraint.AcceptsMultiple(Parameter.Value) then Exit;
    Result := True;
  end;
end;
{ @end $4D1B54 }

{ @routine $4D1BCC TParameterDelta_LoadLegacyV0FromReader }
procedure TParameterDelta.LoadLegacyV0FromReader(Reader: TBufEC);
begin
  Reset;
  MinValue := Reader.GetInt32;
  MaxValue := Reader.GetInt32;
  ChangeValue := Reader.GetInt32;
  VisibilityChange := TParameterVisibilityChange(Reader.GetInt32);
  LegacyFlag := Reader.GetBoolean;
  ChangeByPercent := Reader.GetBoolean;
  CriticalEvent.ClearTextFields;
  CriticalEvent.Text.LoadTextLinesFromReader(Reader);
end;
{ @end $4D1BCC }

{ @routine $4D1C30 TParameterDelta_LoadLegacyV1FromReader }
procedure TParameterDelta.LoadLegacyV1FromReader(Reader: TBufEC);
begin
  Reset;
  Reader.GetInt32;
  MinValue := Reader.GetInt32;
  MaxValue := Reader.GetInt32;
  ChangeValue := Reader.GetInt32;
  VisibilityChange := TParameterVisibilityChange(Reader.GetInt32);
  LegacyFlag := Reader.GetBoolean;
  ChangeByPercent := Reader.GetBoolean;
  ValueConstraint.LoadFromReader(Reader);
  MultipleConstraint.LoadFromReader(Reader);
  CriticalEvent.ClearTextFields;
  CriticalEvent.Text.LoadTextLinesFromReader(Reader);
end;
{ @end $4D1C30 }

{ @routine $4D1CAC TParameterDelta_LoadLegacyV2FromReader }
procedure TParameterDelta.LoadLegacyV2FromReader(Reader: TBufEC);
begin
  Reset;
  Reader.GetInt32;
  MinValue := Reader.GetInt32;
  MaxValue := Reader.GetInt32;
  ChangeValue := Reader.GetInt32;
  VisibilityChange := TParameterVisibilityChange(Reader.GetInt32);
  LegacyFlag := Reader.GetBoolean;
  ChangeByPercent := Reader.GetBoolean;
  SetValue := Reader.GetBoolean;
  ValueConstraint.LoadFromReader(Reader);
  MultipleConstraint.LoadFromReader(Reader);
  CriticalEvent.ClearTextFields;
  CriticalEvent.Text.LoadTextLinesFromReader(Reader);
end;
{ @end $4D1CAC }

{ @routine $4D1D34 TParameterDelta_LoadLegacyV3FromReader }
procedure TParameterDelta.LoadLegacyV3FromReader(Reader: TBufEC);
begin
  Reset;
  Reader.GetInt32;
  MinValue := Reader.GetInt32;
  MaxValue := Reader.GetInt32;
  ChangeValue := Reader.GetInt32;
  VisibilityChange := TParameterVisibilityChange(Reader.GetInt32);
  LegacyFlag := Reader.GetBoolean;
  ChangeByPercent := Reader.GetBoolean;
  SetValue := Reader.GetBoolean;
  UseExpression := Reader.GetBoolean;
  ExpressionText.LoadTextLinesFromReader(Reader);
  ValueConstraint.LoadFromReader(Reader);
  MultipleConstraint.LoadFromReader(Reader);
  CriticalEvent.ClearTextFields;
  CriticalEvent.Text.LoadTextLinesFromReader(Reader);
end;
{ @end $4D1D34 }

{ @routine $4D1DD0 TParameterDelta_LoadValueConstraintsFromReader }
procedure TParameterDelta.LoadValueConstraintsFromReader(Reader: TBufEC);
begin
  ClearValueConstraints;
  MinValue := Reader.GetInt32;
  MaxValue := Reader.GetInt32;
  ValueConstraint.LoadFromReader(Reader);
  MultipleConstraint.LoadFromReader(Reader);
end;
{ @end $4D1DD0 }

{ @routine $4D1E08 TParameterDelta_LoadChangeFromReader }
procedure TParameterDelta.LoadChangeFromReader(Reader: TBufEC);
const
  change_set = 0;
  change_percent = 2;
  change_expression = 3;
var
  ChangeKind: Byte;
begin
  ClearChange;
  ChangeValue := Reader.GetInt32;
  VisibilityChange := TParameterVisibilityChange(Reader.GetByte);
  ChangeKind := Reader.GetByte;
  SetValue := ChangeKind = change_set;
  ChangeByPercent := ChangeKind = change_percent;
  UseExpression := ChangeKind = change_expression;
  ExpressionText.LoadTextLinesFromReader(Reader);
  CriticalEvent.Text.LoadTextLinesFromReader(Reader);
  CriticalEvent.Picture.LoadTextLinesFromReader(Reader);
  CriticalEvent.Sound.LoadTextLinesFromReader(Reader);
  CriticalEvent.Music.LoadTextLinesFromReader(Reader);
end;
{ @end $4D1E08 }

end.
