unit WStringUtils;
// Shared string helpers before NoSteamAchievemens. WStringUtils is the native
// linked unit in this dependency family; attribution is inferred from that context.

interface

type
  PStartupWideString = ^WideString;
function AllocateStartupWideString(Length: Integer): PStartupWideString; // @addr $4C66B0
function TruncateStartupWideString(var Text: PStartupWideString): PStartupWideString; // @addr $4C66D4 @note "Shrinks a caller-provided WideString to its first zero. Requires a valid pointer and a terminator within the buffer."
function FreeStartupWideString(var Text: PStartupWideString): Boolean; // @addr $4C66F4 Does not clear the disposed pointer.

implementation

{ @routine $4C66B0 AllocateStartupWideString }
function AllocateStartupWideString(Length: Integer): PStartupWideString;
begin
  New(Result);
  SetLength(Result^, Length);
end;
{ @end $4C66B0 }

{ @routine $4C66D4 TruncateStartupWideString }
function TruncateStartupWideString(var Text: PStartupWideString): PStartupWideString;
var Count: Integer;
begin
  Count := 0;
  while Text^[Count + 1] <> #0 do Inc(Count);
  SetLength(Text^, Count);
  Result := Text;
end;
{ @end $4C66D4 }

{ @routine $4C66F4 FreeStartupWideString }
function FreeStartupWideString(var Text: PStartupWideString): Boolean;
begin
  Result := False;
  if Text = nil then Exit;
  Dispose(Text);
  Result := True;
end;
{ @end $4C66F4 }

end.
