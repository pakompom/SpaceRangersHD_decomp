unit ValueListClass;

interface

uses EC_Buf, EC_Struct;

type
  TValuesList = class(TObjectEx) // @size 0x10
  public
    AcceptListed: Boolean; // @offset 0x04
    // Delphi dynamic array; entries 1..Count are used.
    Values: array of Integer; // @offset 0x08
    Count: Integer; // @offset 0x0C
    function NormalizeSemicolonText(Text: WideString): WideString; // @addr 0x004CACC4 @note "The initial character filter is overwritten; unrelated characters survive. Does not modify Self."
    constructor Create; // @addr 0x004CAFA4
    destructor Destroy; override; // @addr 0x004CAFE0
    procedure LoadFromReader(Reader: TBufEC); // @addr 0x004CB014
    procedure Clear; // @addr 0x004CB070
    procedure LoadFromSemicolonText(Text: WideString); // @addr 0x004CB098
    function AcceptsValue(Value: Integer): Boolean; // @addr 0x004CB1E8 @note "An empty list accepts every value, regardless of AcceptListed."
    function AcceptsMultiple(Value: Integer): Boolean; // @addr 0x004CB218 @note "Zero divisors are unchecked."
  end;

implementation

uses EC_Str;

{ @routine $4CACC4 TValuesList_NormalizeSemicolonText }
function TValuesList.NormalizeSemicolonText(Text: WideString): WideString;
var
  i: Integer;
  Normalized: WideString;
begin
  Normalized := '';
  for i := 1 to Length(Text) do
    if ((Text[i] >= '0') and (Text[i] <= '9')) or (Text[i] = ';') or (Text[i] = ',') or (Text[i] = '-') then
      Normalized := Normalized + Text[i];
  Result := Normalized;
  // The native routine discards the character-filtered string here.
  Normalized := '(' + Text + ')';
  repeat
    Result := Normalized;
    Normalized := ReplaceAllWideString(Normalized, ',', ';');
    Normalized := ReplaceAllWideString(Normalized, ';;', ';');
    Normalized := ReplaceAllWideString(Normalized, '-;', ';');
    Normalized := ReplaceAllWideString(Normalized, '--', '');
    Normalized := ReplaceAllWideString(Normalized, '(-;', '(');
    Normalized := ReplaceAllWideString(Normalized, '(-)', '(');
    Normalized := ReplaceAllWideString(Normalized, '(;', '(');
    Normalized := ReplaceAllWideString(Normalized, ';-)', ')');
    Normalized := ReplaceAllWideString(Normalized, ';)', ')');
  until Result = Normalized;
  Result := ReplaceAllWideString(Result, '(', '');
  Result := ReplaceAllWideString(Result, ')', '');
end;
{ @end $4CACC4 }

{ @routine $4CAFA4 TValuesList_Create }
constructor TValuesList.Create;
begin
  inherited Create;
  Clear;
end;
{ @end $4CAFA4 }

{ @routine $4CAFE0 TValuesList_Destroy }
destructor TValuesList.Destroy;
begin
  Values := nil;
  inherited Destroy;
end;
{ @end $4CAFE0 }

{ @routine $4CB014 TValuesList_LoadFromReader }
procedure TValuesList.LoadFromReader(Reader: TBufEC);
var
  i: Integer;
begin
  Count := Reader.GetInt32;
  AcceptListed := Reader.GetBoolean;
  SetLength(Values, Count + 2);
  for i := 1 to Count do Values[i] := Reader.GetInt32;
end;
{ @end $4CB014 }

{ @routine $4CB070 TValuesList_Clear }
procedure TValuesList.Clear;
begin
  SetLength(Values, 1);
  Count := 0;
  AcceptListed := True;
end;
{ @end $4CB070 }

{ @routine $4CB098 TValuesList_LoadFromSemicolonText }
procedure TValuesList.LoadFromSemicolonText(Text: WideString);
var
  i: Integer;
  NumberText: WideString;
begin
  Clear;
  i := 1;
  Count := 0;
  NumberText := '';
  Text := TrimWideString(NormalizeSemicolonText(Text));
  if Length(Text) = 0 then Exit;
  while i <= Length(Text) do
  begin
    if (i = Length(Text)) or (Text[i + 1] = ';') then Inc(Count);
    Inc(i);
  end;
  SetLength(Values, Count + 2);
  Count := 0;
  // Native parsing starts at zero, including Text[0].
  i := 0;
  while i <= Length(Text) do
  begin
    if Text[i] <> ';' then NumberText := NumberText + Text[i];
    if (i = Length(Text)) or (Text[i + 1] = ';') then
    begin
      Inc(Count);
      Values[Count] := ExtractSignedDigitsToIntW(NumberText);
      NumberText := '';
    end;
    Inc(i);
  end;
end;
{ @end $4CB098 }

{ @routine $4CB1E8 TValuesList_AcceptsValue }
function TValuesList.AcceptsValue(Value: Integer): Boolean;
var
  i: Integer;
begin
  Result := True;
  if Count = 0 then Exit;
  Result := AcceptListed;
  for i := 1 to Count do
    if Values[i] = Value then Exit;
  Result := not Result;
end;
{ @end $4CB1E8 }

{ @routine $4CB218 TValuesList_AcceptsMultiple }
function TValuesList.AcceptsMultiple(Value: Integer): Boolean;
var
  i: Integer;
begin
  Result := True;
  if Count = 0 then Exit;
  Result := AcceptListed;
  for i := 1 to Count do
    if Value mod Values[i] = 0 then Exit;
  Result := not Result;
end;
{ @end $4CB218 }

end.
