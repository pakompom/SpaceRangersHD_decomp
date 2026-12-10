unit EC_Ether;

interface

uses EC_Struct, EC_Buf, SyncObjs;

type
  PEtherIndex = ^TEtherIndex;
  TEtherUnit = class(TObject) // @size $14
  public
    Prev: TEtherUnit; // @offset $04
    Next: TEtherUnit; // @offset $08
    Value: Integer; // @offset $0C
    Name: WideString; // @offset $10
  end;
  TEtherIndex = array[0..536870910] of TEtherUnit;
  TEther = class(TObjectEx) // @size $18
  public
    First: TEtherUnit; // @offset $04
    Last: TEtherUnit; // @offset $08
    Count: Integer; // @offset $0C
    SortedItems: PEtherIndex; // @offset $10
    Lock: TCriticalSection; // @offset $14
    constructor Create; // @addr $4D9EC8
    destructor Destroy; override; // @addr $4D9F0C @note "Native destructor leaves the critical section; it does not free the lock or clear entries."
    procedure Clear; // @addr $4D9F3C
    function AppendEntry: TEtherUnit; // @addr $4D9F6C
    procedure RemoveEntry(Item: TEtherUnit); // @addr $4D9FA0 @note "Unlinks and frees the entry without updating SortedItems or Count."
    function GetIndexedEntry(Index: Integer): TEtherUnit; // @addr $4D9FDC @note "Native assembly restores EAX after loading the entry, returning Self instead of the indexed value."
    procedure SetIndexedEntry(Index: Integer; Item: TEtherUnit); // @addr $4D9FF0
    function FindInsertionIndex(const Name: WideString): Integer; // @addr $4DA004
    procedure Add(const Name: WideString; Value: Integer); // @addr $4DA098
    procedure SaveToBuffer(Buffer: TBufEC); // @addr $4DA144
    procedure LoadFromBuffer(Buffer: TBufEC); // @addr $4DA17C
    procedure Enter; // @addr $4DA1F8
    procedure Leave; // @addr $4DA204
    property Items[Index: Integer]: TEtherUnit read GetIndexedEntry write SetIndexedEntry; default;
  end;

implementation

uses EC_Mem, EC_Str;

{ @routine $4D9EC8 TEther_Create }
constructor TEther.Create;
begin
  inherited Create;
  Lock := TCriticalSection.Create;
end;
{ @end $4D9EC8 }

{ @routine $4D9F0C TEther_Destroy }
destructor TEther.Destroy;
begin
  Lock.Leave;
  inherited Destroy;
end;
{ @end $4D9F0C }

{ @routine $4D9F3C TEther_Clear }
procedure TEther.Clear;
begin
  while First <> nil do RemoveEntry(Last);
  if SortedItems <> nil then
  begin
    FreeEC(SortedItems);
    SortedItems := nil;
  end;
  Count := 0;
end;
{ @end $4D9F3C }

{ @routine $4D9F6C TEther_AppendEntry }
function TEther.AppendEntry: TEtherUnit;
begin
  Result := TEtherUnit.Create;
  if Last <> nil then Last.Next := Result;
  Result.Prev := Last;
  Result.Next := nil;
  Last := Result;
  if First = nil then First := Result;
end;
{ @end $4D9F6C }

{ @routine $4D9FA0 TEther_RemoveEntry }
procedure TEther.RemoveEntry(Item: TEtherUnit);
begin
  if Item.Prev <> nil then Item.Prev.Next := Item.Next;
  if Item.Next <> nil then Item.Next.Prev := Item.Prev;
  if Last = Item then Last := Item.Prev;
  if First = Item then First := Item.Next;
  Item.Free;
end;
{ @end $4D9FA0 }

{ @routine $4D9FDC TEther_GetIndexedEntry }
function TEther.GetIndexedEntry(Index: Integer): TEtherUnit;
asm
  PUSH EAX
  PUSH EBX
  MOV EBX, EAX
  MOV EAX, EDX
  SHL EAX, 2
  ADD EAX, [EBX].TEther.SortedItems
  MOV EAX, [EAX]
  POP EBX
  POP EAX
