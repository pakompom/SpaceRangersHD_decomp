unit CalcParseClass;

interface

uses CPVarClass, Classes, EC_Struct;

type
  TCalcParse = class(TObjectEx) // @size 0x1C
  public
    SourceText: WideString; // @offset 0x04
    Expression: WideString; // @offset 0x08  Internal tokens; parameters not yet substituted.
    ResultValue: Integer; // @offset 0x0C
    ResetValue10: Integer; // @offset 0x10  Reset to zero; purpose remains unresolved.
    UsesDefaultParameter: Boolean; // @offset 0x14  Processed text was empty or exactly the fallback [pN].
    SourceWasChanged: Boolean; // @offset 0x15  Compared against the readable form, not internal tokens.
    UnbalancedParentheses: Boolean; // @offset 0x16
    InvalidNumericLiteral: Boolean; // @offset 0x17  EConvertError during preparation.
    InvalidParameterReference: Boolean; // @offset 0x18
    InvalidRangeLiteral: Boolean; // @offset 0x19
    EvaluationError: Boolean; // @offset 0x1A
    HasError: Boolean; // @offset 0x1B  Also set for empty parentheses.
    // Operators borrow operands; OutValue must be an existing, distinct object.
    // Power/add/subtract/multiply promote floats; integer results saturate at +/-2000000000.
    procedure ApplyPower(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CCF44 @note "Negative bases stay negative even for even exponents; integer results round."
    procedure ApplyAdd(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CD120
    procedure ApplySubtract(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CD24C
    procedure ApplyMultiply(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CD378
    procedure ApplyPercentChange(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CD4A8 @note "Returns float Left * (1 + Right * 0.01)."
    procedure ApplyDivide(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CD50C @note "Exact integer quotients stay integer. Zero divisor: +/-2000000000 for integers; float operands incorrectly leave integer zero."
    procedure ApplyIntDivide(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CD694 @note "Truncates toward zero; zero-divisor behavior matches ApplyDivide."
    procedure ApplyModulo(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CD7B4 @note "Float operands produce a float remainder after truncation. Zero-divisor behavior matches ApplyDivide."
    procedure ApplyRange(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CD9A0 @note "Uses operand extrema, rounds floats and swaps reversed bounds. Range operands must be nonempty."
    procedure ApplyMembership(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CDA7C @note "Two ranges sample Left once; scalar/range membership rounds the scalar."
    // Comparisons return integer 0 or 1 and sample each range operand once.
    procedure ApplyLessThan(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CDBB4
    procedure ApplyGreaterThan(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CDC0C
    procedure ApplyLessOrEqual(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CDC64
    procedure ApplyGreaterOrEqual(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CDCBC
    procedure ApplyEqual(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CDD14
    procedure ApplyNotEqual(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CDD6C
    procedure ApplyAnd(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CDDC4 @note "Range operands concatenate rather than intersect; duplicates remain."
    procedure ApplyOr(var Left: TCPVariant; var Right: TCPVariant; var OutValue: TCPVariant); // @addr 0x004CDF18 @note "Range operands concatenate; duplicates remain."
    // External spellings -> internal tokens: pct %, div f, mod g, in #,
    // to $, or |, and &, <> e, >= c, <= b, .. h, and decimal dot -> comma.
    function NormalizeTokens(var Text: WideString): WideString; // @addr 0x004CE064 @note "Text is read-only despite var. Uses ANSI lowercase and boundary-free substitutions; always wraps the result in parentheses."
    function FormatTokens(var Text: WideString): WideString; // @addr 0x004CE614 @note "Text is read-only despite var. Removes at most one enclosing parenthesis pair; leaves outer whitespace."
    // Lower ranks bind tighter; -1 means not an operator.
    // 1: ^ / f g; 2: * %; 3: -; 4: +; 5: $; 6: #;
    // 7: < > = b c e; 8: &; 9: |.
    function GetOperatorRank(Token: WideChar): Integer; // @addr 0x004CEA10
    function CollapseOperatorRun(const Text: WideString): WideString; // @addr 0x004CEB44 @note "Requires a nonempty operator run. Minus parity controls the sign; ties choose the leftmost weakest operator."
    function NormalizeFragments(const Text: WideString): WideString; // @addr 0x004CEC98 @note "Square brackets do not nest. An unmatched opening bracket silently discards the remaining suffix."
    function NormalizeScalarFragment(Text: WideString): WideString; // @addr 0x004CEE24 @note "Silently discards unsupported characters, including decimal dots; call NormalizeTokens first."
    function NormalizeBracketFragment(Text: WideString): WideString; // @addr 0x004CFDCC @note "Any lowercase p selects parameter parsing, even outside the [pN] form."
    function NormalizeParameterReference(Text: WideString): WideString; // @addr 0x004CFE60 @note "Uses only the first three digits; zero/missing digits produce [err]. Does not check parameter-list bounds."
    function NormalizeRangeLiteral(Text: WideString): WideString; // @addr 0x004CFFAC @note "Requires internal h notation, not '..'. Empty or rejected input yields [err]; existing errors remain set."
    function InsertImplicitMultiplication(Text: WideString): WideString; // @addr 0x004D02B0
    function FindTopLevelOperator(const Text: WideString; TextLength: Integer): Integer; // @addr 0x004D0940 @note "One-based; zero when absent. Rightmost ties give left associativity. Delimiter balance is unchecked."
    function EvaluateExpression(Text: WideString): TCPVariant; // @addr 0x004D09D0 @note "Caller owns the result. Evaluates right before left without short-circuiting. EvaluationError blocks evaluation; HasError alone does not. Native recursive intermediates leak."
    procedure Evaluate(Parameters: TList); // @addr 0x004D0EC8 @note "Existing HasError preserves ResultValue; flags are not reset. Native scratch and returned variants leak."
    procedure Prepare(Text: WideString; DefaultParameterIndex: Integer); // @addr 0x004D0FDC @note "Resets state; stores Expression even on error. Empty input becomes (), not the default parameter."
    constructor Create; // @addr 0x004D11F4
    procedure Reset; // @addr 0x004D1228
    function HasBalancedParenthesesInSlice(const Text: WideString; FirstIndex: Integer; LastIndex: Integer): Boolean; // @addr 0x004D1268 @note "One-based inclusive bounds, unchecked. Empty slices pass; square brackets are ignored."
    // Parameters: borrowed, non-nil TList of TParameter; [pN] is one-based.
    function SubstituteParameters(Parameters: TList): WideString; // @addr 0x004D12B4 @note "Unmatched references remain unchanged; negative values are parenthesized."
    function HasBalancedParentheses(const Text: WideString): Boolean; // @addr 0x004D1438 @note "Empty text passes."
    function ClampNumericLiterals(Text: WideString): WideString; // @addr 0x004D1458 @note "Nonzero limits: 0.0001..999999999. The lower clamp emits a dot-decimal literal that evaluation rejects. Drops trailing numbers; conversion errors set flags and leave the caller's result storage unchanged."
  end;

implementation

uses CPDiapClass, EC_Str, Math, ParameterClass, SysUtils;

{ @routine $4CCF44 TCalcParse_ApplyPower }
procedure TCalcParse.ApplyPower(var Left, Right, OutValue: TCPVariant);
var
  A, B: Integer;
  X, Y: Extended;
begin
  OutValue.Reset;
  OutValue.ValueKind := number_float;
  if (Left.ValueKind = number_float) and (Right.ValueKind = number_float) then
    OutValue.FloatValue := Math.Sign(Left.AsExtended) *
      Math.Power(Abs(Left.AsExtended), Right.AsExtended)
  else if Left.ValueKind = number_float then
    OutValue.FloatValue := Math.Sign(Left.AsExtended) *
      Math.IntPower(Abs(Left.AsExtended), Right.AsInteger)
  else if Right.ValueKind = number_float then
  begin
    A := Left.AsInteger;
    OutValue.FloatValue := Math.Power(Abs(A), Right.AsExtended) * Math.Sign(A);
  end
  else
  begin
    OutValue.ValueKind := number_integer;
    A := Left.AsInteger;
    B := Right.AsInteger;
    X := A;
    Y := B;
    if Math.Power(Abs(X), Y) > QuestNumericLimit then OutValue.IntValue := Math.Sign(A) * QuestNumericLimit
    else OutValue.IntValue := Integer(System.Round(Math.IntPower(Abs(A), B))) * Math.Sign(A);
  end;
end;
{ @end $4CCF44 }

{ @routine $4CD120 TCalcParse_ApplyAdd }
procedure TCalcParse.ApplyAdd(var Left, Right, OutValue: TCPVariant);
var
  A, B: Integer;
  X, Y: Extended;
begin
  OutValue.Reset;
  OutValue.ValueKind := number_float;
  if (Left.ValueKind = number_float) and (Right.ValueKind = number_float) then
    OutValue.FloatValue := Left.AsExtended + Right.AsExtended
  else if Left.ValueKind = number_float then
    OutValue.FloatValue := Left.AsExtended + Right.AsInteger
  else if Right.ValueKind = number_float then
    OutValue.FloatValue := Left.AsInteger + Right.AsExtended
  else
  begin
    OutValue.ValueKind := number_integer;
    A := Left.AsInteger;
    B := Right.AsInteger;
    X := A;
    Y := B;
    if X + Y > QuestNumericLimit then OutValue.IntValue := QuestNumericLimit
    else if X + Y < -QuestNumericLimit then OutValue.IntValue := -QuestNumericLimit
    else OutValue.IntValue := A + B;
  end;
end;
{ @end $4CD120 }

{ @routine $4CD24C TCalcParse_ApplySubtract }
procedure TCalcParse.ApplySubtract(var Left, Right, OutValue: TCPVariant);
var
  A, B: Integer;
  X, Y: Extended;
begin
  OutValue.Reset;
  OutValue.ValueKind := number_float;
  if (Left.ValueKind = number_float) and (Right.ValueKind = number_float) then
    OutValue.FloatValue := Left.AsExtended - Right.AsExtended
  else if Left.ValueKind = number_float then
    OutValue.FloatValue := Left.AsExtended - Right.AsInteger
  else if Right.ValueKind = number_float then
    OutValue.FloatValue := Left.AsInteger - Right.AsExtended
  else
  begin
    OutValue.ValueKind := number_integer;
    A := Left.AsInteger;
    B := Right.AsInteger;
    X := A;
    Y := B;
    if X - Y > QuestNumericLimit then OutValue.IntValue := QuestNumericLimit
    else if X - Y < -QuestNumericLimit then OutValue.IntValue := -QuestNumericLimit
    else OutValue.IntValue := A - B;
  end;
end;
{ @end $4CD24C }

{ @routine $4CD378 TCalcParse_ApplyMultiply }
procedure TCalcParse.ApplyMultiply(var Left, Right, OutValue: TCPVariant);
var
  A, B: Integer;
  X, Y: Extended;
begin
  OutValue.Reset;
  OutValue.ValueKind := number_float;
  if (Left.ValueKind = number_float) and (Right.ValueKind = number_float) then
    OutValue.FloatValue := Left.AsExtended * Right.AsExtended
  else if Left.ValueKind = number_float then
    OutValue.FloatValue := Left.AsExtended * Right.AsInteger
  else if Right.ValueKind = number_float then
    OutValue.FloatValue := Left.AsInteger * Right.AsExtended
  else
  begin
    OutValue.ValueKind := number_integer;
    A := Left.AsInteger;
    B := Right.AsInteger;
    X := A;
    Y := B;
    if X * Y > QuestNumericLimit then OutValue.IntValue := QuestNumericLimit
    else if X * Y < -QuestNumericLimit then OutValue.IntValue := -QuestNumericLimit
    else OutValue.IntValue := A * B;
  end;
end;
{ @end $4CD378 }

{ @routine $4CD4A8 TCalcParse_ApplyPercentChange }
procedure TCalcParse.ApplyPercentChange(var Left, Right, OutValue: TCPVariant);
begin
  OutValue.Reset;
  OutValue.ValueKind := number_float;
  OutValue.FloatValue := Left.AsExtended * (1 + Right.AsExtended * 0.01);
end;
{ @end $4CD4A8 }

{ @routine $4CD50C TCalcParse_ApplyDivide }
procedure TCalcParse.ApplyDivide(var Left, Right, OutValue: TCPVariant);
var
  A, B: Integer;
  X, Y: Extended;
begin
  OutValue.Reset;
  if (Left.ValueKind <> number_float) and (Right.ValueKind <> number_float) then
  begin
    A := Left.AsInteger;
    B := Right.AsInteger;
    if B = 0 then
    begin
      OutValue.ValueKind := number_integer;
      if A < 0 then OutValue.IntValue := -QuestNumericLimit
      else OutValue.IntValue := QuestNumericLimit;
    end
    else if A mod B = 0 then
    begin
      OutValue.ValueKind := number_integer;
      OutValue.IntValue := A div B;
    end
    else
      try
        OutValue.ValueKind := number_float;
        OutValue.FloatValue := A / B;
      except
        on EDivByZero do begin end;
      end;
  end
  else
  begin
    X := Left.AsExtended;
    Y := Right.AsExtended;
    if Y = 0 then
    begin
      if X < 0 then OutValue.FloatValue := -QuestNumericLimit
      else OutValue.FloatValue := QuestNumericLimit;
    end
    else
      try
      OutValue.ValueKind := number_float;
      OutValue.FloatValue := X / Y;
      except
        on EDivByZero do begin end;
      end;
  end;
end;
{ @end $4CD50C }

{ @routine $4CD694 TCalcParse_ApplyIntDivide }
procedure TCalcParse.ApplyIntDivide(var Left, Right, OutValue: TCPVariant);
var
  A, B: Integer;
  X, Y: Extended;
begin
  OutValue.Reset;
  OutValue.ValueKind := number_integer;
  if (Left.ValueKind <> number_float) and (Right.ValueKind <> number_float) then
  begin
    A := Left.AsInteger;
    B := Right.AsInteger;
    if B = 0 then
    begin
      if A < 0 then OutValue.IntValue := -QuestNumericLimit
      else OutValue.IntValue := QuestNumericLimit;
    end
    else OutValue.IntValue := A div B;
  end
  else
  begin
    X := Left.AsExtended;
    Y := Right.AsExtended;
    if Y = 0 then
    begin
      if X < 0 then OutValue.FloatValue := -QuestNumericLimit
      else OutValue.FloatValue := QuestNumericLimit;
    end
    else
      try
      OutValue.IntValue := Trunc(X / Y);
      except
        on EDivByZero do begin end;
      end;
  end;
end;
{ @end $4CD694 }

{ @routine $4CD7B4 TCalcParse_ApplyModulo }
procedure TCalcParse.ApplyModulo(var Left, Right, OutValue: TCPVariant);
var
  X, Y: Extended;
  A, B: Integer;
  Negative: Boolean;
begin
  OutValue.Reset;
  Negative := False;
  if (Left.ValueKind <> number_float) and (Right.ValueKind <> number_float) then
  begin
    A := Left.AsInteger;
    B := Right.AsInteger;
    OutValue.ValueKind := number_integer;
    Negative := A < 0;
    if B = 0 then
    begin
      if Negative then OutValue.IntValue := -QuestNumericLimit
      else OutValue.IntValue := QuestNumericLimit;
    end
    else
    begin
      OutValue.IntValue := Abs(A) mod Abs(B);
      if Negative then OutValue.IntValue := OutValue.IntValue * -1;
    end;
  end
  else
  begin
    X := Left.AsExtended;
    Y := Trunc(Right.AsExtended);
    if Y = 0 then
    begin
      if X < 0 then OutValue.FloatValue := -QuestNumericLimit
      else OutValue.FloatValue := QuestNumericLimit;
    end
    else
      try
        if Y < 0 then Y := Y * -1;
        if X < 0 then
        begin
          X := X * -1;
          Negative := True;
        end;
        OutValue.ValueKind := number_float;
        OutValue.FloatValue := Trunc(X - Trunc(X / Y) * Y);
        if Negative then OutValue.FloatValue := OutValue.FloatValue * -1;
      except
        on EDivByZero do begin end;
      end;
  end;
end;
{ @end $4CD7B4 }

{ @routine $4CD9A0 TCalcParse_ApplyRange }
procedure TCalcParse.ApplyRange(var Left, Right, OutValue: TCPVariant);
var
  Minimum, Maximum: Int64;
begin
  OutValue.Reset;
  Maximum := 0;
  Minimum := 0;
  if Left.ValueKind = number_float then Minimum := System.Round(Left.FloatValue)
  else if Left.ValueKind = number_integer then Minimum := Left.IntValue
  else if Left.ValueKind = number_ranges then Minimum := Left.Range.GetMinimum;
  if Right.ValueKind = number_float then Maximum := System.Round(Right.FloatValue)
  else if Right.ValueKind = number_integer then Maximum := Right.IntValue
  else if Right.ValueKind = number_ranges then Maximum := Right.Range.GetMaximum;
  OutValue.ValueKind := number_ranges;
  OutValue.Range.AddRange(Minimum, Maximum);
end;
{ @end $4CD9A0 }

{ @routine $4CDA7C TCalcParse_ApplyMembership }
procedure TCalcParse.ApplyMembership(var Left, Right, OutValue: TCPVariant);
begin
  OutValue.Reset;
  OutValue.ValueKind := number_integer;
  if (Left.ValueKind <> number_ranges) and (Right.ValueKind <> number_ranges) then
  begin
    if Left.AsExtended = Right.AsExtended then OutValue.IntValue := 1
    else OutValue.IntValue := 0;
    Exit;
  end;
  if (Left.ValueKind = number_ranges) and (Right.ValueKind <> number_ranges) then
  begin
    if Left.Range.Contains(Right.AsExtended) then OutValue.IntValue := 1
    else OutValue.IntValue := 0;
    Exit;
  end;
  if (Left.ValueKind <> number_ranges) and (Right.ValueKind = number_ranges) then
  begin
    if Right.Range.Contains(Left.AsExtended) then OutValue.IntValue := 1
    else OutValue.IntValue := 0;
    Exit;
  end;
  if (Left.ValueKind = number_ranges) and (Right.ValueKind = number_ranges) then
  begin
    if Right.Range.Contains(Left.AsInteger) then OutValue.IntValue := 1
    else OutValue.IntValue := 0;
    Exit;
  end;
end;
{ @end $4CDA7C }

{ @routine $4CDBB4 TCalcParse_ApplyLessThan }
procedure TCalcParse.ApplyLessThan(var Left, Right, OutValue: TCPVariant);
begin
  OutValue.Reset;
  OutValue.ValueKind := number_integer;
  if Left.AsExtended < Right.AsExtended then
    OutValue.IntValue := 1
  else
    OutValue.IntValue := 0;
end;
{ @end $4CDBB4 }

{ @routine $4CDC0C TCalcParse_ApplyGreaterThan }
procedure TCalcParse.ApplyGreaterThan(var Left, Right, OutValue: TCPVariant);
begin
  OutValue.Reset;
  OutValue.ValueKind := number_integer;
  if Left.AsExtended > Right.AsExtended then
    OutValue.IntValue := 1
  else
    OutValue.IntValue := 0;
end;
{ @end $4CDC0C }

{ @routine $4CDC64 TCalcParse_ApplyLessOrEqual }
procedure TCalcParse.ApplyLessOrEqual(var Left, Right, OutValue: TCPVariant);
begin
  OutValue.Reset;
  OutValue.ValueKind := number_integer;
  if Left.AsExtended <= Right.AsExtended then
    OutValue.IntValue := 1
  else
    OutValue.IntValue := 0;
end;
{ @end $4CDC64 }

{ @routine $4CDCBC TCalcParse_ApplyGreaterOrEqual }
procedure TCalcParse.ApplyGreaterOrEqual(var Left, Right, OutValue: TCPVariant);
begin
  OutValue.Reset;
  OutValue.ValueKind := number_integer;
  if Left.AsExtended >= Right.AsExtended then
    OutValue.IntValue := 1
  else
    OutValue.IntValue := 0;
end;
{ @end $4CDCBC }

{ @routine $4CDD14 TCalcParse_ApplyEqual }
procedure TCalcParse.ApplyEqual(var Left, Right, OutValue: TCPVariant);
begin
  OutValue.Reset;
  OutValue.ValueKind := number_integer;
  if Left.AsExtended = Right.AsExtended then
    OutValue.IntValue := 1
  else
    OutValue.IntValue := 0;
end;
{ @end $4CDD14 }

{ @routine $4CDD6C TCalcParse_ApplyNotEqual }
procedure TCalcParse.ApplyNotEqual(var Left, Right, OutValue: TCPVariant);
begin
  OutValue.Reset;
  OutValue.ValueKind := number_integer;
  if Left.AsExtended <> Right.AsExtended then
    OutValue.IntValue := 1
  else
    OutValue.IntValue := 0;
end;
{ @end $4CDD6C }

{ @routine $4CDDC4 TCalcParse_ApplyAnd }
procedure TCalcParse.ApplyAnd(var Left, Right, OutValue: TCPVariant);
begin
  OutValue.Reset;
  if (Left.ValueKind <> number_ranges) and (Right.ValueKind > number_ranges) then
  begin
    OutValue.ValueKind := number_integer;
    if (Left.AsExtended <> 0) and (Right.AsExtended <> 0) then OutValue.IntValue := 1
    else OutValue.IntValue := 0;
  end
  else if (Left.ValueKind = number_ranges) and (Right.ValueKind = number_ranges) then
  begin
    OutValue.Assign(Left, False);
    OutValue.Range.Append(Right.Range);
  end
  else if (Left.ValueKind <> number_ranges) and (Right.ValueKind = number_ranges) then
  begin
    OutValue.Assign(Right, False);
    if Left.ValueKind = number_integer then OutValue.Range.AddRange(Left.IntValue, Left.IntValue)
    else OutValue.Range.AddValue(Left.FloatValue);
  end
  else if (Left.ValueKind = number_ranges) and (Right.ValueKind <> number_ranges) then
  begin
    OutValue.Assign(Left, False);
    if Right.ValueKind = number_integer then OutValue.Range.AddRange(Right.IntValue, Right.IntValue)
    else OutValue.Range.AddValue(Right.FloatValue);
  end;
end;
{ @end $4CDDC4 }

{ @routine $4CDF18 TCalcParse_ApplyOr }
procedure TCalcParse.ApplyOr(var Left, Right, OutValue: TCPVariant);
begin
  if (Left.ValueKind <> number_ranges) and (Right.ValueKind > number_ranges) then
  begin
    OutValue.ValueKind := number_integer;
    if (Left.AsExtended <> 0) or (Right.AsExtended <> 0) then OutValue.IntValue := 1
    else OutValue.IntValue := 0;
  end
  else if (Left.ValueKind = number_ranges) and (Right.ValueKind = number_ranges) then
  begin
    OutValue.Assign(Left, False);
    OutValue.Range.Append(Right.Range);
  end
  else if (Left.ValueKind <> number_ranges) and (Right.ValueKind = number_ranges) then
  begin
    OutValue.Assign(Right, False);
    if Left.ValueKind = number_integer then OutValue.Range.AddRange(Left.IntValue, Left.IntValue)
    else OutValue.Range.AddValue(Left.FloatValue);
  end
  else if (Left.ValueKind = number_ranges) and (Right.ValueKind <> number_ranges) then
  begin
    OutValue.Assign(Left, False);
    if Right.ValueKind = number_integer then OutValue.Range.AddRange(Right.IntValue, Right.IntValue)
    else OutValue.Range.AddValue(Right.FloatValue);
  end;
end;
{ @end $4CDF18 }

{ @routine $4CE064 TCalcParse_NormalizeTokens }
function TCalcParse.NormalizeTokens(var Text: WideString): WideString;
var
  Previous, Current: WideString;
  Index: Integer;
begin
  Current := WideString(SysUtils.LowerCase(AnsiString(TrimWideString(Text))));
  repeat
    Previous := Current;
    Current := ReplaceAllWideString(Current, 'pct', '%');
    Current := ReplaceAllWideString(Current, 'div', 'f');
    Current := ReplaceAllWideString(Current, 'mod', 'g');
    Current := ReplaceAllWideString(Current, 'in', '#');
    Current := ReplaceAllWideString(Current, 'to', '$');
    Current := ReplaceAllWideString(Current, 'or', '|');
    Current := ReplaceAllWideString(Current, 'and', '&');
    Current := ReplaceAllWideString(Current, '<>', 'e');
    Current := ReplaceAllWideString(Current, '>=', 'c');
    Current := ReplaceAllWideString(Current, '<=', 'b');
    Current := ReplaceAllWideString(Current, '..', 'h');
    Current := ReplaceAllWideString(Current, '.', ',');
    Current := ReplaceAllWideString(Current, '  ', ' ');
    Current := ReplaceAllWideString(Current, 'd', '');
    Current := ReplaceAllWideString(Current, 'm', '');
    Current := ReplaceAllWideString(Current, 'o', '');
    Current := ReplaceAllWideString(Current, 't', '');
    Current := ReplaceAllWideString(Current, 'i', '');
    Current := ReplaceAllWideString(Current, 'a', '');
    Current := ReplaceAllWideString(Current, 'n', '');
  until Current = Previous;
  repeat
    Previous := Current;
    Index := FindTextOffsetW(Current, ' ');
    while Index > 0 do
    begin
      if (FindTextOffsetW('%fg#$|&ecbh*+/-()><=[]{}', WideString(Current[Index])) < 0) and
        (FindTextOffsetW('%fg#$|&ecbh*+/-()><=[]{}', WideString(Current[Index + 2])) < 0) then
        Index := FindTextOffsetW(Current, ' ', Index + 1)
      else
      begin
        Current := CopyWideStringUnchecked(Current, 1, Index) +
          CopyWideStringUnchecked(Current, Index + 2, Length(Current) - Index - 1);
        Index := FindTextOffsetW(Current, ' ', Index);
      end;
    end;
  until Current = Previous;
  Result := '(' + Previous + ')';
end;
{ @end $4CE064 }

{ @routine $4CE614 TCalcParse_FormatTokens }
function TCalcParse.FormatTokens(var Text: WideString): WideString;
var
  Previous, Current, Inner: WideString;
  Count, i: Integer;
begin
  Current := WideString(SysUtils.LowerCase(AnsiString(Text)));
  Current := ReplaceAllWideString(Current, '$', ' to ');
  Current := ReplaceAllWideString(Current, '#', ' in ');
  Current := ReplaceAllWideString(Current, '|', ' or ');
  Current := ReplaceAllWideString(Current, '&', ' and ');
  Current := ReplaceAllWideString(Current, 'e', '<>');
  Current := ReplaceAllWideString(Current, 'c', '>=');
  Current := ReplaceAllWideString(Current, 'b', '<=');
  Current := ReplaceAllWideString(Current, 'f', ' div ');
  Current := ReplaceAllWideString(Current, 'g', ' mod ');
  Current := ReplaceAllWideString(Current, 'h', '..');
  Current := ReplaceAllWideString(Current, '%', ' pct ');
  repeat
    Previous := Current;
    Current := ReplaceAllWideString(Current, '  ', ' ');
    Current := ReplaceAllWideString(Current, '(0-', '(-');
  until Current = Previous;
  Count := Length(Current);
  Inner := '';
  if (Count >= 2) and (Current[1] = '(') and (Current[Count] = ')') then
  begin
    for i := 2 to Count - 1 do Inner := Inner + Current[i];
    if HasBalancedParenthesesInSlice(Current, 2, Count - 1) then Previous := Inner;
  end;
  Result := Previous;
end;
{ @end $4CE614 }

{ @routine $4CEA10 TCalcParse_GetOperatorRank }
function TCalcParse.GetOperatorRank(Token: WideChar): Integer;
begin
  Result := -1;
  case Token of
    '^': Result := 1;
    '/': Result := 1;
    'f': Result := 1;
    'g': Result := 1;
    '*': Result := 2;
    '%': Result := 2;
    '-': Result := 3;
    '+': Result := 4;
    '$': Result := 5;
    '#': Result := 6;
    'c': Result := 7;
    'b': Result := 7;
    'e': Result := 7;
    '>': Result := 7;
    '<': Result := 7;
    '=': Result := 7;
    '&': Result := 8;
    '|': Result := 9;
  end;
end;
{ @end $4CEA10 }

{ @routine $4CEB44 TCalcParse_CollapseOperatorRun }
function TCalcParse.CollapseOperatorRun(const Text: WideString): WideString;
var
  i, MinusCount, PlusCount, Count: Integer;
  Operators: WideString;
begin
  Count := Length(Text);
  MinusCount := 0;
  PlusCount := 0;
  for i := 1 to Count do
  begin
    if Text[i] = '-' then Inc(MinusCount);
    if Text[i] = '+' then Inc(PlusCount);
  end;
  Operators := ReplaceAllWideString(Text, '-', '');
  Operators := ReplaceAllWideString(Operators, '+', '');
  if MinusCount mod 2 = 1 then Operators := Operators + '-'
  else if (PlusCount > 0) or (MinusCount > 0) then Operators := Operators + '+';
  Count := Length(Operators);
  MinusCount := 0;
  PlusCount := 0;
  for i := Count downto 1 do
    if GetOperatorRank(Operators[i]) >= MinusCount then
    begin
      PlusCount := i;
      MinusCount := GetOperatorRank(Operators[i]);
    end;
  Result := Operators[PlusCount];
end;
{ @end $4CEB44 }

{ @routine $4CEC98 TCalcParse_NormalizeFragments }
function TCalcParse.NormalizeFragments(const Text: WideString): WideString;
var
  Index, Count: Integer;
  Fragment, Output: WideString;
  Outside: Boolean;
begin
  Output := '';
  Index := 1;
  Count := Length(Text);
  Fragment := '';
  Outside := True;
  while Index <= Count do
  begin
    if Outside then
    begin
      if Text[Index] = '[' then
      begin
        Output := Output + NormalizeScalarFragment(Fragment);
        Fragment := '[';
        Outside := False;
        Inc(Index);
        Continue;
      end
      else if Text[Index] <> '[' then
      begin
        Fragment := Fragment + Text[Index];
        Inc(Index);
        if Index > Count then Output := Output + NormalizeScalarFragment(Fragment);
        Continue;
      end;
    end;
    if not Outside then
    begin
      if (Index > Count) or (Text[Index] = ']') then
      begin
        Output := Output + NormalizeBracketFragment(Fragment + ']');
        Fragment := '';
        Outside := True;
      end
      else Fragment := Fragment + Text[Index];
      Inc(Index);
    end;
  end;
  Result := Output;
end;
{ @end $4CEC98 }

{ @routine $4CEE24 TCalcParse_NormalizeScalarFragment }
function TCalcParse.NormalizeScalarFragment(Text: WideString): WideString;
var
  Previous, Working, Output: WideString;
  i, Count: Integer;
begin
  Previous := '';
  Count := Length(Text);
  for i := 1 to Count do
  begin
    case Text[i] of
      '^': ;
      '+': ;
      '-': ;
      '*': ;
      '/': ;
      '#': ;
      '%': ;
      '$': ;
      'c': ;
      'b': ;
      'e': ;
      'f': ;
      'g': ;
      '=': ;
      '>': ;
      '<': ;
      '&': ;
      '|': ;
      '0'..'9': ;
      ',': ;
      '(': ;
      ')': ;
      ' ': ;
    else Continue;
    end;
    Previous := Previous + Text[i];
  end;
  Text := Previous;
  repeat
    Previous := Text;
    Working := Text;
    repeat
      Text := Working;
      Working := ReplaceAllWideString(Working, ')(', ')*(');
      Working := ReplaceAllWideString(Working, '.', ',');
      Working := ReplaceAllWideString(Working, ',,', ',');
      Working := ReplaceAllWideString(Working, '(,', '(0,');
      Working := ReplaceAllWideString(Working, '),', ')*0,');
      Working := ReplaceAllWideString(Working, ')0', ')*0');
      Working := ReplaceAllWideString(Working, ')1', ')*1');
      Working := ReplaceAllWideString(Working, ')2', ')*2');
      Working := ReplaceAllWideString(Working, ')3', ')*3');
      Working := ReplaceAllWideString(Working, ')4', ')*4');
      Working := ReplaceAllWideString(Working, ')5', ')*5');
      Working := ReplaceAllWideString(Working, ')6', ')*6');
      Working := ReplaceAllWideString(Working, ')7', ')*7');
      Working := ReplaceAllWideString(Working, ')8', ')*8');
      Working := ReplaceAllWideString(Working, ')9', ')*9');
      Working := ReplaceAllWideString(Working, ',(', ',*(');
      Working := ReplaceAllWideString(Working, '0(', '0*(');
      Working := ReplaceAllWideString(Working, '1(', '1*(');
      Working := ReplaceAllWideString(Working, '2(', '2*(');
      Working := ReplaceAllWideString(Working, '3(', '3*(');
      Working := ReplaceAllWideString(Working, '4(', '4*(');
      Working := ReplaceAllWideString(Working, '5(', '5*(');
      Working := ReplaceAllWideString(Working, '6(', '6*(');
      Working := ReplaceAllWideString(Working, '7(', '7*(');
      Working := ReplaceAllWideString(Working, '8(', '8*(');
      Working := ReplaceAllWideString(Working, '9(', '9*(');
    until Text = Working;
    Count := Length(Text);
    Working := '';
    Output := '';
    i := 1;
    while i <= Count do
    begin
      if (GetOperatorRank(Text[i]) > 0) and (i <= Count) then
      begin
        Working := '';
        while (GetOperatorRank(Text[i]) > 0) and (i <= Count) do
        begin
          Working := Working + Text[i];
          Inc(i);
        end;
        Output := Output + CollapseOperatorRun(Working);
      end;
      if GetOperatorRank(Text[i]) < 0 then
      begin
        Working := '';
        while (GetOperatorRank(Text[i]) < 0) and (i <= Count) do
        begin
          Working := Working + Text[i];
          Inc(i);
        end;
        Output := Output + Working;
      end;
    end;
    Text := Output;
    Working := Text;
    repeat
      Text := Working;
      Working := ReplaceAllWideString(Working, '(+', '(');
      Working := ReplaceAllWideString(Working, '(*', '(');
      Working := ReplaceAllWideString(Working, '(/', '(');
      Working := ReplaceAllWideString(Working, '(&', '(');
      Working := ReplaceAllWideString(Working, '(|', '(');
      Working := ReplaceAllWideString(Working, '(#', '(');
      Working := ReplaceAllWideString(Working, '($', '(');
      Working := ReplaceAllWideString(Working, '(%', '(');
      Working := ReplaceAllWideString(Working, '(c', '(');
      Working := ReplaceAllWideString(Working, '(b', '(');
      Working := ReplaceAllWideString(Working, '(e', '(');
      Working := ReplaceAllWideString(Working, '(f', '(');
      Working := ReplaceAllWideString(Working, '(g', '(');
      Working := ReplaceAllWideString(Working, '(<', '(');
      Working := ReplaceAllWideString(Working, '(>', '(');
      Working := ReplaceAllWideString(Working, '(=', '(');
      Working := ReplaceAllWideString(Working, '-)', ')');
      Working := ReplaceAllWideString(Working, '+)', ')');
      Working := ReplaceAllWideString(Working, '*)', ')');
      Working := ReplaceAllWideString(Working, '/)', ')');
      Working := ReplaceAllWideString(Working, '&)', ')');
      Working := ReplaceAllWideString(Working, '%)', ')');
      Working := ReplaceAllWideString(Working, '|)', ')');
      Working := ReplaceAllWideString(Working, '$)', ')');
      Working := ReplaceAllWideString(Working, '#)', ')');
      Working := ReplaceAllWideString(Working, 'c)', ')');
      Working := ReplaceAllWideString(Working, 'b)', ')');
      Working := ReplaceAllWideString(Working, 'e)', ')');
      Working := ReplaceAllWideString(Working, 'f)', ')');
      Working := ReplaceAllWideString(Working, 'g)', ')');
      Working := ReplaceAllWideString(Working, '>)', ')');
      Working := ReplaceAllWideString(Working, '<)', ')');
      Working := ReplaceAllWideString(Working, '=)', ')');
      Working := ReplaceAllWideString(Working, ')(', ')*(');
    until Text = Working;
  until Previous = Text;
  Result := Text;
end;
{ @end $4CEE24 }

{ @routine $4CFDCC TCalcParse_NormalizeBracketFragment }
function TCalcParse.NormalizeBracketFragment(Text: WideString): WideString;
begin
  if ReplaceAllWideString(Text, 'p', '') <> Text then
    Result := NormalizeParameterReference(Text)
  else Result := NormalizeRangeLiteral(Text);
end;
{ @end $4CFDCC }

{ @routine $4CFE60 TCalcParse_NormalizeParameterReference }
function TCalcParse.NormalizeParameterReference(Text: WideString): WideString;
var
  Count, i: Integer;
  Digits: WideString;
begin
  Count := Length(Text);
  Digits := '';
  for i := 1 to Count do
  begin
    if Length(Digits) > 2 then Break;
    if (Text[i] >= '0') and (Text[i] <= '9') then Digits := Digits + Text[i];
  end;
  i := ExtractDigitsToIntW('0' + Digits);
  if i > 0 then Result := '[p' + IntToWideString(i) + ']'
  else
  begin
    Result := '[err]';
    InvalidParameterReference := True;
    HasError := True;
  end;
end;
{ @end $4CFE60 }

{ @routine $4CFFAC TCalcParse_NormalizeRangeLiteral }
function TCalcParse.NormalizeRangeLiteral(Text: WideString): WideString;
var
  i, Count: Integer;
  Clean: WideString;
  Range: TCPDiapazone;
begin
  Clean := '';
  Count := Length(Text);
  for i := 1 to Count do
  begin
    case Text[i] of
      '[', ']': Continue;
      '0'..'9', '-', 'h', ';': ;
    else
      Result := '[err]';
      InvalidRangeLiteral := True;
      HasError := True;
      Exit;
    end;
    Clean := Clean + Text[i];
  end;
  Text := ';' + Clean + ';';
  Clean := Text;
  repeat
    Text := Clean;
    Clean := ReplaceAllWideString(Clean, '--', '');
    Clean := ReplaceAllWideString(Clean, ';;', ';');
    Clean := ReplaceAllWideString(Clean, 'h;', ';');
    Clean := ReplaceAllWideString(Clean, ';h', ';');
    Clean := ReplaceAllWideString(Clean, '-;', ';');
    Clean := ReplaceAllWideString(Clean, '-h', 'h');
    Clean := ReplaceAllWideString(Clean, 'hh', 'h');
  until Text = Clean;
  if (Clean <> ';') and (Length(Text) > 0) then
  begin
    Text[1] := '[';
    Text[Length(Text)] := ']';
    Range := TCPDiapazone.Create;
    Range.LoadFromText(Text);
    Text := Range.ToText;
    Range.Destroy;
    Result := Text;
  end
  else
  begin
    Result := '[err]';
    InvalidRangeLiteral := True;
    HasError := True;
  end;
end;
{ @end $4CFFAC }

{ @routine $4D02B0 TCalcParse_InsertImplicitMultiplication }
function TCalcParse.InsertImplicitMultiplication(Text: WideString): WideString;
var
  Current: WideString;
begin
  Current := Text;
  repeat
    Text := Current;
    Current := ReplaceAllWideString(Current, '-,', '-0,');
    Current := ReplaceAllWideString(Current, ')[', ')*[');
    Current := ReplaceAllWideString(Current, '](', ']*(');
    Current := ReplaceAllWideString(Current, ')(', ')*(');
    Current := ReplaceAllWideString(Current, '][', ']*[');
    Current := ReplaceAllWideString(Current, '],', ']*0,');
    Current := ReplaceAllWideString(Current, ']0', ']*0');
    Current := ReplaceAllWideString(Current, ']1', ']*1');
    Current := ReplaceAllWideString(Current, ']2', ']*2');
    Current := ReplaceAllWideString(Current, ']3', ']*3');
    Current := ReplaceAllWideString(Current, ']4', ']*4');
    Current := ReplaceAllWideString(Current, ']5', ']*5');
    Current := ReplaceAllWideString(Current, ']6', ']*6');
    Current := ReplaceAllWideString(Current, ']7', ']*7');
    Current := ReplaceAllWideString(Current, ']8', ']*8');
    Current := ReplaceAllWideString(Current, ']9', ']*9');
    Current := ReplaceAllWideString(Current, ',[', ',*[');
    Current := ReplaceAllWideString(Current, '0[', '0*[');
    Current := ReplaceAllWideString(Current, '1[', '1*[');
    Current := ReplaceAllWideString(Current, '2[', '2*[');
    Current := ReplaceAllWideString(Current, '3[', '3*[');
    Current := ReplaceAllWideString(Current, '4[', '4*[');
    Current := ReplaceAllWideString(Current, '5[', '5*[');
    Current := ReplaceAllWideString(Current, '6[', '6*[');
    Current := ReplaceAllWideString(Current, '7[', '7*[');
    Current := ReplaceAllWideString(Current, '8[', '8*[');
    Current := ReplaceAllWideString(Current, '9[', '9*[');
  until Text = Current;
  Result := Text;
end;
{ @end $4D02B0 }

{ @routine $4D0940 TCalcParse_FindTopLevelOperator }
function TCalcParse.FindTopLevelOperator(const Text: WideString; TextLength: Integer): Integer;
var
  Rank, BestRank, BestIndex, i, BracketDepth, ParenthesisDepth: Integer;
begin
  BestRank := 0;
  BestIndex := 0;
  BracketDepth := 0;
  ParenthesisDepth := 0;
  for i := 1 to TextLength do
  begin
    if Text[i] = '(' then Inc(ParenthesisDepth);
    if Text[i] = '[' then Inc(BracketDepth);
    if Text[i] = ')' then Dec(ParenthesisDepth);
    if Text[i] = ']' then Dec(BracketDepth);
    if (ParenthesisDepth = 0) and (BracketDepth = 0) then
    begin
      Rank := GetOperatorRank(Text[i]);
      if BestRank <= Rank then
      begin
        BestRank := Rank;
        BestIndex := i;
      end;
    end;
  end;
  Result := BestIndex;
end;
{ @end $4D0940 }

{ @routine $4D09D0 TCalcParse_EvaluateExpression }
function TCalcParse.EvaluateExpression(Text: WideString): TCPVariant;
var
  Count: Integer;
  Inner, LeftText, RightText: WideString;
  i, Index: Integer;
  Left, Right, Value: TCPVariant;
begin
  Value := TCPVariant.Create;
  Left := TCPVariant.Create;
  Right := TCPVariant.Create;
  if not EvaluationError then
  begin
    Count := Length(Text);
    if not Value.TryLoadFromText(Text) then
    begin
      if (Text[1] = '(') and (Text[Count] = ')') and HasBalancedParenthesesInSlice(Text, 2, Count - 1) then
      begin
        Inner := '';
        for i := 2 to Count - 1 do Inner := Inner + Text[i];
        if Length(Inner) = 0 then HasError := True
        else Value.Assign(EvaluateExpression(Inner), False);
      end
      else
      begin
        Index := FindTopLevelOperator(Text, Count);
        if Index < 1 then EvaluationError := True
        else
        begin
          LeftText := '';
          for i := 1 to Index - 1 do LeftText := LeftText + Text[i];
          RightText := '';
          for i := Index + 1 to Count do RightText := RightText + Text[i];
          Right.Assign(EvaluateExpression(RightText), False);
          if not EvaluationError then
          begin
            Left.Assign(EvaluateExpression(LeftText), False);
            if not EvaluationError then
              try
                if Text[Index] = '^' then ApplyPower(Left, Right, Value)
                else if Text[Index] = '+' then ApplyAdd(Left, Right, Value)
                else if Text[Index] = '-' then ApplySubtract(Left, Right, Value)
                else if Text[Index] = '*' then ApplyMultiply(Left, Right, Value)
                else if Text[Index] = '/' then ApplyDivide(Left, Right, Value)
                else if Text[Index] = 'f' then ApplyIntDivide(Left, Right, Value)
                else if Text[Index] = 'g' then ApplyModulo(Left, Right, Value)
                else if Text[Index] = '%' then ApplyPercentChange(Left, Right, Value)
                else if Text[Index] = '$' then ApplyRange(Left, Right, Value)
                else if Text[Index] = '#' then ApplyMembership(Left, Right, Value)
                else if Text[Index] = '>' then ApplyGreaterThan(Left, Right, Value)
                else if Text[Index] = '<' then ApplyLessThan(Left, Right, Value)
                else if Text[Index] = 'c' then ApplyGreaterOrEqual(Left, Right, Value)
                else if Text[Index] = 'b' then ApplyLessOrEqual(Left, Right, Value)
                else if Text[Index] = 'e' then ApplyNotEqual(Left, Right, Value)
                else if Text[Index] = '=' then ApplyEqual(Left, Right, Value)
                else if Text[Index] = '&' then ApplyAnd(Left, Right, Value)
                else if Text[Index] = '|' then ApplyOr(Left, Right, Value);
              except
                on EMathError do
                begin
                  EvaluationError := True;
                  HasError := True;
                end;
                on EInvalidOp do
                begin
                  EvaluationError := True;
                  HasError := True;
                end;
                on EOverflow do
                begin
                  EvaluationError := True;
                  HasError := True;
                end;
                on EZeroDivide do
                begin
                  EvaluationError := True;
                  HasError := True;
                end;
              end;
          end;
        end;
      end;
    end;
  end;
  Result := TCPVariant.Create;
  Result.Assign(Value, False);
  Value.Destroy;
  Right.Destroy;
  Left.Destroy;
end;
{ @end $4D09D0 }

{ @routine $4D0EC8 TCalcParse_Evaluate }
procedure TCalcParse.Evaluate(Parameters: TList);
var
  Value: TCPVariant;
begin
  Value := TCPVariant.Create;
  if HasError then Exit;
  Value.Assign(EvaluateExpression('(' + SubstituteParameters(Parameters) + ')'), False);
  try
    ResultValue := Value.AsInteger;
  except
    on EInvalidOp do
    begin
      EvaluationError := True;
      HasError := True;
      ResultValue := 0;
    end;
  end;
  if EvaluationError then HasError := True;
end;
{ @end $4D0EC8 }

{ @routine $4D0FDC TCalcParse_Prepare }
procedure TCalcParse.Prepare(Text: WideString; DefaultParameterIndex: Integer);
var
  Count, i: Integer;
  Readable: WideString;
begin
  Reset;
  SourceText := Text;
  Text := NormalizeTokens(Text);
  Text := NormalizeFragments(Text);
  Text := InsertImplicitMultiplication(Text);
  Text := ClampNumericLiterals(Text);
  UnbalancedParentheses := not HasBalancedParentheses(Text);
  if UnbalancedParentheses then HasError := True;
  Readable := Text;
  if not HasError then
  begin
    Count := Length(Text);
    if (Count >= 2) and (Text[1] = '(') and (Text[Count] = ')') and
      HasBalancedParenthesesInSlice(Text, 2, Count - 1) then
    begin
      Readable := '';
      for i := 2 to Count - 1 do Readable := Readable + Text[i];
    end;
  end;
  if SourceText <> FormatTokens(Readable) then SourceWasChanged := True;
  if (Text = '') or (Text = '[p' + IntToWideString(DefaultParameterIndex) + ']') then
  begin
    UsesDefaultParameter := True;
    Text := '[p' + IntToWideString(DefaultParameterIndex) + ']';
  end;
  Expression := Text;
end;
{ @end $4D0FDC }

{ @routine $4D11F4 TCalcParse_Create }
constructor TCalcParse.Create;
begin
  Reset;
end;
{ @end $4D11F4 }

{ @routine $4D1228 TCalcParse_Reset }
procedure TCalcParse.Reset;
begin
  SourceText := '';
  Expression := '';
  ResultValue := 0;
  ResetValue10 := 0;
  SourceWasChanged := False;
  UnbalancedParentheses := False;
  InvalidNumericLiteral := False;
  InvalidParameterReference := False;
  InvalidRangeLiteral := False;
  EvaluationError := False;
  UsesDefaultParameter := False;
  HasError := False;
end;
{ @end $4D1228 }

{ @routine $4D1268 TCalcParse_HasBalancedParenthesesInSlice }
function TCalcParse.HasBalancedParenthesesInSlice(const Text: WideString; FirstIndex, LastIndex: Integer): Boolean;
var
  Depth, i: Integer;
  Balanced: Boolean;
begin
  Depth := 0;
  Balanced := True;
  for i := FirstIndex to LastIndex do
  begin
    if Text[i] = '(' then Inc(Depth);
    if Text[i] = ')' then Dec(Depth);
    if Depth < 0 then
    begin
      Balanced := False;
      Break;
    end;
  end;
  if Depth <> 0 then Balanced := False;
  Result := Balanced;
end;
{ @end $4D1268 }

{ @routine $4D12B4 TCalcParse_SubstituteParameters }
function TCalcParse.SubstituteParameters(Parameters: TList): WideString;
var
  i: Integer;
  Text: WideString;
  Parameter: TParameter;
begin
  Text := Expression;
  for i := 1 to Parameters.Count do
  begin
    Parameter := Parameters[i - 1];
    if Parameter.Value < 0 then
      Text := ReplaceAllWideString(Text, '[p' + IntToWideString(i) + ']', '(0' + IntToWideString(Parameter.Value) + ')')
    else Text := ReplaceAllWideString(Text, '[p' + IntToWideString(i) + ']', IntToWideString(Parameter.Value));
  end;
  Result := Text;
end;
{ @end $4D12B4 }

{ @routine $4D1438 TCalcParse_HasBalancedParentheses }
function TCalcParse.HasBalancedParentheses(const Text: WideString): Boolean;
var
  Balanced: Boolean;
begin
  Balanced := HasBalancedParenthesesInSlice(Text, 1, Length(Text));
  Result := Balanced;
end;
{ @end $4D1438 }

{ @routine $4D1458 TCalcParse_ClampNumericLiterals }
function TCalcParse.ClampNumericLiterals(Text: WideString): WideString;
var
  Index, Count: Integer;
  Value: Extended;
  Output: WideString;
  Digits, Replacement: AnsiString;
  SavedSeparator: AnsiChar;
begin
  Index := 1;
  Count := Length(Text);
  Digits := '';
  Output := '';
  Value := 0;
  while Index <= Count do
  begin
    if ((Text[Index] >= '0') and (Text[Index] <= '9')) or (Text[Index] = ',') then
      Digits := AnsiString(WideString(Digits) + Text[Index])
    else if Digits <> '' then
    begin
      SavedSeparator := SysUtils.DecimalSeparator;
      try
        SysUtils.DecimalSeparator := ',';
        Value := SysUtils.StrToFloat(Digits);
        SysUtils.DecimalSeparator := SavedSeparator;
      except
        on EConvertError do
        begin
          HasError := True;
          InvalidNumericLiteral := True;
          SysUtils.DecimalSeparator := SavedSeparator;
          Exit;
        end;
      end;
        if Value > 999999999 then Replacement := '999999999'
        else if (Value < 0.0001) and (Value <> 0) then Replacement := '0.0001'
        else Replacement := Digits;
        Output := Output + WideString(Replacement) + Text[Index];
        Digits := '';
    end
    else Output := Output + Text[Index];
    Inc(Index);
  end;
  Result := Output;
end;
{ @end $4D1458 }

end.
