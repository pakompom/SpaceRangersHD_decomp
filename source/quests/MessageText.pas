unit MessageText;

interface

uses EC_BlockPar;

type
  TQuestMessages = class(TObject) // @size 0x08
  public
    Entries: TBlockParEC; // @offset 0x04
    constructor Create; // @addr $4729D0
    destructor Destroy; override; // @addr $472A14
    function GetText(Path: WideString): WideString; // @addr 0x00472A4C @note "Returns Path when an intermediate block is missing; a missing final string parameter raises."
    function GetTextOrKey(Key: WideString): WideString; // @addr $472B28 @note "Looks up a direct parameter; returns Key when absent."
  end;

var
  QuestMessages: TQuestMessages; // @addr $819E18

implementation

uses EC_Str;

{ @routine $4729D0 TQuestMessages_Create }
constructor TQuestMessages.Create;
begin
  inherited Create;
  Entries := TBlockParEC.Create;
end;
{ @end $4729D0 }

{ @routine $472A14 TQuestMessages_Destroy }
destructor TQuestMessages.Destroy;
begin
  if Entries <> nil then
  begin
    Entries.Free;
    Entries := nil;
  end;
  inherited Destroy;
end;
{ @end $472A14 }

{ @routine $472A4C TQuestMessages_GetText }
function TQuestMessages.GetText(Path: WideString): WideString;
var
  i, PartCount: Integer;
  Name: WideString;
  Block: TBlockParEC;
begin
  Result := Path;
  PartCount := CountDelimitedPartsW(Path, '.');
  Block := Entries;
  for i := 0 to PartCount - 2 do
  begin
    Name := ExtractDelimitedPartW(Path, i, '.');
    if Block.CountBlocks(Name) <= 0 then Exit;
    Block := Block.GetBlock(Name);
  end;
  Name := ExtractDelimitedPartW(Path, PartCount - 1, '.');
  Result := Block.GetParam(Name);
end;
{ @end $472A4C }

{ @routine $472B28 TQuestMessages_GetTextOrKey }
function TQuestMessages.GetTextOrKey(Key: WideString): WideString;
begin
  if Entries.CountParams(Key) > 0 then
    Result := Entries.GetParam(Key)
  else
    Result := Key;
end;
{ @end $472B28 }

end.