end;
{ @end $4D9FDC }

{ @routine $4D9FF0 TEther_SetIndexedEntry }
procedure TEther.SetIndexedEntry(Index: Integer; Item: TEtherUnit);
asm
  PUSH EAX
  PUSH EBX
  MOV EBX, EAX
  MOV EAX, EDX
  SHL EAX, 2
  ADD EAX, [EBX].TEther.SortedItems
  MOV EBX, ECX
  MOV [EAX], EBX
  POP EBX
  POP EAX
end;
{ @end $4D9FF0 }

{ @routine $4DA004 TEther_FindInsertionIndex }
function TEther.FindInsertionIndex(const Name: WideString): Integer;
var Left, Right, Middle, Comparison: Integer; Item: TEtherUnit;
begin
  if Count <= 0 then
  begin
    Result := 0;
    Exit;
  end;
  Left := 0;
  Right := Count - 1;
  while True do
  begin
    Middle := ((Right - Left) shr 1) + Left;
    Item := Items[Middle];
    Comparison := CompareWideChars(PWideChar(Name), PWideChar(Item.Name));
    if Comparison = 0 then
    begin
      Result := Middle;
      Exit;
    end;
    if Comparison < 0 then Right := Middle - 1 else Left := Middle + 1;
    if Right < Left then Break;
  end;
  if Comparison < 0 then Result := Middle else Result := Middle + 1;
end;
{ @end $4DA004 }

{ @routine $4DA098 TEther_Add }
procedure TEther.Add(const Name: WideString; Value: Integer);
var MoveCount: Integer; Item: TEtherUnit; Index: Integer;
begin
  Enter;
  Item := AppendEntry;
  Item.Name := Name;
  Item.Value := Value;
  Index := FindInsertionIndex(Name);
  Inc(Count);
  SortedItems := ReAllocREC(SortedItems, Count * SizeOf(TEtherUnit));
  MoveCount := Count - 1 - Index;
  if MoveCount > 0 then
  asm
    PUSH EBX
    PUSH EAX
    PUSH EDX
    MOV EBX, Self
    MOV EDX, [EBX].TEther.Count
    SUB EDX, 1
    SHL EDX, 2
    ADD EDX, [EBX].TEther.SortedItems
    MOV ECX, MoveCount
  @@Move:
    MOV EAX, [EDX - 4]
    MOV [EDX], EAX
    SUB EDX, 4
    DEC ECX
    JNZ @@Move
    POP EDX
    POP EAX
    POP EBX
  end;
  Items[Index] := Item;
  Leave;
end;
{ @end $4DA098 }

{ @routine $4DA144 TEther_SaveToBuffer }
procedure TEther.SaveToBuffer(Buffer: TBufEC);
var Item: TEtherUnit;
begin
  Buffer.AddIntegerValue(Count);
  Item := First;
  while Item <> nil do
  begin
    Buffer.AddWideStringZ(Item.Name); Buffer.AddIntegerValue(Item.Value);
    Item := Item.Next;
  end;
end;
{ @end $4DA144 }

{ @routine $4DA17C TEther_LoadFromBuffer }
procedure TEther.LoadFromBuffer(Buffer: TBufEC);
var Name: WideString; Index, ItemCount, Value: Integer;
begin
  Clear;
  ItemCount := Buffer.GetInt32;
  for Index := 0 to ItemCount - 1 do
  begin
    Name := Buffer.ReadWideString;
    Value := Buffer.GetInt32;
    Add(Name, Value);
  end;
end;
{ @end $4DA17C }

{ @routine $4DA1F8 TEther_Enter }
procedure TEther.Enter;
begin
  Lock.Enter;
end;
{ @end $4DA1F8 }

{ @routine $4DA204 TEther_Leave }
procedure TEther.Leave;
begin
  Lock.Leave;
end;
{ @end $4DA204 }

end.
