unit EC_BlockPar;

interface

uses EC_Buf, EC_Struct;

type
  TBlockParEC = class;
  {$Z4}
  TConfigEntryKind = (config_comment = 0, config_parameter = 1, config_block = 2); // @size 0x04
  TBlockParElEC = class(TObjectEx) // @size 0x2C
  public
    Prev: TBlockParElEC; // @offset 0x04
    Next: TBlockParElEC; // @offset 0x08
    OwnerBlock: TBlockParEC; // @offset 0x0C
    ItemType: TConfigEntryKind; // @offset 0x10
    Name: WideString; // @offset 0x14
    StringValue: WideString; // @offset 0x18
    Comment: WideString; // @offset 0x1C
    ChildBlock: TBlockParEC; // @offset 0x20
    // Sorted entries group equal names and kinds; GroupCount is valid at the head.
    GroupIndex: Integer; // @offset 0x24
    GroupCount: Integer; // @offset 0x28

    constructor Create; // @addr 0x007B1E9C
    destructor Destroy; override; // @addr 0x007B1ED4
    procedure Clear; // @addr 0x007B1F00 @note "Frees ChildBlock; links and index metadata remain unchanged."
    procedure MakeChildBlock; // @addr 0x007B1F34 @note "Replaces the owned child; caller must update owner counts and index."
    procedure CopyFrom(Source: TBlockParElEC); // @addr 0x007B1F68 @note "Deep-copies ChildBlock; links and index metadata remain unchanged."
  end;

  TBlockParEC = class(TObjectEx) // @size 0x24
  public
    FirstEntry: TBlockParElEC; // @offset 0x04
    LastEntry: TBlockParElEC; // @offset 0x08
    EntryCount: Integer; // @offset 0x0C
    StringParamCount: Integer; // @offset 0x10
    ChildBlockCount: Integer; // @offset 0x14
    UseSortedIndex: Boolean; // @offset 0x18
    // Delphi dynamic array; ordered by case-sensitive name, then kind.
    SortedEntries: array of TBlockParElEC; // @offset 0x1C
    SortedEntryCount: Integer; // @offset 0x20

    constructor Create; // @addr 0x007B1FC8
    destructor Destroy; override; // @addr 0x007B2004
    procedure Clear; // @addr 0x007B2030 @note "Preserves UseSortedIndex."
    procedure CopyFrom(Source: TBlockParEC); // @addr 0x007B207C
    function AddEntry: TBlockParElEC; // @addr 0x007B20DC @note "Caller must maintain kind counts and the sorted index."
    procedure DeleteEntry(Entry: TBlockParElEC); // @addr 0x007B2114 @note "Frees Entry but leaves its sorted-index entry intact."
    function FindEntryByPath(const Path: WideString; RaiseIfMissing: Boolean): TBlockParElEC; // @addr 0x007B22E0 @note "Dot, slash and backslash separate components; a :number suffix selects a zero-based occurrence."
    function FindSortedNameRangeStartIndex(const EntryName: WideString): Integer; // @addr 0x007B2520 @note "Returns -1 when absent."
    function PrepareSortedInsertion(Entry: TBlockParElEC): Integer; // @addr 0x007B25B8 @note "Also updates duplicate-group metadata."
    procedure InsertIntoSortedIndex(Entry: TBlockParElEC); // @addr 0x007B26C0
    procedure RemoveFromSortedIndex(Entry: TBlockParElEC); // @addr 0x007B2728

    // Params are string entries; blocks have separate accessors. ByPath traverses
    // subtrees, while ParamName addresses a direct child. OrMarker returns
    // '[name]' or '[path]' when missing; ordinary getters raise instead.
    function GetParamByPath(const Path: WideString): WideString; // @addr 0x007B2804
    function GetParamByPathOrMarker(const Path: WideString): WideString; // @addr 0x007B28BC @note "Returns a marker containing Path when lookup fails, including caught exceptions."
    function CountParamsByPath(const Path: WideString): Integer; // @addr 0x007B2964 @note "Creates missing intermediate subtrees."
    function AddParam(const ParamName: WideString; const ParamValue: WideString): TBlockParElEC; // @addr 0x007B2A18
    procedure SetParam(const ParamName: WideString; const ParamValue: WideString); // @addr 0x007B2A60 @note "Only the first match is affected; raises when absent."
    procedure SetOrAddParam(const ParamName: WideString; const ParamValue: WideString); // @addr 0x007B2B40
    procedure DeleteParam(const ParamName: WideString); // @addr 0x007B2B88 @note "Only the first match is affected; raises when absent."
    procedure DeleteChildBlock(const BlockName: WideString); // @addr 0x007B2C78 @note "Only the first match is affected; raises when absent."
    function GetParam(const ParamName: WideString): WideString; // @addr 0x007B2D6C
    function GetParamOrMarker(const ParamName: WideString): WideString; // @addr 0x007B2E4C
    function GetParamCount: Integer; // @addr 0x007B2EAC
    function CountParams(const ParamName: WideString): Integer; // @addr 0x007B2EB0
    // GetParamValue/GetParamName take zero-based string-entry indexes.
    // Kind-specific indexes use sorted order only when all entries have that kind.
    function GetParamValue(Index: Integer): WideString; // @addr 0x007B2F1C
    function GetParamName(Index: Integer): WideString; // @addr 0x007B2FFC
    function AddBlockByPath(const Path: WideString): TBlockParEC; // @addr 0x007B30E0 @note "Nested insertion updates the receiver's index and block count."
    function GetBlockByPath(const Path: WideString): TBlockParEC; // @addr 0x007B31C4 @note "Raises when Path is absent or is not a block."
    function FindBlockByPath(const Path: WideString): TBlockParEC; // @addr 0x007B3290
    function GetOrAddBlockByPath(const Path: WideString): TBlockParEC; // @addr 0x007B32A8
    function AddChildBlock(const BlockName: WideString): TBlockParEC; // @addr 0x007B32C8
    function GetBlock(const BlockName: WideString): TBlockParEC; // @addr 0x007B3304 @note "Raises when absent."
    function FindBlock(const BlockName: WideString): TBlockParEC; // @addr 0x007B33E0
    function GetBlockCount: Integer; // @addr 0x007B3414
    function CountBlocks(const BlockName: WideString): Integer; // @addr 0x007B3418
    function GetBlockByIndex(Index: Integer): TBlockParEC; // @addr 0x007B3484
    function GetBlockNameByIndex(Index: Integer): WideString; // @addr 0x007B3550

    function GetEntryCount: Integer; // @addr 0x007B3634
    // Mixed-kind indexes use the sorted array only when it covers every entry.
    function GetEntryKindByIndex(Index: Integer): TConfigEntryKind; // @addr 0x007B3638
    function GetEntryBlockByIndex(Index: Integer): TBlockParEC; // @addr 0x007B3700
    function GetEntryStringByIndex(Index: Integer): WideString; // @addr 0x007B3834
    function GetEntryNameByIndex(Index: Integer): WideString; // @addr 0x007B3974

    // Text writers append at Dest.Position. Sorted applies only with UseSortedIndex.
    procedure WriteWideText(Dest: TBufEC; Indent: Integer; Sorted: Boolean); // @addr 0x007B3CAC @note "Uses four spaces per indentation level and CRLF line endings."
    procedure WriteAnsiText(Dest: TBufEC; Indent: Integer; Sorted: Boolean); // @addr 0x007B3F70 @note "Uses tabs for indentation and CRLF line endings."
    procedure WriteTextBuffer(Dest: TBufEC; AnsiText: Boolean; Sorted: Boolean); // @addr 0x007B3FE4 @note "Wide output starts with a UTF-16LE BOM."
    procedure SaveTextFile(FileName: PWideChar; AnsiText: Boolean; Sorted: Boolean); // @addr 0x007B4024 @note "Creates or truncates FileName."
    // Text parsers append entries; they do not clear the existing tree.
    procedure ParseTextBuffer(Buf: TBufEC; const InitialText: WideString; AnsiText: Boolean; PreserveComments: Boolean); // @addr 0x007B4108
    procedure LoadFromTextBufferWithEncodingProbe(Buf: TBufEC; PreserveComments: Boolean); // @addr 0x007B4514 @note "Does nothing with at most two bytes remaining; otherwise consumes a UTF-16LE BOM or parses ANSI text."
    procedure LoadFromTextFileWithEncodingProbe(FileName: PWideChar; PreserveComments: Boolean); // @addr 0x007B4564
    procedure MergeFrom(Source: TBlockParEC); // @addr 0x007B45C8 @note "Replaces all same-name string parameters; matches duplicate child blocks by occurrence and merges them recursively."
    function ConcatenateValues: WideString; // @addr 0x007B4738 @note "Omits names and wraps child values in braces; text-only entries are not accepted."
    procedure LoadFromDecodedBuffer(Buf: TBufEC); // @addr 0x007B4808 @note "Replaces existing contents; trusts sorted-group metadata from the stream."
    procedure LoadFromEncryptedDatFile(const FileName: WideString); // @addr 0x007B494C @note "An inner checksum mismatch leaves the tree unchanged."

    property ParamCount: Integer read GetParamCount;
    property Params[const Name: WideString]: WideString read GetParam write SetParam;
    property ParamNames[Index: Integer]: WideString read GetParamName;
    property ParamValues[Index: Integer]: WideString read GetParamValue;
    property BlockCount: Integer read GetBlockCount;
    property Blocks[Index: Integer]: TBlockParEC read GetBlockByIndex;
    property BlockNames[Index: Integer]: WideString read GetBlockNameByIndex;
    property Count: Integer read GetEntryCount;
    property EntryKinds[Index: Integer]: TConfigEntryKind read GetEntryKindByIndex;
    property EntryNames[Index: Integer]: WideString read GetEntryNameByIndex;
    property EntryStrings[Index: Integer]: WideString read GetEntryStringByIndex;
    property EntryBlocks[Index: Integer]: TBlockParEC read GetEntryBlockByIndex;
  end;

