unit EC_Mem;

interface

function AllocEC(ByteCount: Integer): Pointer; // @addr 0x007A18DC @note "Uses the process heap; allocation failure can evict texture caches before raising."
function AllocClearEC(ByteCount: Integer): Pointer; // @addr 0x007A1A20
function ReAllocREC(Data: Pointer; ByteCount: Integer): Pointer; // @addr 0x007A1B68 @note "Nonpositive sizes free Data and return nil; allocation failure can evict texture caches."
procedure FreeEC(Data: Pointer); // @addr 0x007A1D7C
function AllocFromHeapEC(Heap: Cardinal; ByteCount: Integer): Pointer; // @addr 0x007A1D90 @note "Raises on allocation failure; does not evict caches."
function AllocClearFromHeapEC(Heap: Cardinal; ByteCount: Integer): Pointer; // @addr 0x007A1E28 @note "Raises on allocation failure; does not evict caches."
function ReAllocFromHeapREC(Heap: Cardinal; Data: Pointer; ByteCount: Integer): Pointer; // @addr 0x007A1EC4 @note "Nonpositive sizes free Data and return nil. Raises on allocation failure; does not evict caches."
procedure FreeFromHeapEC(Heap: Cardinal; Data: Pointer); // @addr 0x007A1FD0
// These stack-ABI accessors are handwritten assembly in the native unit.
// Integer(@PRecord(ByteOffset).Field) in callers derives a relative field offset
// without reading memory, preserving these native calls and their argument order.
function AddPointerOffset(Data: Pointer; ByteOffset: Integer): Pointer; cdecl; // @addr 0x007A1FDC
procedure WriteByteEC(Dest: Pointer; Value: Byte); cdecl; // @addr 0x007A1FE8
procedure WriteWordEC(Dest: Pointer; Value: Word); cdecl; // @addr 0x007A1FF8
procedure WriteIntegerEC(Dest: Pointer; Value: Integer); cdecl; // @addr 0x007A2008
procedure WriteInt32EC(Dest: Pointer; Value: Integer); cdecl; // @addr 0x007A2018
procedure WriteSingleEC(Dest: Pointer; Value: Single); cdecl; // @addr 0x007A2028
procedure WriteDoubleEC(Dest: Pointer; Value: Double); cdecl; // @addr 0x007A2038
function ReadByteEC(Source: Pointer): Byte; cdecl; // @addr 0x007A2050
function ReadWideCharEC(Source: Pointer): WideChar; cdecl; // @addr 0x007A205C
function ReadWordEC(Source: Pointer): Word; cdecl; // @addr 0x007A2068
function ReadDWordEC(Source: Pointer): Cardinal; cdecl; // @addr 0x007A2074
function ReadIntegerEC(Source: Pointer): Integer; cdecl; // @addr 0x007A2080
function ReadSingleEC(Source: Pointer): Single; cdecl; // @addr 0x007A208C
function ReadDoubleEC(Source: Pointer): Double; cdecl; // @addr 0x007A2098

implementation

uses GR_DX, GR_Main, SysUtils, Windows;

{ @routine $7A18DC AllocEC }
function AllocEC(ByteCount: Integer): Pointer;
begin
  Result := HeapAlloc(GetProcessHeap, 0, ByteCount);
  if Result <> nil then Exit;
  AppendLogTextThreadSafe('Failed to allocate memory, trying to free some textures... ');
  EvictTextureCaches(True);
  Result := HeapAlloc(GetProcessHeap, 0, ByteCount);
  if Result <> nil then
  begin
    AppendLogLineThreadSafe('success');
    Exit;
  end;
  AppendLogLineThreadSafe('fail');
  LogMemoryUsage;
  raise Exception.Create('AllocEC. size=' + SysUtils.IntToStr(ByteCount));
end;
{ @end $7A18DC }

