unit ExceptionInfo;
// Hex helpers in the inferred ExceptionInfo region. Wider unit ownership remains inferred.

interface

uses SysUtils;

type
  TRaiseExceptionCallback = procedure (Code: Cardinal; Flags: Cardinal; ArgumentCount: Cardinal; Arguments: Pointer); stdcall;

const
  ExportHexDigits: array[0..15] of WideChar = ('0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'); // @addr $80F5F0

var
  ReportingException: Boolean = False; // @addr $80F610
  PreviousRaiseException: TRaiseExceptionCallback = nil; // @addr $80F614
function HexDigit(Value: Byte): WideChar; // @addr $5D7B4C
function ByteToHexText(Value: Byte): WideString; // @addr $5D7B5C
function ExceptionLogTimestamp: AnsiString; // @addr $5D7B98
procedure ReportUnhandledException(E: Exception; var Handled: Boolean); // @addr $5D7C1C
procedure RaiseExceptionWithLogging(Code: Cardinal; Flags: Cardinal; ArgumentCount: Cardinal; Arguments: Pointer); stdcall; // @addr $5D7EAC

implementation

// @unit-initialization $8068D8
// @unit-finalization $5D7F6C

uses Windows, GR_Main, BlockParException, BreakMessageGIException;

{ @routine $5D7B4C HexDigit }
function HexDigit(Value: Byte): WideChar;
begin
  Result := ExportHexDigits[Value and $F];
end;
{ @end $5D7B4C }

function HexDigitAt(Value: Byte; Index: Integer): WideChar; inline;
begin
  Result := HexDigit(Value shr (Index * 4));
end;

{ @routine $5D7B5C ByteToHexText }
function ByteToHexText(Value: Byte): WideString;
begin
  SetLength(Result, 2);
  Result[1] := HexDigitAt(Value, 1);
  Result[2] := HexDigitAt(Value, 0);
end;
{ @end $5D7B5C }

{ @routine $5D7B98 ExceptionLogTimestamp }
function ExceptionLogTimestamp: AnsiString;
var Time: TDateTime; Text: AnsiString;
begin
  Time := Now;
  DateTimeToString(Text, 'yyyy.mm.dd hh.nn.ss.zzz', Time);
  Result := Text;
end;
{ @end $5D7B98 }

{ @routine $5D7C1C ReportUnhandledException }
procedure ReportUnhandledException(E: Exception; var Handled: Boolean);
var TargetName, SourceName: WideString;
begin
  if E is EBreakMessageGI then Handled := False
  else begin
    if E is EBlockPar then
      if not (E as EBlockPar).IsReportable then Handled := False;
    AppendLogLineThreadSafe('Exception ' + E.ClassName + ' with message ' + E.Message);
    Handled := False;
    if SuppressExceptionLogCopy then SuppressExceptionLogCopy := False
    else begin
      CreateDir(GetGameUserDirectory + 'Errors');
      TargetName := GetGameUserDirectory + 'Errors\' + ExceptionLogTimestamp + '.log';
      SourceName := GetGameUserDirectory + '########.log';
      CopyFileW(PWideChar(SourceName), PWideChar(TargetName), False);
    end;
  end;
end;
{ @end $5D7C1C }

{ @routine $5D7EAC RaiseExceptionWithLogging }
procedure RaiseExceptionWithLogging(Code, Flags, ArgumentCount: Cardinal; Arguments: Pointer); stdcall;
var Handled: Boolean;
begin
  if not Assigned(PreviousRaiseException) then Exit;
    if ReportingException then PreviousRaiseException(Code, Flags, ArgumentCount, Arguments)
    else begin
      ReportingException := True;
      try
        try
          PreviousRaiseException(Code, Flags, ArgumentCount, Arguments);
        except
          on E: Exception do begin
            Handled := False;
            ReportUnhandledException(E, Handled);
            if not Handled then raise;
          end;
        end;
      finally
        ReportingException := False;
      end;
    end;
end;
{ @end $5D7EAC }

initialization
  PreviousRaiseException := TRaiseExceptionCallback(System.RaiseExceptionProc);
  System.RaiseExceptionProc := @RaiseExceptionWithLogging;
end.