const
  BlockDatSeedKey: Cardinal = $B1E8C689; // @addr $812F04
  BlockDatCrcKey1: Cardinal = $7DB6C99D; // @addr $812F08
  BlockDatCrcKey2: Cardinal = $C83FCBF3; // @addr $812F0C

implementation

uses EC_File, aMyFunction, BlockParException, GR_Main, EC_Str, GlobalsV, SysUtils, Windows;

const
  Utf16LittleEndianBom = $FEFF;
  WideTextIndentWidth = 4;

{ @routine $7B1E9C TBlockParElEC_Create }
constructor TBlockParElEC.Create;
begin
  inherited Create;
end;
{ @end $7B1E9C }

{ @routine $7B1ED4 TBlockParElEC_Destroy }
destructor TBlockParElEC.Destroy;
begin
  Clear;
  inherited Destroy;
end;
{ @end $7B1ED4 }

{ @routine $7B1F00 TBlockParElEC_Clear }
procedure TBlockParElEC.Clear;
begin
  if ChildBlock <> nil then
  begin
    ChildBlock.Free;
    ChildBlock := nil;
  end;
  ItemType := config_comment;
  Name := '';
  StringValue := '';
  Comment := '';
end;
{ @end $7B1F00 }

{ @routine $7B1F34 TBlockParElEC_MakeChildBlock }
procedure TBlockParElEC.MakeChildBlock;
begin
  if ChildBlock <> nil then
  begin
    ChildBlock.Free;
    ChildBlock := nil;
  end;
  ChildBlock := TBlockParEC.Create;
  ItemType := config_block;
  StringValue := '';
end;
{ @end $7B1F34 }

{ @routine $7B1F68 TBlockParElEC_CopyFrom }
procedure TBlockParElEC.CopyFrom(Source: TBlockParElEC);
begin
  Clear;
  ItemType := Source.ItemType;
  Name := Source.Name;
  StringValue := Source.StringValue;
  Comment := Source.Comment;
  ChildBlock := nil;
  if Source.ChildBlock <> nil then
  begin
    ChildBlock := TBlockParEC.Create;
    ChildBlock.CopyFrom(Source.ChildBlock);
  end;
end;
{ @end $7B1F68 }

{ @routine $7B1FC8 TBlockParEC_Create }
constructor TBlockParEC.Create;
begin
  inherited Create;
  UseSortedIndex := True;
end;
{ @end $7B1FC8 }

{ @routine $7B2004 TBlockParEC_Destroy }
destructor TBlockParEC.Destroy;
begin
  Clear;
  inherited Destroy;
end;
{ @end $7B2004 }

{ @routine $7B2030 TBlockParEC_Clear }
procedure TBlockParEC.Clear;
var Entry, Removed: TBlockParElEC;
begin
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    Removed := Entry;
    Entry := Entry.Next;
    Removed.Free;
  end;
  FirstEntry := nil;
  LastEntry := nil;
  EntryCount := 0;
  StringParamCount := 0;
  ChildBlockCount := 0;
  SortedEntries := nil;
  SortedEntryCount := 0;
end;
{ @end $7B2030 }

{ @routine $7B207C TBlockParEC_CopyFrom }
procedure TBlockParEC.CopyFrom(Source: TBlockParEC);
var Entry, Added: TBlockParElEC;
begin
  Clear;
  UseSortedIndex := Source.UseSortedIndex;
  Entry := Source.FirstEntry;
  while Entry <> nil do
  begin
    Added := AddEntry;
    Added.CopyFrom(Entry);
    if UseSortedIndex then InsertIntoSortedIndex(Added);
    if Entry.ItemType = config_parameter then Inc(StringParamCount)
    else if Entry.ItemType = config_block then Inc(ChildBlockCount);
    Entry := Entry.Next;
  end;
end;
{ @end $7B207C }

{ @routine $7B20DC TBlockParEC_AddEntry }
function TBlockParEC.AddEntry: TBlockParElEC;
var Entry: TBlockParElEC;
begin
  Entry := TBlockParElEC.Create;
  Entry.OwnerBlock := Self;
  if LastEntry <> nil then LastEntry.Next := Entry;
  Entry.Prev := LastEntry;
  Entry.Next := nil;
  LastEntry := Entry;
  if FirstEntry = nil then FirstEntry := Entry;
  Inc(EntryCount);
  Result := Entry;
end;
{ @end $7B20DC }