{ @routine $7A1A20 AllocClearEC }
function AllocClearEC(ByteCount: Integer): Pointer;
begin
  Result := HeapAlloc(GetProcessHeap, HEAP_ZERO_MEMORY, ByteCount);
  if Result <> nil then Exit;
  AppendLogTextThreadSafe('Failed to allocate memory, trying to free some textures... ');
  EvictTextureCaches(True);
  Result := HeapAlloc(GetProcessHeap, HEAP_ZERO_MEMORY, ByteCount);
  if Result <> nil then
  begin
    AppendLogLineThreadSafe('success');
    Exit;
  end;
  AppendLogLineThreadSafe('fail');
  LogMemoryUsage;
  raise Exception.Create('AllocClearEC. size=' + SysUtils.IntToStr(ByteCount));
end;
{ @end $7A1A20 }

{ @routine $7A1B68 ReAllocREC }
function ReAllocREC(Data: Pointer; ByteCount: Integer): Pointer;
var Memory: Pointer;
begin
  if (ByteCount <= 0) and (Data <> nil) then
  begin
    HeapFree(GetProcessHeap, 0, Data);
    Memory := nil;
  end
  else if ByteCount <= 0 then Memory := nil
  else if (ByteCount > 0) and (Data <> nil) then
  begin
    Memory := HeapReAlloc(GetProcessHeap, 0, Data, ByteCount);
    if Memory = nil then
    begin
      AppendLogTextThreadSafe('Failed to allocate memory, trying to free some textures... ');
      EvictTextureCaches(True);
      Memory := HeapReAlloc(GetProcessHeap, 0, Data, ByteCount);
      if Memory <> nil then AppendLogLineThreadSafe('success')
      else
      begin
        AppendLogLineThreadSafe('fail');
        LogMemoryUsage;
        raise Exception.Create('ReAllocREC. size=' + SysUtils.IntToStr(ByteCount));
      end;
    end;
  end
  else
  begin
    Memory := HeapAlloc(GetProcessHeap, 0, ByteCount);
    if Memory = nil then
    begin
      AppendLogTextThreadSafe('Failed to allocate memory, trying to free some textures... ');
      EvictTextureCaches(True);
      Memory := HeapAlloc(GetProcessHeap, 0, ByteCount);
      if Memory <> nil then AppendLogLineThreadSafe('success')
      else
      begin
        AppendLogLineThreadSafe('fail');
        LogMemoryUsage;
        raise Exception.Create('ReAllocREC. size=' + SysUtils.IntToStr(ByteCount));
      end;
    end;
  end;
  Result := Memory;
end;
{ @end $7A1B68 }

{ @routine $7A1D7C FreeEC }
procedure FreeEC(Data: Pointer);
begin HeapFree(GetProcessHeap, 0, Data) end;
{ @end $7A1D7C }

{ @routine $7A1D90 AllocFromHeapEC }
function AllocFromHeapEC(Heap: Cardinal; ByteCount: Integer): Pointer;
var
  Memory: Pointer;
begin
  Memory := HeapAlloc(Heap, 0, ByteCount);
  if Memory = nil then raise Exception.Create('AllocEC. size=' + SysUtils.IntToStr(ByteCount));
  Result := Memory;
end;
{ @end $7A1D90 }

{ @routine $7A1E28 AllocClearFromHeapEC }
function AllocClearFromHeapEC(Heap: Cardinal; ByteCount: Integer): Pointer;
var
  Memory: Pointer;
begin
  Memory := HeapAlloc(Heap, HEAP_ZERO_MEMORY, ByteCount);
  if Memory = nil then raise Exception.Create('AllocClearEC. size=' + SysUtils.IntToStr(ByteCount));
  Result := Memory;
end;
{ @end $7A1E28 }

{ @routine $7A1EC4 ReAllocFromHeapREC }
function ReAllocFromHeapREC(Heap: Cardinal; Data: Pointer; ByteCount: Integer): Pointer;

begin
  if (ByteCount <= 0) and (Data <> nil) then
  begin
    HeapFree(Heap, 0, Data);
    Data := nil;
  end
  else if ByteCount <= 0 then Data := nil
  else if (ByteCount > 0) and (Data <> nil) then
  begin
    Data := HeapReAlloc(Heap, 0, Data, ByteCount);
    if Data = nil then
    begin
      raise Exception.Create('ReAllocREC. size=' + SysUtils.IntToStr(ByteCount));
    end;
  end
  else
  begin
    Data := HeapAlloc(Heap, 0, ByteCount);
    if Data = nil then
    begin
      raise Exception.Create('ReAllocREC. size=' + SysUtils.IntToStr(ByteCount));
    end;
  end;
  Result := Data;
end;
{ @end $7A1EC4 }

{ @routine $7A1FD0 FreeFromHeapEC }
procedure FreeFromHeapEC(Heap: Cardinal; Data: Pointer);
begin HeapFree(Heap, 0, Data) end;
{ @end $7A1FD0 }

{ @routine $7A1FDC AddPointerOffset }
function AddPointerOffset(Data: Pointer; ByteOffset: Integer): Pointer; cdecl;
asm
  MOV EAX, Data
  ADD EAX, ByteOffset
end;
{ @end $7A1FDC }

{ @routine $7A1FE8 WriteByteEC }
procedure WriteByteEC(Dest: Pointer; Value: Byte); cdecl;
asm
  MOV EDX, Dest
  MOV AL, Value
  MOV [EDX], AL
end;
{ @end $7A1FE8 }

{ @routine $7A1FF8 WriteWordEC }
procedure WriteWordEC(Dest: Pointer; Value: Word); cdecl;
asm
  MOV EDX, Dest
  MOV AX, Value
  MOV [EDX], AX
end;
{ @end $7A1FF8 }

{ @routine $7A2008 WriteIntegerEC }
procedure WriteIntegerEC(Dest: Pointer; Value: Integer); cdecl;
asm
  MOV EDX, Dest
  MOV EAX, Value
  MOV [EDX], EAX
end;
{ @end $7A2008 }

{ @routine $7A2018 WriteInt32EC }
procedure WriteInt32EC(Dest: Pointer; Value: Integer); cdecl;
asm
  MOV EDX, Dest
  MOV EAX, Value
  MOV [EDX], EAX
end;
{ @end $7A2018 }

{ @routine $7A2028 WriteSingleEC }
procedure WriteSingleEC(Dest: Pointer; Value: Single); cdecl;
asm
  MOV EDX, Dest
  MOV EAX, Value
  MOV [EDX], EAX
end;
{ @end $7A2028 }

{ @routine $7A2038 WriteDoubleEC }
procedure WriteDoubleEC(Dest: Pointer; Value: Double); cdecl;
asm
  PUSH EBX
  MOV EBX, Dest
  LEA EDX, Value
  MOV EAX, [EDX]
  MOV [EBX], EAX
  MOV EAX, [EDX + 4]
  MOV [EBX + 4], EAX
  POP EBX
end;
{ @end $7A2038 }

{ @routine $7A2050 ReadByteEC }
function ReadByteEC(Source: Pointer): Byte; cdecl;
asm
  MOV EAX, Source
  MOV AL, [EAX]
end;
{ @end $7A2050 }

{ @routine $7A205C ReadWideCharEC }
function ReadWideCharEC(Source: Pointer): WideChar; cdecl;
asm
  MOV EAX, Source
  MOV AX, [EAX]
end;
{ @end $7A205C }

{ @routine $7A2068 ReadWordEC }
function ReadWordEC(Source: Pointer): Word; cdecl;
asm
  MOV EAX, Source
  MOV AX, [EAX]
end;
{ @end $7A2068 }

{ @routine $7A2074 ReadDWordEC }
function ReadDWordEC(Source: Pointer): Cardinal; cdecl;
asm
  MOV EAX, Source
  MOV EAX, [EAX]
end;
{ @end $7A2074 }

{ @routine $7A2080 ReadIntegerEC }
function ReadIntegerEC(Source: Pointer): Integer; cdecl;
asm
  MOV EAX, Source
  MOV EAX, [EAX]
end;
{ @end $7A2080 }

{ @routine $7A208C ReadSingleEC }
function ReadSingleEC(Source: Pointer): Single; cdecl;
asm
  MOV EAX, Source
  FLD DWORD PTR [EAX]
end;
{ @end $7A208C }

{ @routine $7A2098 ReadDoubleEC }
function ReadDoubleEC(Source: Pointer): Double; cdecl;
asm
  MOV EAX, Source
  FLD QWORD PTR [EAX]
end;
{ @end $7A2098 }

end.