{ @routine $7B2114 TBlockParEC_DeleteEntry }
procedure TBlockParEC.DeleteEntry(Entry: TBlockParElEC);
begin
  if Entry.Prev <> nil then Entry.Prev.Next := Entry.Next;
  if Entry.Next <> nil then Entry.Next.Prev := Entry.Prev;
  if LastEntry = Entry then LastEntry := Entry.Prev;
  if FirstEntry = Entry then FirstEntry := Entry.Next;
  Dec(EntryCount);
  if Entry.ItemType = config_parameter then Dec(StringParamCount)
  else if Entry.ItemType = config_block then Dec(ChildBlockCount);
  Entry.Free;
end;
{ @end $7B2114 }

{ @routine $7B22E0 TBlockParEC_FindEntryByPath }
function TBlockParEC.FindEntryByPath(const Path: WideString; RaiseIfMissing: Boolean): TBlockParElEC;
var
  Cursor, PathLength, Start, PartLength, Occurrence: Integer;
  Index, Seen: Integer;
  Entry: TBlockParElEC;
  Block: TBlockParEC;

  // @nested $7B2168 NextBlockPathComponent
  function NextBlockPathComponent: Boolean; // @addr 0x007B2168 @ida "bool __cdecl $name(void *ParentFrame);" @note "Nested helper of TBlockParEC.FindEntryByPath."
  var
    Ch: WideChar;
    i: Integer;
  begin
    if Cursor >= PathLength then
    begin
      Result := False;
      Exit;
    end;
    Start := Cursor;
    i := Start;
    while PathLength > i do
    begin
      Ch := Path[i + 1];
      if (Ch = '.') or (Ch = '/') or (Ch = '\') then Break;
      Inc(i);
    end;
    PartLength := i - Start;
    Cursor := i + 1;
    Result := True;
  end;

  // @nested $7B21D8 ParseBlockPathOccurrence
  procedure ParseBlockPathOccurrence; // @addr 0x007B21D8 @ida "void __cdecl $name(void *ParentFrame);" @note "Nested helper of TBlockParEC.FindEntryByPath."
  var i, Limit: Integer;
      Ch: WideChar;
  begin
    Occurrence := 0;
    i := Start;
    Limit := Start + PartLength;
    while i < Limit do
    begin
      if Path[i + 1] = ':' then
      begin
        PartLength := i - Start;
        Inc(i);
        while i < Limit do
        begin
          Ch := Path[i + 1];
          if (Ch >= '0') and (Ch <= '9') then Occurrence := Occurrence * 10 + (Ord(Ch) - Ord('0'));
          Inc(i);
        end;
        Break;
      end;
      Inc(i);
    end;
  end;

  // @nested $7B2258 MatchBlockPathComponent
  function MatchBlockPathComponent(Name: WideString): Boolean; // @addr 0x007B2258 @ida "bool __usercall $name@<al>(unsigned __int16 *Name@<eax>, void *ParentFrame);" @note "Nested helper of TBlockParEC.FindEntryByPath; native clones its value parameter."
  begin
    if Length(Name) <> PartLength then Result := False
    else Result := SysUtils.CompareMem(PWideChar(Path) + Start, PWideChar(Name), PartLength * SizeOf(WideChar));
  end;

begin
  PathLength := Length(Path);
  Cursor := 0;
  Block := Self;
  Entry := nil;
  while NextBlockPathComponent do
  begin
    ParseBlockPathOccurrence;
    if Block.UseSortedIndex then
    begin
      Entry := nil;
      Index := Block.FindSortedNameRangeStartIndex(Copy(Path, Start + 1, PartLength));
      if Index >= 0 then
      begin
        Entry := Block.SortedEntries[Index];
        if Occurrence <> 0 then
        begin
          if Occurrence < Entry.GroupCount then Entry := Block.SortedEntries[Index + Occurrence]
          else Entry := nil;
        end;
      end;
    end
    else
    begin
      Entry := Block.FirstEntry;
      Seen := 0;
      while (Seen <= Occurrence) and (Entry <> nil) do
      begin
        while Entry <> nil do
        begin
          if MatchBlockPathComponent(Entry.Name) then
          begin
            if Seen < Occurrence then Entry := Entry.Next;
            Break;
          end;
          Entry := Entry.Next;
        end;
        Inc(Seen);
      end;
    end;
    if Entry = nil then
    begin
      if RaiseIfMissing then raise EBlockPar.Create('GetEl. Path=' + Path, False);
      Result := nil;
      Exit;
    end;
    if Cursor >= PathLength then Break;
    if Entry.ItemType <> config_block then
    begin
      if RaiseIfMissing then raise EBlockPar.Create('GetEl. Path=' + Path, False);
      Result := nil;
      Exit;
    end;
    Block := Entry.ChildBlock;
  end;
  if Entry = nil then
  begin
    if RaiseIfMissing then raise EBlockPar.Create('GetEl. Path=' + Path, False);
    Result := nil;
    Exit;
  end;
  Result := Entry;
end;
{ @end $7B22E0 }

{ @routine $7B2520 TBlockParEC_FindSortedNameRangeStartIndex }
function TBlockParEC.FindSortedNameRangeStartIndex(const EntryName: WideString): Integer;
var Low, High, Middle, Order: Integer;
    Entry: TBlockParElEC;
begin
  if SortedEntryCount < 1 then
  begin
    Result := -1;
    Exit;
  end;
  Low := 0;
  High := SortedEntryCount - 1;
  while True do
  begin
    Middle := (High - Low) div 2 + Low;
    Entry := SortedEntries[Middle];
    Order := CompareWideChars(PWideChar(EntryName), PWideChar(Entry.Name));
    if Order = 0 then
    begin
      Result := Middle - Entry.GroupIndex;
      Exit;
    end
    else if Order < 0 then High := Middle - 1 else Low := Middle + 1;
    if High < Low then Break;
  end;
  Result := -1;
end;
{ @end $7B2520 }

{ @routine $7B25B8 TBlockParEC_PrepareSortedInsertion }
function TBlockParEC.PrepareSortedInsertion(Entry: TBlockParElEC): Integer;
var Low, High, Middle, Order: Integer;
    Existing: TBlockParElEC;
begin
  if SortedEntryCount <= 0 then
  begin
    Result := 0;
    Entry.GroupIndex := 0;
    Entry.GroupCount := 1;
    Exit;
  end;
  Low := 0;
  High := SortedEntryCount - 1;
  while True do
  begin
    Middle := (High - Low) shr 1 + Low;
    Existing := SortedEntries[Middle];
    Order := CompareWideChars(PWideChar(Entry.Name), PWideChar(Existing.Name));
    if Order = 0 then Order := Integer(Entry.ItemType) - Integer(Existing.ItemType);
    if Order = 0 then
    begin
      if Existing.GroupIndex <> 0 then
      begin
        Result := Middle - Existing.GroupIndex;
        Existing := SortedEntries[Result];
      end
      else Result := Middle;
      Entry.GroupIndex := Existing.GroupCount;
      Result := Result + Existing.GroupCount;
      Inc(Existing.GroupCount);
      Exit;
    end;
    if Order < 0 then High := Middle - 1 else Low := Middle + 1;
    if High < Low then Break;
  end;
  if Order < 0 then Result := Middle else Result := Middle + 1;
  Entry.GroupIndex := 0;
  Entry.GroupCount := 1;
end;
{ @end $7B25B8 }

{ @routine $7B26C0 TBlockParEC_InsertIntoSortedIndex }
procedure TBlockParEC.InsertIntoSortedIndex(Entry: TBlockParElEC);
var Index: Integer;
begin
  SetLength(SortedEntries, SortedEntryCount + 1);
  Index := PrepareSortedInsertion(Entry);
  if Index >= SortedEntryCount then
  begin
    SortedEntries[SortedEntryCount] := Entry;
    Inc(SortedEntryCount);
  end
  else
  begin
    Windows.MoveMemory(@SortedEntries[Index + 1], @SortedEntries[Index], (SortedEntryCount - Index) * SizeOf(SortedEntries[0]));
    SortedEntries[Index] := Entry;
    Inc(SortedEntryCount);
  end;
end;
{ @end $7B26C0 }

{ @routine $7B2728 TBlockParEC_RemoveFromSortedIndex }
procedure TBlockParEC.RemoveFromSortedIndex(Entry: TBlockParElEC);
var i, Index: Integer;
    Head: TBlockParElEC;
begin
  Index := 0;
  while Index < SortedEntryCount do
  begin
    if SortedEntries[Index] = Entry then
    begin
      Head := SortedEntries[Index - Entry.GroupIndex];
      for i := Index + 1 to Index - Entry.GroupIndex + Head.GroupCount - 1 do
        Dec(SortedEntries[i].GroupIndex);
      Dec(Head.GroupCount);
      if Entry.GroupIndex = 0 then
        if Head.GroupCount > 0 then SortedEntries[Index + 1].GroupCount := Entry.GroupCount;
      if Index < SortedEntryCount - 1 then
        Windows.MoveMemory(@SortedEntries[Index], @SortedEntries[Index + 1], (SortedEntryCount - Index - 1) * SizeOf(SortedEntries[0]));
      Dec(SortedEntryCount);
      SetLength(SortedEntries, SortedEntryCount);
      Exit;
    end;
    Inc(Index);
  end;
end;
{ @end $7B2728 }

{ @routine $7B2804 TBlockParEC_GetParamByPath }
function TBlockParEC.GetParamByPath(const Path: WideString): WideString;
var Entry: TBlockParElEC;
begin
  Entry := FindEntryByPath(Path, True);
  if Entry.ItemType <> config_parameter then raise Exception.Create('Par_Get. Path=' + Path);
  Result := Entry.StringValue;
end;
{ @end $7B2804 }

{ @routine $7B28BC TBlockParEC_GetParamByPathOrMarker }
function TBlockParEC.GetParamByPathOrMarker(const Path: WideString): WideString;
var Entry: TBlockParElEC;
begin
  try
    Entry := FindEntryByPath(Path, True);
  except
    Result := '[' + Path + ']';
    Exit;
  end;
  if (Entry <> nil) and (Entry.ItemType = config_parameter) then Result := Entry.StringValue
  else Result := '[' + Path + ']';
end;
{ @end $7B28BC }

{ @routine $7B2964 TBlockParEC_CountParamsByPath }
function TBlockParEC.CountParamsByPath(const Path: WideString): Integer;
var Count: Integer;
    Part: WideString;
    Block: TBlockParEC;
begin
  Count := CountDelimitedPartsW(Path, './\');
  if Count > 1 then
  begin
    Block := GetOrAddBlockByPath(ExtractDelimitedRangeW(Path, 0, Count - 2, './\'));
    Part := ExtractDelimitedPartW(Path, Count - 1, './\');
  end
  else
  begin
    Part := Path;
    Block := Self;
  end;
  Result := Block.CountParams(Part);
end;
{ @end $7B2964 }

{ @routine $7B2A18 TBlockParEC_AddParam }
function TBlockParEC.AddParam(const ParamName, ParamValue: WideString): TBlockParElEC;
var Entry: TBlockParElEC;
begin
  Entry := AddEntry;
  Entry.ItemType := config_parameter;
  Entry.Name := ParamName;
  Entry.StringValue := ParamValue;
  if UseSortedIndex then InsertIntoSortedIndex(Entry);
  Inc(StringParamCount);
  Result := Entry;
end;
{ @end $7B2A18 }

{ @routine $7B2A60 TBlockParEC_SetParam }
procedure TBlockParEC.SetParam(const ParamName, ParamValue: WideString);
var Entry: TBlockParElEC;
begin
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if (Entry.Name = ParamName) and (Entry.ItemType = config_parameter) then
    begin
      Entry.StringValue := ParamValue;
      Exit;
    end;
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.Par_Set. name=' + ParamName);
end;
{ @end $7B2A60 }

{ @routine $7B2B40 TBlockParEC_SetOrAddParam }
procedure TBlockParEC.SetOrAddParam(const ParamName, ParamValue: WideString);
var Entry: TBlockParElEC;
begin
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if (Entry.Name = ParamName) and (Entry.ItemType = config_parameter) then
    begin
      Entry.StringValue := ParamValue;
      Exit;
    end;
    Entry := Entry.Next;
  end;
  AddParam(ParamName, ParamValue);
end;
{ @end $7B2B40 }

{ @routine $7B2B88 TBlockParEC_DeleteParam }
procedure TBlockParEC.DeleteParam(const ParamName: WideString);
var Entry: TBlockParElEC;
begin
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if (Entry.Name = ParamName) and (Entry.ItemType = config_parameter) then
    begin
      if UseSortedIndex then RemoveFromSortedIndex(Entry);
      DeleteEntry(Entry);
      Exit;
    end;
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.Par_Delete. name=' + ParamName);
end;
{ @end $7B2B88 }

{ @routine $7B2C78 TBlockParEC_DeleteChildBlock }
procedure TBlockParEC.DeleteChildBlock(const BlockName: WideString);
var Entry: TBlockParElEC;
begin
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if (Entry.Name = BlockName) and (Entry.ItemType = config_block) then
    begin
      if UseSortedIndex then RemoveFromSortedIndex(Entry);
      DeleteEntry(Entry);
      Exit;
    end;
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.Block_Delete. name=' + BlockName);
end;
{ @end $7B2C78 }

{ @routine $7B2D6C TBlockParEC_GetParam }
function TBlockParEC.GetParam(const ParamName: WideString): WideString;
var Entry: TBlockParElEC;
begin
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if (Entry.Name = ParamName) and (Entry.ItemType = config_parameter) then
    begin
      Result := Entry.StringValue;
      Exit;
    end;
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.Par_Get. name=' + ParamName);
end;
{ @end $7B2D6C }

{ @routine $7B2E4C TBlockParEC_GetParamOrMarker }
function TBlockParEC.GetParamOrMarker(const ParamName: WideString): WideString;
var Entry: TBlockParElEC;
begin
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if (Entry.Name = ParamName) and (Entry.ItemType = config_parameter) then
    begin
      Result := Entry.StringValue;
      Exit;
    end;
    Entry := Entry.Next;
  end;
  Result := '[' + ParamName + ']';
end;
{ @end $7B2E4C }

{ @routine $7B2EAC TBlockParEC_GetParamCount }
function TBlockParEC.GetParamCount: Integer;
begin
  Result := StringParamCount;
end;
{ @end $7B2EAC }

{ @routine $7B2EB0 TBlockParEC_CountParams }
function TBlockParEC.CountParams(const ParamName: WideString): Integer;
var Entry: TBlockParElEC;
    Count, Index, Limit: Integer;
begin
  if UseSortedIndex then
  begin
    Index := FindSortedNameRangeStartIndex(ParamName);
    Result := 0;
    if Index >= 0 then
    begin
      Limit := SortedEntries[Index].GroupCount + Index;
      while Index < Limit do
      begin
        Entry := SortedEntries[Index];
        if Entry.ItemType = config_parameter then Inc(Result);
        Inc(Index);
      end;
    end;
  end
  else
  begin
    Entry := FirstEntry;
    Count := 0;
    while Entry <> nil do
    begin
      if (Entry.ItemType = config_parameter) and (Entry.Name = ParamName) then Inc(Count);
      Entry := Entry.Next;
    end;
    Result := Count;
  end;
end;
{ @end $7B2EB0 }

{ @routine $7B2F1C TBlockParEC_GetParamValue }
function TBlockParEC.GetParamValue(Index: Integer): WideString;
var Entry: TBlockParElEC;
begin
  if UseSortedIndex and (EntryCount = StringParamCount) then
  begin
    Result := SortedEntries[Index].StringValue;
    Exit;
  end;
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if Entry.ItemType = config_parameter then
    begin
      if Index = 0 then
      begin
        Result := Entry.StringValue;
        Exit;
      end;
      Dec(Index);
    end;
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.Par_Get. no=' + SysUtils.IntToStr(Index));
end;
{ @end $7B2F1C }

{ @routine $7B2FFC TBlockParEC_GetParamName }
function TBlockParEC.GetParamName(Index: Integer): WideString;
var Entry: TBlockParElEC;
begin
  if UseSortedIndex and (EntryCount = StringParamCount) then
  begin
    Result := SortedEntries[Index].Name;
    Exit;
  end;
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if Entry.ItemType = config_parameter then
    begin
      if Index = 0 then
      begin
        Result := Entry.Name;
        Exit;
      end;
      Dec(Index);
    end;
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.Par_GetName. no=' + SysUtils.IntToStr(Index));
end;
{ @end $7B2FFC }

{ @routine $7B30E0 TBlockParEC_AddBlockByPath }
function TBlockParEC.AddBlockByPath(const Path: WideString): TBlockParEC;
var Count: Integer;
    Part: WideString;
    Entry: TBlockParElEC;
    Block: TBlockParEC;
begin
  Count := CountDelimitedPartsW(Path, './\');
  if Count > 1 then
  begin
    Block := GetOrAddBlockByPath(ExtractDelimitedRangeW(Path, 0, Count - 2, './\'));
    Part := ExtractDelimitedPartW(Path, Count - 1, './\');
  end
  else
  begin
    Part := Path;
    Block := Self;
  end;
  Entry := Block.AddEntry;
  Entry.MakeChildBlock;
  Entry.Name := Part;
  if UseSortedIndex then InsertIntoSortedIndex(Entry);
  Inc(ChildBlockCount);
  Result := Entry.ChildBlock;
end;
{ @end $7B30E0 }

{ @routine $7B31C4 TBlockParEC_GetBlockByPath }
function TBlockParEC.GetBlockByPath(const Path: WideString): TBlockParEC;
var Entry: TBlockParElEC;
begin
  Entry := FindEntryByPath(Path, True);
  if Entry.ItemType <> config_block then raise Exception.Create('TBlockParEC.BlockPath_Get. Path=' + Path);
  Result := Entry.ChildBlock;
end;
{ @end $7B31C4 }

{ @routine $7B3290 TBlockParEC_FindBlockByPath }
function TBlockParEC.FindBlockByPath(const Path: WideString): TBlockParEC;
var Entry: TBlockParElEC;
begin
  Entry := FindEntryByPath(Path, False);
  if (Entry = nil) or (Entry.ItemType <> config_block) then
  begin
    Result := nil;
    Exit;
  end;
  Result := Entry.ChildBlock;
end;
{ @end $7B3290 }

{ @routine $7B32A8 TBlockParEC_GetOrAddBlockByPath }
function TBlockParEC.GetOrAddBlockByPath(const Path: WideString): TBlockParEC;
begin
  Result := FindBlockByPath(Path);
  if Result = nil then Result := AddBlockByPath(Path);
end;
{ @end $7B32A8 }

{ @routine $7B32C8 TBlockParEC_AddChildBlock }
function TBlockParEC.AddChildBlock(const BlockName: WideString): TBlockParEC;
var Entry: TBlockParElEC;
begin
  Entry := AddEntry;
  Entry.MakeChildBlock;
  Entry.Name := BlockName;
  if UseSortedIndex then InsertIntoSortedIndex(Entry);
  Inc(ChildBlockCount);
  Result := Entry.ChildBlock;
end;
{ @end $7B32C8 }

{ @routine $7B3304 TBlockParEC_GetBlock }
function TBlockParEC.GetBlock(const BlockName: WideString): TBlockParEC;
var Entry: TBlockParElEC;
begin
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if (Entry.Name = BlockName) and (Entry.ItemType = config_block) then
    begin
      Result := Entry.ChildBlock;
      Exit;
    end;
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.Block_Get. name=' + BlockName);
end;
{ @end $7B3304 }

{ @routine $7B33E0 TBlockParEC_FindBlock }
function TBlockParEC.FindBlock(const BlockName: WideString): TBlockParEC;
var Entry: TBlockParElEC;
begin
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if (Entry.Name = BlockName) and (Entry.ItemType = config_block) then
    begin
      Result := Entry.ChildBlock;
      Exit;
    end;
    Entry := Entry.Next;
  end;
  Result := nil;
end;
{ @end $7B33E0 }

{ @routine $7B3414 TBlockParEC_GetBlockCount }
function TBlockParEC.GetBlockCount: Integer;
begin
  Result := ChildBlockCount;
end;
{ @end $7B3414 }

{ @routine $7B3418 TBlockParEC_CountBlocks }
function TBlockParEC.CountBlocks(const BlockName: WideString): Integer;
var Entry: TBlockParElEC;
    Count, Index, Limit: Integer;
begin
  if UseSortedIndex then
  begin
    Index := FindSortedNameRangeStartIndex(BlockName);
    Result := 0;
    if Index >= 0 then
    begin
      Limit := SortedEntries[Index].GroupCount + Index;
      while Index < Limit do
      begin
        Entry := SortedEntries[Index];
        if Entry.ItemType = config_block then Inc(Result);
        Inc(Index);
      end;
    end;
  end
  else
  begin
    Entry := FirstEntry;
    Count := 0;
    while Entry <> nil do
    begin
      if (Entry.ItemType = config_block) and (Entry.Name = BlockName) then Inc(Count);
      Entry := Entry.Next;
    end;
    Result := Count;
  end;
end;
{ @end $7B3418 }

{ @routine $7B3484 TBlockParEC_GetBlockByIndex }
function TBlockParEC.GetBlockByIndex(Index: Integer): TBlockParEC;
var Entry: TBlockParElEC;
begin
  if UseSortedIndex and (EntryCount = ChildBlockCount) then
  begin
    Result := SortedEntries[Index].ChildBlock;
    Exit;
  end;
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if Entry.ItemType = config_block then
    begin
      if Index = 0 then
      begin
        Result := Entry.ChildBlock;
        Exit;
      end;
      Dec(Index);
    end;
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.Block_Get. no=' + SysUtils.IntToStr(Index));
end;
{ @end $7B3484 }

{ @routine $7B3550 TBlockParEC_GetBlockNameByIndex }
function TBlockParEC.GetBlockNameByIndex(Index: Integer): WideString;
var Entry: TBlockParElEC;
begin
  if UseSortedIndex and (EntryCount = ChildBlockCount) then
  begin
    Result := SortedEntries[Index].Name;
    Exit;
  end;
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if Entry.ItemType = config_block then
    begin
      if Index = 0 then
      begin
        Result := Entry.Name;
        Exit;
      end;
      Dec(Index);
    end;
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.Block_GetName. no=' + SysUtils.IntToStr(Index));
end;
{ @end $7B3550 }

{ @routine $7B3634 TBlockParEC_GetEntryCount }
function TBlockParEC.GetEntryCount: Integer;
begin
  Result := EntryCount;
end;
{ @end $7B3634 }

{ @routine $7B3638 TBlockParEC_GetEntryKindByIndex }
function TBlockParEC.GetEntryKindByIndex(Index: Integer): TConfigEntryKind;
var Entry: TBlockParElEC;
begin
  if UseSortedIndex and (EntryCount = SortedEntryCount) then
  begin
    Result := SortedEntries[Index].ItemType;
    Exit;
  end;
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if Index = 0 then
    begin

      Result := Entry.ItemType;
      Exit;
    end;
    Dec(Index);
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.All_GetTip. no=' + SysUtils.IntToStr(Index));
end;
{ @end $7B3638 }

{ @routine $7B3700 TBlockParEC_GetEntryBlockByIndex }
function TBlockParEC.GetEntryBlockByIndex(Index: Integer): TBlockParEC;
var Entry: TBlockParElEC;
begin
  if UseSortedIndex and (EntryCount = SortedEntryCount) then
  begin
    Entry := SortedEntries[Index];
    if Entry.ItemType <> config_block then raise Exception.Create('TBlockParEC.All_GetBlock. Error tip.');
    Result := Entry.ChildBlock;
    Exit;
  end;
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if Index = 0 then
    begin
      if Entry.ItemType <> config_block then raise Exception.Create('TBlockParEC.All_GetBlock. Error tip.');
      Result := Entry.ChildBlock;
      Exit;
    end;
    Dec(Index);
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.All_GetBlock. no=' + SysUtils.IntToStr(Index));
end;
{ @end $7B3700 }

{ @routine $7B3834 TBlockParEC_GetEntryStringByIndex }
function TBlockParEC.GetEntryStringByIndex(Index: Integer): WideString;
var Entry: TBlockParElEC;
begin
  if UseSortedIndex and (EntryCount = SortedEntryCount) then
  begin
    Entry := SortedEntries[Index];
    if Entry.ItemType <> config_parameter then raise Exception.Create('TBlockParEC.All_GetPar. Error tip.');
    Result := Entry.StringValue;
    Exit;
  end;
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if Index = 0 then
    begin
      if Entry.ItemType <> config_parameter then raise Exception.Create('TBlockParEC.All_GetPar. Error tip.');
      Result := Entry.StringValue;
      Exit;
    end;
    Dec(Index);
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.All_GetPar. no=' + SysUtils.IntToStr(Index));
end;
{ @end $7B3834 }

{ @routine $7B3974 TBlockParEC_GetEntryNameByIndex }
function TBlockParEC.GetEntryNameByIndex(Index: Integer): WideString;
var Entry: TBlockParElEC;
begin
  if UseSortedIndex and (EntryCount = SortedEntryCount) then
  begin
    Entry := SortedEntries[Index];
    if (Entry.ItemType <> config_parameter) and (Entry.ItemType <> config_block) then raise Exception.Create('TBlockParEC.All_GetName. Error tip.');
    Result := Entry.Name;
    Exit;
  end;
  Entry := FirstEntry;
  while Entry <> nil do
  begin
    if Index = 0 then
    begin
      if (Entry.ItemType <> config_parameter) and (Entry.ItemType <> config_block) then raise Exception.Create('TBlockParEC.All_GetName. Error tip.');
      Result := Entry.Name;
      Exit;
    end;
    Dec(Index);
    Entry := Entry.Next;
  end;
  raise Exception.Create('TBlockParEC.All_GetName. no=' + SysUtils.IntToStr(Index));
end;
{ @end $7B3974 }

{ @routine $7B3CAC TBlockParEC_WriteWideText }
procedure TBlockParEC.WriteWideText(Dest: TBufEC; Indent: Integer; Sorted: Boolean);
var Entry: TBlockParElEC;
    i: Integer;
  // @nested $7B3AC8 WriteWideBlockEntry
  procedure WriteWideBlockEntry; // @addr 0x007B3AC8 @ida "void __cdecl $name(void *ParentFrame);" @note "Nested helper of TBlockParEC.WriteWideText."
  var j: Integer;
  begin
    if Entry.ItemType = config_comment then
    begin
      if Entry.Comment <> '' then Dest.AddWideStringRaw(Entry.Comment);
      Dest.AddWord(13);
      Dest.AddWord(10);
    end
    else if Entry.ItemType = config_parameter then
    begin
      for j := 1 to Indent * WideTextIndentWidth do Dest.AddWord(Ord(' '));
      Dest.AddWideStringRaw(Entry.Name);
      Dest.AddWord(Ord('='));
      Dest.AddWideStringRaw(Entry.StringValue);
      if Entry.Comment <> '' then Dest.AddWideStringRaw(Entry.Comment);
      Dest.AddWord(13);
      Dest.AddWord(10);
    end
    else
    begin
      for j := 1 to Indent * WideTextIndentWidth do Dest.AddWord(Ord(' '));
      Dest.AddWideStringRaw(Entry.Name);
      Dest.AddWord(Ord(' '));
      if UseSortedIndex then Dest.AddWord(Ord('^')) else Dest.AddWord(Ord('~'));
      Dest.AddWord(Ord('{'));
      Dest.AddWord(13);
      Dest.AddWord(10);
      Entry.ChildBlock.WriteWideText(Dest, Indent + 1, Sorted);
      for j := 1 to Indent * WideTextIndentWidth do Dest.AddWord(Ord(' '));
      Dest.AddWord(Ord('}'));
      if Entry.Comment <> '' then Dest.AddWideStringRaw(Entry.Comment);
      Dest.AddWord(13);
      Dest.AddWord(10);
    end;
  end;
begin
  if UseSortedIndex and Sorted then
    for i := 1 to SortedEntryCount do
    begin
      Entry := SortedEntries[i - 1];
      WriteWideBlockEntry;
    end
  else
  begin
    Entry := FirstEntry;
    while Entry <> nil do
    begin
      WriteWideBlockEntry;
      Entry := Entry.Next;
    end;
  end;
end;
{ @end $7B3CAC }

{ @routine $7B3F70 TBlockParEC_WriteAnsiText }
procedure TBlockParEC.WriteAnsiText(Dest: TBufEC; Indent: Integer; Sorted: Boolean);
var Entry: TBlockParElEC;
    i: Integer;
  // @nested $7B3D20 WriteAnsiBlockEntry
  procedure WriteAnsiBlockEntry; // @addr 0x007B3D20 @ida "void __cdecl $name(void *ParentFrame);" @note "Nested helper of TBlockParEC.WriteAnsiText."
  var j: Integer;
  begin
    if Entry.ItemType = config_comment then
    begin
      if Entry.Comment <> '' then Dest.AddAnsiStringRaw(WideCharToString(PWideChar(Entry.Comment)));
      Dest.AddByte(13);
      Dest.AddByte(10);
    end
    else if Entry.ItemType = config_parameter then
    begin
      for j := 1 to Indent do Dest.AddByte(9);
      Dest.AddAnsiStringRaw(WideCharToString(PWideChar(Entry.Name)));
      Dest.AddByte(Ord('='));
      Dest.AddAnsiStringRaw(WideCharToString(PWideChar(Entry.StringValue)));
      if Entry.Comment <> '' then Dest.AddAnsiStringRaw(WideCharToString(PWideChar(Entry.Comment)));
      Dest.AddByte(13);
      Dest.AddByte(10);
    end
    else
    begin
      for j := 1 to Indent do Dest.AddByte(9);
      Dest.AddAnsiStringRaw(WideCharToString(PWideChar(Entry.Name)));
      Dest.AddByte(Ord(' '));
      if UseSortedIndex then Dest.AddByte(Ord('^')) else Dest.AddByte(Ord('~'));
      Dest.AddByte(Ord('{'));
      Dest.AddByte(13);
      Dest.AddByte(10);
      Entry.ChildBlock.WriteAnsiText(Dest, Indent + 1, Sorted);
      for j := 1 to Indent do Dest.AddByte(9);
      Dest.AddByte(Ord('}'));
      if Entry.Comment <> '' then Dest.AddAnsiStringRaw(WideCharToString(PWideChar(Entry.Comment)));
      Dest.AddByte(13);
      Dest.AddByte(10);
    end;
  end;
begin
  if UseSortedIndex and Sorted then
    for i := 1 to SortedEntryCount do
    begin
      Entry := SortedEntries[i - 1];
      WriteAnsiBlockEntry;
    end
  else
  begin
    Entry := FirstEntry;
    while Entry <> nil do
    begin
      WriteAnsiBlockEntry;
      Entry := Entry.Next;
    end;
  end;
end;
{ @end $7B3F70 }

{ @routine $7B3FE4 TBlockParEC_WriteTextBuffer }
procedure TBlockParEC.WriteTextBuffer(Dest: TBufEC; AnsiText, Sorted: Boolean);
begin
  if not AnsiText then
  begin
    Dest.AddWord(Utf16LittleEndianBom);
    WriteWideText(Dest, 0, Sorted);
  end
  else WriteAnsiText(Dest, 0, Sorted);
end;
{ @end $7B3FE4 }

{ @routine $7B4024 TBlockParEC_SaveTextFile }
procedure TBlockParEC.SaveTextFile(FileName: PWideChar; AnsiText, Sorted: Boolean);
var FileObj: TFileEC;
    Buf: TBufEC;
begin
  FileObj := TFileEC.Create;
  Buf := TBufEC.Create;
  try
    WriteTextBuffer(Buf, AnsiText, Sorted);
    FileObj.SetFileName(WideString(FileName));
    FileObj.CreateNew;
    FileObj.WriteBuffer(Buf.Data, Buf.DataSize);
    FileObj.ReleaseHandle;
  finally
    FileObj.Free;
    Buf.Free;
  end;
end;
{ @end $7B4024 }

{ @routine $7B4108 TBlockParEC_ParseTextBuffer }
procedure TBlockParEC.ParseTextBuffer(Buf: TBufEC; const InitialText: WideString; AnsiText, PreserveComments: Boolean);
var Text, Name, Value, Comment: WideString;
    Child: TBlockParEC;
    PartCount: Integer;
    Entry: TBlockParElEC;
    ChildSorted: Boolean;
begin
  Text := TrimWideString(InitialText);
  while not Buf.IsAtEnd do
  begin
    if Text = '' then
      if AnsiText then Text := TrimWideString(WideString(Buf.ReadAnsiTextLine))
      else Text := TrimWideString(Buf.ReadWideTextLine);
    Comment := ExtractLineCommentW(Text);
    Text := TrimWideString(RemoveLineCommentW(Text));
    PartCount := CountDelimitedPartsW(Text, '{');
    if PartCount > 1 then
    begin
      Name := TrimWideString(ExtractDelimitedPartW(Text, 0, '{'));
      if Name = '' then raise Exception.Create('TBlockParEC.LoadFromBuf_r. tstr=' + Text);
      ChildSorted := Name[Length(Name)] = '^';
      if ChildSorted then
      begin
        SetLength(Name, Length(Name) - 1);
        Name := TrimWideString(Name);
      end
      else
      begin
        ChildSorted := Name[Length(Name)] <> '~';
        if not ChildSorted then
        begin
          SetLength(Name, Length(Name) - 1);
          Name := TrimWideString(Name);
        end;
      end;
      Value := '';
      if CountDelimitedPartsW(Name, '=') = 2 then
      begin
        Value := TrimWideString(ExtractDelimitedPartW(Name, 1, '='));
        Name := TrimWideString(ExtractDelimitedPartW(Name, 0, '='));
      end;
      Child := AddChildBlock(Name);
      Child.UseSortedIndex := ChildSorted;
      Name := TrimWideString(ExtractDelimitedRangeW(Text, 1, PartCount - 1, '{'));
      Child.ParseTextBuffer(Buf, Name, AnsiText, PreserveComments);
      if Value <> '' then Child.LoadFromTextFileWithEncodingProbe(PWideChar(Value), False);
    end
    else
    begin
      if CountDelimitedPartsW(Text, '}') > 1 then Break;
      PartCount := CountDelimitedPartsW(Text, '=');
      if PartCount > 1 then
      begin
        Name := TrimWideString(ExtractDelimitedPartW(Text, 0, '='));
        Value := ExtractDelimitedRangeW(Text, 1, PartCount - 1, '=');
        if PreserveComments then AddParam(Name, Value).Comment := Comment
        else AddParam(Name, Value);
      end
      else if PreserveComments then
      begin
        Entry := AddEntry;
        Entry.ItemType := config_comment;
        Entry.Comment := Comment;
      end;
    end;
    Text := '';
  end;
end;
{ @end $7B4108 }

{ @routine $7B4514 TBlockParEC_LoadFromTextBufferWithEncodingProbe }
procedure TBlockParEC.LoadFromTextBufferWithEncodingProbe(Buf: TBufEC; PreserveComments: Boolean);
begin
  if Buf.DataSize - Buf.Position <= SizeOf(WideChar) then Exit;
  if Buf.GetWord <> Utf16LittleEndianBom then
  begin
    Buf.SetPosition(Buf.Position - SizeOf(WideChar));
    ParseTextBuffer(Buf, '', True, PreserveComments);
  end
  else ParseTextBuffer(Buf, '', False, PreserveComments);
end;
{ @end $7B4514 }

{ @routine $7B4564 TBlockParEC_LoadFromTextFileWithEncodingProbe }
procedure TBlockParEC.LoadFromTextFileWithEncodingProbe(FileName: PWideChar; PreserveComments: Boolean);
var Buf: TBufEC;
begin
  Buf := TBufEC.Create;
  try
    Buf.LoadFromWideFilePath(FileName);
    LoadFromTextBufferWithEncodingProbe(Buf, PreserveComments);
  finally
    Buf.Free;
  end;
end;
{ @end $7B4564 }

{ @routine $7B45C8 TBlockParEC_MergeFrom }
procedure TBlockParEC.MergeFrom(Source: TBlockParEC);
var Incoming, Removed, Cursor, Existing: TBlockParElEC;
    Child: TBlockParEC;
    Occurrence, Seen: Integer;
begin
  Incoming := Source.FirstEntry;
  while Incoming <> nil do
  begin
    if Incoming.ItemType <> config_comment then
      if Incoming.ItemType = config_parameter then
      begin
        Cursor := FirstEntry;
        while Cursor <> nil do
        begin
          Removed := Cursor;
          Cursor := Cursor.Next;
          if (Removed.ItemType <> Incoming.ItemType) or (Removed.Name <> Incoming.Name) then Continue;
          if UseSortedIndex then RemoveFromSortedIndex(Removed);
          DeleteEntry(Removed);
        end;
      end
      else if Incoming.ItemType = config_block then
      begin
        Occurrence := 0;
        Cursor := Source.FirstEntry;
        while Cursor <> Incoming do
        begin
          if (Cursor.ItemType = config_block) and (Cursor.Name = Incoming.Name) then Inc(Occurrence);
          Cursor := Cursor.Next;
        end;
        Inc(Occurrence);
        Seen := 0;
        Existing := FirstEntry;
        while Existing <> nil do
        begin
          if (Existing.ItemType = config_block) and (Existing.Name = Incoming.Name) then Inc(Seen);
          if Seen = Occurrence then Break;
          Existing := Existing.Next;
        end;
        if Seen = Occurrence then
        begin
          Child := Existing.ChildBlock;
          Child.MergeFrom(Incoming.ChildBlock);
        end
        else
        begin
          Child := AddChildBlock(Incoming.Name);
          Child.CopyFrom(Incoming.ChildBlock);
        end;
      end;
    Incoming := Incoming.Next;
  end;
  Incoming := Source.FirstEntry;
  while Incoming <> nil do
  begin
    if Incoming.ItemType = config_parameter then AddParam(Incoming.Name, Incoming.StringValue);
    Incoming := Incoming.Next;
  end;
end;
{ @end $7B45C8 }

{ @routine $7B4738 TBlockParEC_ConcatenateValues }
function TBlockParEC.ConcatenateValues: WideString;
var i: Integer;
begin
  Result := '';
  for i := 0 to Count - 1 do
    if EntryKinds[i] = config_block then
      Result := Result + '{' + EntryBlocks[i].ConcatenateValues + '}'
    else Result := Result + EntryStrings[i];
end;
{ @end $7B4738 }

{ @routine $7B4808 TBlockParEC_LoadFromDecodedBuffer }
procedure TBlockParEC.LoadFromDecodedBuffer(Buf: TBufEC);
var i, Count: Integer;
    Entry: TBlockParElEC;
begin
  Clear;
  UseSortedIndex := Buf.GetBoolean;
  Count := Buf.GetInt32;
  if UseSortedIndex then
  begin
    SortedEntryCount := Count;
    SetLength(SortedEntries, Count);
  end;
  for i := 0 to Count - 1 do
  begin
    Entry := AddEntry;
    if UseSortedIndex then
    begin
      Entry.GroupIndex := Buf.GetInt32;
      Entry.GroupCount := Buf.GetInt32;
    end;
    Entry.ItemType := TConfigEntryKind(Buf.GetByte);
    Entry.Name := Buf.ReadWideString;
    if Entry.ItemType = config_parameter then
    begin
      Entry.StringValue := Buf.ReadWideString;
      Inc(StringParamCount);
      if UseSortedIndex then SortedEntries[i] := Entry;
    end
    else if Entry.ItemType = config_block then
    begin
      Entry.MakeChildBlock;
      if UseSortedIndex then SortedEntries[i] := Entry;
      Inc(ChildBlockCount);
      Entry.ChildBlock.LoadFromDecodedBuffer(Buf);
    end;
  end;
end;
{ @end $7B4808 }

{ @routine $7B494C TBlockParEC_LoadFromEncryptedDatFile }
procedure TBlockParEC.LoadFromEncryptedDatFile(const FileName: WideString);
var Buf: TBufEC;
    FileObj: TFileEC;
    Crc: Cardinal;
    Seed: Integer;
    ByteCount: Integer;
    ExpectedOuter, Position: Cardinal;
begin
  FileObj := TFileEC.Create;
  FileObj.SetFileName(WideString(PWideChar(FileName)));
  FileObj.AcquireReadHandle(False);
  Position := FileObj.GetPointer;
  FileObj.ReadBuffer(@ByteCount, SizeOf(ByteCount));
  FileObj.ReadBuffer(@ExpectedOuter, SizeOf(ExpectedOuter));
  ByteCount := ByteCount xor (BlockDatCrcKey1 xor BlockDatCrcKey2);
  if FileObj.GetSize - FileObj.GetPointer = Cardinal(ByteCount) then
  begin
    Buf := TBufEC.Create;
    Buf.SetSize(ByteCount + SizeOf(Crc));
    Position := FileObj.GetPointer;
    FileObj.ReadBuffer(PAnsiChar(Buf.Data) + SizeOf(Crc), Buf.DataSize - SizeOf(Crc));
    Crc := Buf.ComputeCrc32Range(SizeOf(Crc), Buf.DataSize) xor BlockDatCrcKey1;
    PCardinal(Buf.Data)^ := Crc;
    Crc := Buf.ComputeCrc32 xor BlockDatCrcKey2;
    Buf.Free;
    if Crc <> ExpectedOuter then GR_Main.CCInterface.SetResourceChecksumFailed(True);
  end
  else GR_Main.CCInterface.SetResourceChecksumFailed(True);
  FileObj.SetPointer(Position, FILE_BEGIN);
  ByteCount := FileObj.GetSize - FileObj.GetPointer;
  FileObj.ReadBuffer(@Crc, SizeOf(Crc));
  FileObj.ReadBuffer(@Seed, SizeOf(Seed));
  Seed := Seed xor BlockDatSeedKey;
  Buf := TBufEC.Create;
  Buf.SetSize(ByteCount - SizeOf(Crc) - SizeOf(Seed));
  FileObj.ReadBuffer(Buf.Data, Buf.DataSize);
  Buf.ApplyDatXorCipher(Seed);
  if Buf.ComputeCrc32 = Crc then
  begin
    Buf.ExpandZlibPayloadInPlace;
    Buf.SetPosition(0);
    LoadFromDecodedBuffer(Buf);
  end;
  Buf.Free;
  FileObj.Free;
end;
{ @end $7B494C }

end.
