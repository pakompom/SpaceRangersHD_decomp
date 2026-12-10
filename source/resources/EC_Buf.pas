unit EC_Buf;

interface

uses EC_File, EC_Struct;

const
  // Shared seed recurrence in DAT streams, achievements, scores and arcade objects.
  // Callers retain their different sign/modulus handling.
  SeedRngMultiplier = 16807;
  SeedRngQuotient = 127773;
  SeedRngRemainder = 2836;
  SeedRngModulus = $7FFFFFFF;

type
  // Shared disk header in score.dat and achievements.dat, after zlib expansion.
  // The XOR stream starts at Checksum; the checksum covers the following payload.
  TEncodedTableHeaderEC = packed record // @size $0C
    Version: Integer; // @offset $00
    SeedHighWord: Word; // @offset $04
    SeedLowWord: Word; // @offset $06
    Checksum: Cardinal; // @offset $08
  end;
  TBufEC = class(TObjectEx) // @size 0x14
  public
    DataSize: Integer; // @offset 0x04
    Capacity: Integer; // @offset 0x08
    Position: Integer; // @offset 0x0C
    Data: Pointer; // @offset 0x10

    constructor Create; // @addr 0x007B7BD4
    destructor Destroy; override; // @addr 0x007B7C0C
    procedure Clear; // @addr 0x007B7C38
    procedure SetSize(NewSize: Integer); // @addr 0x007B7C60 @note "Nonpositive sizes clear the buffer; shrinking clamps Position."
    function IsAtEnd: Boolean; // @addr 0x007B7C9C
    procedure SetPosition(NewPosition: Integer); // @addr 0x007B7CAC
    procedure EnsureWriteCapacity(AddedBytes: Integer); // @addr 0x007B7D48 @note "AddedBytes must be positive. Extends DataSize without advancing Position."
    procedure EnsureWriteCapacityAtOffset(Offset: Integer; AddedBytes: Integer); // @addr 0x007B7E28 @note "AddedBytes must be positive; Offset must be in 0..DataSize. Position is unchanged."
    procedure EnsureReadable(Bytes: Integer); // @addr 0x007B7F3C
    procedure EnsureReadableAtOffset(Offset: Integer; Bytes: Integer); // @addr 0x007B7FD8 @note "Rejects nonpositive counts and ranges ending past DataSize; does not reject negative Offset."
    procedure SetByteAt(Offset: Integer; Value: Byte); // @addr 0x007B80A0
    procedure SetInt32At(Offset: Integer; Value: Integer); // @addr 0x007B80CC
    // Sequential operations use Position, including writes into existing data.
    procedure AddBytes(Source: Pointer; ByteCount: Integer); // @addr 0x007B80F8
    procedure AddAnsiStringZ(const Value: AnsiString); // @addr 0x007B812C
    procedure AddWideStringZ(const Value: WideString); // @addr 0x007B817C
    procedure AddAnsiStringRaw(const Value: AnsiString); // @addr 0x007B81CC
    procedure AddWideStringRaw(const Value: WideString); // @addr 0x007B8218
    procedure AddByte(Value: Byte); // @addr 0x007B8260
    procedure AddWord(Value: Word); // @addr 0x007B8294
    procedure AddInt32(Value: Integer); // @addr 0x007B82C8
    procedure AddInteger(Value: Integer); // @addr 0x007B82FC
    procedure AddAnsiChar(Value: AnsiChar); // @addr 0x007B8330
    procedure AddWideChar(Value: WideChar); // @addr 0x007B8364
    procedure AddDWord(Value: Cardinal); // @addr 0x007B8398
    procedure AddIntegerValue(Value: Integer); // @addr 0x007B83CC
    procedure AddSingle(Value: Single); // @addr 0x007B8400
    procedure AddDouble(Value: Double); // @addr 0x007B8438 @ida "void __userpurge $name(TBufEC *Self@<eax>, double Value);"
    procedure AddBoolean(Value: Boolean); // @addr 0x007B8474
    procedure AddBuffer(Value: TBufEC); // @addr 0x007B84A8 @note "Writes a four-byte size followed by the entire source payload, ignoring its Position."
    function GetByteAt(Offset: Integer): Byte; // @addr 0x007B84D0
    function GetUInt32At(Offset: Integer): Cardinal; // @addr 0x007B84F4
    function GetInt32At(Offset: Integer): Integer; // @addr 0x007B8518
    function ReadBytes(Dest: Pointer; ByteCount: Integer): Pointer; // @addr 0x007B853C @note "Returns Dest; requires a positive ByteCount."
    function ReadWideStringToBuffer(Dest: PWideChar): PWideChar; // @addr 0x007B8574 @note "Consumes the terminating zero; an empty scan advances Position by two even at the buffer end."
    function GetByte: Byte; // @addr 0x007B85CC
    function GetWideChar: WideChar; // @addr 0x007B8608
    function GetWord: Word; // @addr 0x007B862C
    function GetUInt32: Cardinal; // @addr 0x007B866C
    function GetInt32: Integer; // @addr 0x007B86A8
    function GetSingle: Single; // @addr 0x007B86E4 @note "Replaces NaN with zero."
    function GetDouble: Double; // @addr 0x007B8770 @note "Replaces NaN with zero."
    function GetBoolean: Boolean; // @addr 0x007B87FC
    procedure ReadLengthPrefixedBuffer(Dest: TBufEC); // @addr 0x007B8838 @note "Dest.Position is preserved unless it exceeds the new size."

    // Lengths count characters, stop at the buffer end, and leave Position unchanged.
    function GetWideStringLength: Integer; // @addr 0x007B8868
    function GetWideStringLengthAt(Offset: Integer): Integer; // @addr 0x007B8874
    function GetAnsiTextLineLength: Integer; // @addr 0x007B88B4
    function GetAnsiTextLineLengthAt(Offset: Integer): Integer; // @addr 0x007B88C0
    function GetWideTextLineLength: Integer; // @addr 0x007B890C
    function GetWideTextLineLengthAt(Offset: Integer): Integer; // @addr 0x007B8918

    // Dest must have room for the text and a terminating zero; returns Dest.
    // Line readers stop at NUL, CR or LF and consume up to two such characters.
    function ReadAnsiTextLineToBuffer(Dest: PAnsiChar): PAnsiChar; // @addr 0x007B896C
    function ReadAnsiTextLine: AnsiString; // @addr 0x007B89E8
    function ReadWideTextLineToBuffer(Dest: PWideChar): PWideChar; // @addr 0x007B8A3C
    function ReadWideTextLine: WideString; // @addr 0x007B8AD4
    function ReadWideString: WideString; // @addr 0x007B8B28

    // Successful transforms replace the entire payload and reset Position to zero.
    // False leaves the buffer intact, including when DataSize is less than eight.
    function CompressZlibPayloadInPlace(FastMode: Boolean): Boolean; // @addr 0x007B8B90 @note "FastMode is ignored in this binary."
    function ExpandZlibPayloadInPlace: Boolean; // @addr 0x007B8BF0
    procedure ApplyDatXorCipher(Seed: Integer); // @addr 0x007B8CB4 @note "Leaves Position unchanged."
    function ComputeCrc32: Cardinal; // @addr 0x007B8CDC
    function ComputeCrc32Range(StartOffset: Integer; EndOffset: Integer): Cardinal; // @addr 0x007B8CE8 @note "EndOffset is exclusive; offsets are not validated."
    procedure UpdateEmbeddedCrc32(StartOffset: Integer; EndOffset: Integer; CrcOffset: Integer); // @addr 0x007B8CF8 @note "CrcOffset reserves eight bytes inside the half-open range. Stores the range CRC followed by a correction word preserving the previous prefix CRC through that slot."
    // Loaders replace the payload and leave Position at zero.
    procedure LoadFromFileChunk(SourceFile: TFileEC; ByteCount: Integer); // @addr 0x007B8DC0 @note "Consumes from the current file position; balances its own handle acquisition."
    procedure LoadFromFile(SourceFile: TFileEC); // @addr 0x007B8E70 @note "Reads only the remaining file bytes; balances its own handle acquisition."
    procedure LoadFromWideFilePath(FileName: PWideChar); // @addr 0x007B8EF8
    procedure SaveToFile(DestFile: TFileEC); // @addr 0x007B8FA0 @note "Writes the entire payload at the open file's current position, ignoring the buffer's Position."
  end;

{$IFDEF DECOMP_METADATA}
type
  PEncodedTableHeaderEC = ^TEncodedTableHeaderEC;
{$ENDIF}

implementation

uses CrcUnit, EC_Mem, GR_Main, Math, SysUtils, Windows;

type
  TBufferByteArray = array[0..$7FFFFFFE] of Byte;
  PBufferByteArray = ^TBufferByteArray;

  TEmbeddedCrc32EC = packed record // @size $08
    RangeCrc: Cardinal; // @offset $00
    Correction: Cardinal; // @offset $04
  end;
  PEmbeddedCrc32EC = ^TEmbeddedCrc32EC;

const
  BufferGrowthSlack = 256;
  MaxFileReadChunkSize = 256 * 1024;
  CarriageReturnCode = 13;
  LineFeedCode = 10;

{ @routine $7B7BD4 TBufEC_Create }
constructor TBufEC.Create;
begin
  inherited Create;
end;
{ @end $7B7BD4 }

{ @routine $7B7C0C TBufEC_Destroy }
destructor TBufEC.Destroy;
begin
  Clear;
  inherited Destroy;
end;
{ @end $7B7C0C }

{ @routine $7B7C38 TBufEC_Clear }
procedure TBufEC.Clear;
begin
  if Data <> nil then
  begin
    FreeEC(Data);
    Data := nil;
  end;
  DataSize := 0;
  Capacity := 0;
  Position := 0;
end;
{ @end $7B7C38 }

{ @routine $7B7C60 TBufEC_SetSize }
procedure TBufEC.SetSize(NewSize: Integer);
begin
  if NewSize < 1 then Clear
  else
  begin
    DataSize := NewSize;
    Capacity := NewSize + BufferGrowthSlack;
    Data := ReAllocREC(Data, Capacity);
    if Position > DataSize then Position := DataSize;
  end;
end;
{ @end $7B7C60 }

{ @routine $7B7C9C TBufEC_IsAtEnd }
function TBufEC.IsAtEnd: Boolean;
begin
  if Position >= DataSize then Result := True else Result := False;
end;
{ @end $7B7C9C }

{ @routine $7B7CAC TBufEC_SetPosition }
procedure TBufEC.SetPosition(NewPosition: Integer);
begin
  if (NewPosition < 0) or (NewPosition > DataSize) then
    raise Exception.Create('TBufEC.PointerSet. zn=' + SysUtils.IntToStr(NewPosition));
  Position := NewPosition;
end;
{ @end $7B7CAC }

{ @routine $7B7D48 TBufEC_EnsureWriteCapacity }
procedure TBufEC.EnsureWriteCapacity(AddedBytes: Integer);
begin
  if AddedBytes < 1 then raise Exception.Create('TBufEC.TestAddLenBuf. addlen=' + SysUtils.IntToStr(AddedBytes));
  if Position + AddedBytes <= DataSize then Exit;
  DataSize := Position + AddedBytes;
  if DataSize > Capacity then
  begin
    Capacity := Max(2 * Capacity, DataSize + BufferGrowthSlack);
    Data := ReAllocREC(Data, Capacity);
  end;
end;
{ @end $7B7D48 }

{ @routine $7B7E28 TBufEC_EnsureWriteCapacityAtOffset }
procedure TBufEC.EnsureWriteCapacityAtOffset(Offset, AddedBytes: Integer);
begin
  if (AddedBytes < 1) or (Offset < 0) or (Offset > DataSize) then
    raise Exception.Create('TBufEC.TestAddLenBuf. sme=' + SysUtils.IntToStr(Offset) + ' addlen=' + SysUtils.IntToStr(AddedBytes));
  if Offset + AddedBytes <= DataSize then Exit;
  DataSize := Offset + AddedBytes;
  if DataSize > Capacity then
  begin
    Capacity := Max(2 * Capacity, DataSize + BufferGrowthSlack);
    Data := ReAllocREC(Data, Capacity);
  end;
end;
{ @end $7B7E28 }

{ @routine $7B7F3C TBufEC_EnsureReadable }
procedure TBufEC.EnsureReadable(Bytes: Integer);
begin
  if (Bytes < 1) or (Position + Bytes > DataSize) then
    raise Exception.Create('TBufEC.TestGet. len=' + SysUtils.IntToStr(Bytes));
end;
{ @end $7B7F3C }

{ @routine $7B7FD8 TBufEC_EnsureReadableAtOffset }
procedure TBufEC.EnsureReadableAtOffset(Offset, Bytes: Integer);
begin
  if (Bytes < 1) or (Offset + Bytes > DataSize) then
    raise Exception.Create('TBufEC.TestGet. sme=' + SysUtils.IntToStr(Offset) + ' len=' + SysUtils.IntToStr(Bytes));
end;
{ @end $7B7FD8 }

{ @routine $7B80A0 TBufEC_SetByteAt }
procedure TBufEC.SetByteAt(Offset: Integer; Value: Byte);
begin
  EnsureWriteCapacityAtOffset(Offset, SizeOf(Value));
  WriteByteEC(@PBufferByteArray(Data)^[Offset], Value);
end;
{ @end $7B80A0 }

{ @routine $7B80CC TBufEC_SetInt32At }
procedure TBufEC.SetInt32At(Offset: Integer; Value: Integer);
begin
  EnsureWriteCapacityAtOffset(Offset, SizeOf(Value));
  WriteIntegerEC(@PBufferByteArray(Data)^[Offset], Value);
end;
{ @end $7B80CC }

{ @routine $7B80F8 TBufEC_AddBytes }
procedure TBufEC.AddBytes(Source: Pointer; ByteCount: Integer);
begin
  EnsureWriteCapacity(ByteCount);
  Windows.CopyMemory(AddPointerOffset(Data, Position), Source, ByteCount);
  Inc(Position, ByteCount);
end;
{ @end $7B80F8 }

{ @routine $7B812C TBufEC_AddAnsiStringZ }
procedure TBufEC.AddAnsiStringZ(const Value: AnsiString);
var
  ByteCount: Integer;
begin
  ByteCount := Length(Value);
  EnsureWriteCapacity(ByteCount + 1);
  Windows.CopyMemory(AddPointerOffset(Data, Position), PAnsiChar(Value), ByteCount + 1);
  Position := Position + ByteCount + 1;
end;
{ @end $7B812C }

{ @routine $7B817C TBufEC_AddWideStringZ }
procedure TBufEC.AddWideStringZ(const Value: WideString);
var
  ByteCount: Integer;
begin
  ByteCount := Length(Value) * SizeOf(WideChar);
  EnsureWriteCapacity(ByteCount + SizeOf(WideChar));
  Windows.CopyMemory(AddPointerOffset(Data, Position), PWideChar(Value), ByteCount + SizeOf(WideChar));
  Position := Position + ByteCount + SizeOf(WideChar);
end;
{ @end $7B817C }

{ @routine $7B81CC TBufEC_AddAnsiStringRaw }
procedure TBufEC.AddAnsiStringRaw(const Value: AnsiString);
var
  ByteCount: Integer;
begin
  ByteCount := Length(Value);
  if ByteCount > 0 then
  begin
    EnsureWriteCapacity(ByteCount);
    Windows.CopyMemory(AddPointerOffset(Data, Position), PAnsiChar(Value), ByteCount);
    Inc(Position, ByteCount);
  end;
end;
{ @end $7B81CC }

{ @routine $7B8218 TBufEC_AddWideStringRaw }
procedure TBufEC.AddWideStringRaw(const Value: WideString);
var
  ByteCount: Integer;
begin
  ByteCount := Length(Value) * SizeOf(WideChar);
  if ByteCount > 0 then
  begin
    EnsureWriteCapacity(ByteCount);
    Windows.CopyMemory(AddPointerOffset(Data, Position), PWideChar(Value), ByteCount);
    Inc(Position, ByteCount);
  end;
end;
{ @end $7B8218 }

{ @routine $7B8260 TBufEC_AddByte }
procedure TBufEC.AddByte(Value: Byte);
begin
  EnsureWriteCapacity(SizeOf(Value));
  WriteByteEC(AddPointerOffset(Data, Position), Value);
  Inc(Position, SizeOf(Value));
end;
{ @end $7B8260 }

{ @routine $7B8294 TBufEC_AddWord }
procedure TBufEC.AddWord(Value: Word);
begin
  EnsureWriteCapacity(SizeOf(Value));
  WriteWordEC(AddPointerOffset(Data, Position), Value);
  Inc(Position, SizeOf(Value));
end;
{ @end $7B8294 }

{ @routine $7B82C8 TBufEC_AddInt32 }
procedure TBufEC.AddInt32(Value: Integer);
begin
  EnsureWriteCapacity(SizeOf(Value));
  WriteIntegerEC(AddPointerOffset(Data, Position), Value);
  Inc(Position, SizeOf(Value));
end;
{ @end $7B82C8 }

{ @routine $7B82FC TBufEC_AddInteger }
procedure TBufEC.AddInteger(Value: Integer);
begin
  EnsureWriteCapacity(SizeOf(Value));
  WriteInt32EC(AddPointerOffset(Data, Position), Value);
  Inc(Position, SizeOf(Value));
end;
{ @end $7B82FC }

{ @routine $7B8330 TBufEC_AddAnsiChar }
procedure TBufEC.AddAnsiChar(Value: AnsiChar);
begin
  EnsureWriteCapacity(SizeOf(Value));
  WriteByteEC(AddPointerOffset(Data, Position), Ord(Value));
  Inc(Position, SizeOf(Value));
end;
{ @end $7B8330 }

{ @routine $7B8364 TBufEC_AddWideChar }
procedure TBufEC.AddWideChar(Value: WideChar);
begin
  EnsureWriteCapacity(SizeOf(Value));
  WriteWordEC(AddPointerOffset(Data, Position), Ord(Value));
  Inc(Position, SizeOf(Value));
end;
{ @end $7B8364 }

{ @routine $7B8398 TBufEC_AddDWord }
procedure TBufEC.AddDWord(Value: Cardinal);
begin
  EnsureWriteCapacity(SizeOf(Value));
  WriteIntegerEC(AddPointerOffset(Data, Position), Value);
  Inc(Position, SizeOf(Value));
end;
{ @end $7B8398 }

{ @routine $7B83CC TBufEC_AddIntegerValue }
procedure TBufEC.AddIntegerValue(Value: Integer);
begin
  EnsureWriteCapacity(SizeOf(Value));
  WriteInt32EC(AddPointerOffset(Data, Position), Value);
  Inc(Position, SizeOf(Value));
end;
{ @end $7B83CC }

{ @routine $7B8400 TBufEC_AddSingle }
procedure TBufEC.AddSingle(Value: Single);
begin
  EnsureWriteCapacity(SizeOf(Value));
  WriteSingleEC(AddPointerOffset(Data, Position), Value);
  Inc(Position, SizeOf(Value));
end;
{ @end $7B8400 }

{ @routine $7B8438 TBufEC_AddDouble }
procedure TBufEC.AddDouble(Value: Double);
begin
  EnsureWriteCapacity(SizeOf(Value));
  WriteDoubleEC(AddPointerOffset(Data, Position), Value);
  Inc(Position, SizeOf(Value));
end;
{ @end $7B8438 }

{ @routine $7B8474 TBufEC_AddBoolean }
procedure TBufEC.AddBoolean(Value: Boolean);
begin
  EnsureWriteCapacity(SizeOf(Value));
  WriteByteEC(AddPointerOffset(Data, Position), Ord(Value));
  Inc(Position, SizeOf(Value));
end;
{ @end $7B8474 }

{ @routine $7B84A8 TBufEC_AddBuffer }
procedure TBufEC.AddBuffer(Value: TBufEC);
begin
  AddDWord(Value.DataSize);
  if Value.DataSize > 0 then AddBytes(Value.Data, Value.DataSize);
end;
{ @end $7B84A8 }

{ @routine $7B84D0 TBufEC_GetByteAt }
function TBufEC.GetByteAt(Offset: Integer): Byte;
begin
  EnsureReadableAtOffset(Offset, SizeOf(Result));
  Result := ReadByteEC(@PBufferByteArray(Data)^[Offset]);
end;
{ @end $7B84D0 }

{ @routine $7B84F4 TBufEC_GetUInt32At }
function TBufEC.GetUInt32At(Offset: Integer): Cardinal;
begin
  EnsureReadableAtOffset(Offset, SizeOf(Result));
  Result := ReadDWordEC(@PBufferByteArray(Data)^[Offset]);
end;
{ @end $7B84F4 }

{ @routine $7B8518 TBufEC_GetInt32At }
function TBufEC.GetInt32At(Offset: Integer): Integer;
begin
  EnsureReadableAtOffset(Offset, SizeOf(Result));
  Result := ReadIntegerEC(@PBufferByteArray(Data)^[Offset]);
end;
{ @end $7B8518 }

{ @routine $7B853C TBufEC_ReadBytes }
function TBufEC.ReadBytes(Dest: Pointer; ByteCount: Integer): Pointer;
begin
  EnsureReadable(ByteCount);
  Windows.CopyMemory(Dest, AddPointerOffset(Data, Position), ByteCount);
  Inc(Position, ByteCount);
  Result := Dest;
end;
{ @end $7B853C }

{ @routine $7B8574 TBufEC_ReadWideStringToBuffer }
function TBufEC.ReadWideStringToBuffer(Dest: PWideChar): PWideChar;
var
  Count: Integer;
begin
  Count := GetWideStringLengthAt(Position);
  if Count > 0 then
  begin
    EnsureReadable(Count * SizeOf(WideChar) + SizeOf(WideChar));
    Windows.CopyMemory(Dest, PAnsiChar(Data) + Position, Count * SizeOf(WideChar) + SizeOf(WideChar));
    Position := Position + Count * SizeOf(WideChar) + SizeOf(WideChar);
  end
  else
  begin
    Inc(Position, SizeOf(WideChar));
    Dest^ := #0;
  end;
  Result := Dest;
end;
{ @end $7B8574 }

{ @routine $7B85CC TBufEC_GetByte }
function TBufEC.GetByte: Byte;
begin
  EnsureReadable(SizeOf(Result));
  asm
    PUSH EAX
    PUSH EBX
    PUSH EDI
    MOV EBX, Self
    MOV EAX, [EBX].TBufEC.Position
    MOV EDI, [EBX].TBufEC.Data
    INC [EBX].TBufEC.Position
    MOV AL, [EDI + EAX]
    MOV Result, AL
    POP EDI
    POP EBX
    POP EAX
  end;
end;
{ @end $7B85CC }

{ @routine $7B8608 TBufEC_GetWideChar }
function TBufEC.GetWideChar: WideChar;
begin
  EnsureReadable(SizeOf(Result));
  Result := ReadWideCharEC(PAnsiChar(Data) + Position);
  Inc(Position, SizeOf(Result));
end;
{ @end $7B8608 }

{ @routine $7B862C TBufEC_GetWord }
function TBufEC.GetWord: Word;
begin
  EnsureReadable(SizeOf(Result));
  asm
    PUSH EAX
    PUSH EBX
    PUSH EDI
    MOV EBX, Self
    MOV EAX, [EBX].TBufEC.Position
    MOV EDI, [EBX].TBufEC.Data
    ADD [EBX].TBufEC.Position, 2
    MOV AX, [EDI + EAX]
    MOV Result, AX
    POP EDI
    POP EBX
    POP EAX
  end;
end;
{ @end $7B862C }

{ @routine $7B866C TBufEC_GetUInt32 }
function TBufEC.GetUInt32: Cardinal;
begin
  EnsureReadable(SizeOf(Result));
  asm
    PUSH EAX
    PUSH EBX
    PUSH EDI
    MOV EBX, Self
    MOV EAX, [EBX].TBufEC.Position
    MOV EDI, [EBX].TBufEC.Data
    ADD [EBX].TBufEC.Position, 4
    MOV EAX, [EDI + EAX]
    MOV Result, EAX
    POP EDI
    POP EBX
    POP EAX
  end;
end;
{ @end $7B866C }

{ @routine $7B86A8 TBufEC_GetInt32 }
function TBufEC.GetInt32: Integer;
begin
  EnsureReadable(SizeOf(Result));
  asm
    PUSH EAX
    PUSH EBX
    PUSH EDI
    MOV EBX, Self
    MOV EAX, [EBX].TBufEC.Position
    MOV EDI, [EBX].TBufEC.Data
    ADD [EBX].TBufEC.Position, 4
    MOV EAX, [EDI + EAX]
    MOV Result, EAX
    POP EDI
    POP EBX
    POP EAX
  end;
end;
{ @end $7B86A8 }

{ @routine $7B86E4 TBufEC_GetSingle }
function TBufEC.GetSingle: Single;
begin
  EnsureReadable(SizeOf(Result));
  asm
    PUSH EAX
    PUSH EBX
    PUSH EDI
    MOV EBX, Self
    MOV EAX, [EBX].TBufEC.Position
    MOV EDI, [EBX].TBufEC.Data
    ADD [EBX].TBufEC.Position, 4
    MOV EAX, [EDI + EAX]
    MOV Result, EAX
    POP EDI
    POP EBX
    POP EAX
  end;
  if not IsNan(Result) then Exit;
  Result := 0;
  AppendLogLineThreadSafe('Warning! NaN encountered, replaced with zero.');
end;
{ @end $7B86E4 }

{ @routine $7B8770 TBufEC_GetDouble }
function TBufEC.GetDouble: Double;
begin
  EnsureReadable(SizeOf(Result));
  Result := ReadDoubleEC(PAnsiChar(Data) + Position);
  if IsNan(Result) then
  begin
    Result := 0;
    AppendLogLineThreadSafe('Warning! NaN encountered, replaced with zero.');
  end;
  Inc(Position, SizeOf(Result));
end;
{ @end $7B8770 }

{ @routine $7B87FC TBufEC_GetBoolean }
function TBufEC.GetBoolean: Boolean;
begin
  EnsureReadable(SizeOf(Result));
  asm
    PUSH EAX
    PUSH EBX
    PUSH EDI
    MOV EBX, Self
    MOV EAX, [EBX].TBufEC.Position
    MOV EDI, [EBX].TBufEC.Data
    INC [EBX].TBufEC.Position
    MOV AL, [EDI + EAX]
    MOV Result, AL
    POP EDI
    POP EBX
    POP EAX
  end;
end;
{ @end $7B87FC }

{ @routine $7B8838 TBufEC_ReadLengthPrefixedBuffer }
procedure TBufEC.ReadLengthPrefixedBuffer(Dest: TBufEC);
var
  ByteCount: Integer;
begin
  ByteCount := GetUInt32;
  Dest.SetSize(ByteCount);
  if ByteCount > 0 then ReadBytes(Dest.Data, ByteCount);
end;
{ @end $7B8838 }

{ @routine $7B8868 TBufEC_GetWideStringLength }
function TBufEC.GetWideStringLength: Integer;
begin
  Result := GetWideStringLengthAt(Position);
end;
{ @end $7B8868 }

{ @routine $7B8874 TBufEC_GetWideStringLengthAt }
function TBufEC.GetWideStringLengthAt(Offset: Integer): Integer;
var
  Count, Cursor: Integer;

begin
  Cursor := Offset;
  Count := 0;
  while Cursor + 1 < DataSize do
  begin
    if ReadWordEC(AddPointerOffset(Data, Cursor)) = 0 then
    begin
      Result := Count;
      Exit;
    end;
    Inc(Count);
    Inc(Cursor, SizeOf(WideChar));
  end;
  Result := Count;
end;
{ @end $7B8874 }

{ @routine $7B88B4 TBufEC_GetAnsiTextLineLength }
function TBufEC.GetAnsiTextLineLength: Integer;
begin
  Result := GetAnsiTextLineLengthAt(Position);
end;
{ @end $7B88B4 }

{ @routine $7B88C0 TBufEC_GetAnsiTextLineLengthAt }
function TBufEC.GetAnsiTextLineLengthAt(Offset: Integer): Integer;
var
  Count, Cursor: Integer;
  Ch: Byte;
begin
  Cursor := Offset;
  Count := 0;
  while Cursor < DataSize do
  begin
    Ch := ReadByteEC(AddPointerOffset(Data, Cursor));
    if (Ch = 0) or (Ch = CarriageReturnCode) or (Ch = LineFeedCode) then
    begin
      Result := Count;
      Exit;
    end;
    Inc(Count);
    Inc(Cursor, 1);
  end;
  Result := Count;
end;
{ @end $7B88C0 }

{ @routine $7B890C TBufEC_GetWideTextLineLength }
function TBufEC.GetWideTextLineLength: Integer;
begin
  Result := GetWideTextLineLengthAt(Position);
end;
{ @end $7B890C }

{ @routine $7B8918 TBufEC_GetWideTextLineLengthAt }
function TBufEC.GetWideTextLineLengthAt(Offset: Integer): Integer;
var
  Count, Cursor: Integer;
  Ch: Word;
begin
  Cursor := Offset;
  Count := 0;
  while Cursor + 1 < DataSize do
  begin
    Ch := ReadWordEC(AddPointerOffset(Data, Cursor));
    if (Ch = 0) or (Ch = CarriageReturnCode) or (Ch = LineFeedCode) then
    begin
      Result := Count;
      Exit;
    end;
    Inc(Count);
    Inc(Cursor, SizeOf(WideChar));
  end;
  Result := Count;
end;
{ @end $7B8918 }

{ @routine $7B896C TBufEC_ReadAnsiTextLineToBuffer }
function TBufEC.ReadAnsiTextLineToBuffer(Dest: PAnsiChar): PAnsiChar;
var
  Count: Integer;
  Ch: Byte;
begin
  Count := GetAnsiTextLineLength;
  if Count > 0 then
  begin
    Windows.CopyMemory(Dest, PAnsiChar(Data) + Position, Count);
    Dest[Count] := #0;
    Inc(Position, Count);
  end
  else Dest^ := #0;
  if Position < DataSize then
  begin
    Ch := ReadByteEC(PAnsiChar(Data) + Position);
    if (Ch = 0) or (Ch = CarriageReturnCode) or (Ch = LineFeedCode) then Inc(Position, 1);
    if Position < DataSize then
    begin
      Ch := ReadByteEC(PAnsiChar(Data) + Position);
      if (Ch = 0) or (Ch = CarriageReturnCode) or (Ch = LineFeedCode) then Inc(Position, 1);
    end;
  end;
  Result := Dest;
end;
{ @end $7B896C }

{ @routine $7B89E8 TBufEC_ReadAnsiTextLine }
function TBufEC.ReadAnsiTextLine: AnsiString;
var
  Count: Integer;
begin
  Count := GetAnsiTextLineLength;
  if Count > 0 then
  begin
    SetLength(Result, Count);
    ReadAnsiTextLineToBuffer(PAnsiChar(Result));
  end
  else
  begin
    SetLength(Result, 2);
    ReadAnsiTextLineToBuffer(PAnsiChar(Result));
    Result := '';
  end;
end;
{ @end $7B89E8 }

{ @routine $7B8A3C TBufEC_ReadWideTextLineToBuffer }
function TBufEC.ReadWideTextLineToBuffer(Dest: PWideChar): PWideChar;
var
  Count: Integer;
  Ch: Word;
begin
  Count := GetWideTextLineLength;
  if Count > 0 then
  begin
    Windows.CopyMemory(Dest, PAnsiChar(Data) + Position, Count * SizeOf(WideChar));
    Dest[Count] := #0;
    Inc(Position, Count * SizeOf(WideChar));
  end
  else Dest^ := #0;
  if Position + 1 < DataSize then
  begin
    Ch := ReadWordEC(PAnsiChar(Data) + Position);
    if (Ch = 0) or (Ch = CarriageReturnCode) or (Ch = LineFeedCode) then Inc(Position, SizeOf(WideChar));
    if Position + 1 < DataSize then
    begin
      Ch := ReadWordEC(PAnsiChar(Data) + Position);
      if (Ch = 0) or (Ch = CarriageReturnCode) or (Ch = LineFeedCode) then Inc(Position, SizeOf(WideChar));
    end;
  end;
  Result := Dest;
end;
{ @end $7B8A3C }

{ @routine $7B8AD4 TBufEC_ReadWideTextLine }
function TBufEC.ReadWideTextLine: WideString;
var
  Count: Integer;
begin
  Count := GetWideTextLineLength;
  if Count > 0 then
  begin
    SetLength(Result, Count);
    ReadWideTextLineToBuffer(PWideChar(Result));
  end
  else
  begin
    SetLength(Result, 2);
    ReadWideTextLineToBuffer(PWideChar(Result));
    Result := '';
  end;
end;
{ @end $7B8AD4 }

{ @routine $7B8B28 TBufEC_ReadWideString }
function TBufEC.ReadWideString: WideString;
var
  Count: Integer;
begin
  Count := GetWideStringLength;
  if Count > 0 then
  begin
    SetLength(Result, Count);
    ReadWideStringToBuffer(PWideChar(Result));
    SetLength(Result, Count);
  end
  else
  begin
    SetLength(Result, 1);
    ReadWideStringToBuffer(@Count);
    SetLength(Result, 0);
    Result := '';
  end;
end;
{ @end $7B8B28 }

{ @routine $7B8B90 TBufEC_CompressZlibPayloadInPlace }
function TBufEC.CompressZlibPayloadInPlace(FastMode: Boolean): Boolean;
var
  Mode, ByteCount: Integer;
  Buffer: Pointer;
begin
  Mode := 0;
  if FastMode = True then Mode := 0;
  if DataSize < 8 then
  begin
    Result := False;
    Exit;
  end;
  Buffer := AllocEC(DataSize);
  ByteCount := OKGF_ZLib_Compress(Buffer, Data, DataSize, Mode);
  if ByteCount = 0 then
  begin
    FreeEC(Buffer);
    Result := False;
    Exit;
  end;
  FreeEC(Data);
  Data := Buffer;
  DataSize := ByteCount;
  Capacity := ByteCount;
  Position := 0;
  Result := True;
end;
{ @end $7B8B90 }

{ @routine $7B8BF0 TBufEC_ExpandZlibPayloadInPlace }
function TBufEC.ExpandZlibPayloadInPlace: Boolean;
var
  ByteCount: Integer;
  Buffer: Pointer;
begin
  if DataSize < 8 then
  begin
    Result := False;
    Exit;
  end;
  ByteCount := OKGF_ZLib_UnCompress(nil, 0, Data, DataSize);
  if ByteCount = 0 then
  begin
    Result := False;
    Exit;
  end;
  Buffer := AllocEC(ByteCount);
  ByteCount := OKGF_ZLib_UnCompress(Buffer, ByteCount, Data, DataSize);
  if ByteCount = 0 then
  begin
    FreeEC(Buffer);
    Result := False;
    Exit;
  end;
  FreeEC(Data);
  Data := Buffer;
  DataSize := ByteCount;
  Capacity := ByteCount;
  Position := 0;
  Result := True;
end;
{ @end $7B8BF0 }

{ @routine $7B8CB4 TBufEC_ApplyDatXorCipher }
procedure TBufEC.ApplyDatXorCipher(Seed: Integer);
var
  State, i: Integer;
  Cursor: PByte;

  // @nested $7B8C60 StepDatXorSeedState
  function StepDatXorSeedState: Integer; // @addr 0x007B8C60 @ida "int __cdecl $name(void *ParentFrame);" @note "Nested helper of TBufEC.ApplyDatXorCipher; requires its parent stack frame."
  begin
    State := SeedRngMultiplier * (State mod SeedRngQuotient) - SeedRngRemainder * (State div SeedRngQuotient);
    if State <= 0 then State := State + SeedRngModulus;
    Result := State - 1;
  end;

begin
  State := Seed;
  Cursor := Data;
  for i := 0 to DataSize - 1 do
  begin
    Cursor^ := Cursor^ xor Byte(StepDatXorSeedState);
    Cursor := PByte(PAnsiChar(Cursor) + 1);
  end;
end;
{ @end $7B8CB4 }

{ @routine $7B8CDC TBufEC_ComputeCrc32 }
function TBufEC.ComputeCrc32: Cardinal;
begin
  Result := CrcUnit.ComputeCrc32(Data, DataSize);
end;
{ @end $7B8CDC }

{ @routine $7B8CE8 TBufEC_ComputeCrc32Range }
function TBufEC.ComputeCrc32Range(StartOffset, EndOffset: Integer): Cardinal;
begin
  Result := CrcUnit.ComputeCrc32(PAnsiChar(Data) + StartOffset, EndOffset - StartOffset);
end;
{ @end $7B8CE8 }

{ @routine $7B8CF8 TBufEC_UpdateEmbeddedCrc32 }
procedure TBufEC.UpdateEmbeddedCrc32(StartOffset, EndOffset, CrcOffset: Integer);
var
  WholeCrc, PreviousPrefixCrc, NewPrefixCrc: Cardinal;
begin
  if CrcOffset < StartOffset then raise Exception.Create('CRC update error');
  if CrcOffset + SizeOf(TEmbeddedCrc32EC) > EndOffset then raise Exception.Create('CRC update error');
  WholeCrc := ExtendCrc32(0, PAnsiChar(Data) + StartOffset, EndOffset - StartOffset);
  PreviousPrefixCrc := ExtendCrc32(0, PAnsiChar(Data) + StartOffset, CrcOffset - StartOffset + SizeOf(TEmbeddedCrc32EC));
  PEmbeddedCrc32EC(PAnsiChar(Data) + CrcOffset).RangeCrc := WholeCrc;
  NewPrefixCrc := ExtendCrc32(0, PAnsiChar(Data) + StartOffset, CrcOffset - StartOffset + SizeOf(WholeCrc));
  WriteCrc32Correction(NewPrefixCrc, PreviousPrefixCrc, CrcOffset + SizeOf(WholeCrc) + PAnsiChar(Data));
end;
{ @end $7B8CF8 }

{ @routine $7B8DC0 TBufEC_LoadFromFileChunk }
procedure TBufEC.LoadFromFileChunk(SourceFile: TFileEC; ByteCount: Integer);
var
  ChunkSize: Integer;
  Cursor: Pointer;
begin
  Clear;
  SourceFile.AcquireReadWriteHandle;
  try
    SetSize(ByteCount);
    Cursor := Data;
    if ByteCount > 0 then
    begin
      while True do
      begin
        ChunkSize := Min(MaxFileReadChunkSize, ByteCount);
        SourceFile.ReadBuffer(Cursor, ChunkSize);
        Cursor := AddPointerOffset(Cursor, ChunkSize);
        Dec(ByteCount, ChunkSize);
        if ByteCount > 0 then SysUtils.Sleep(1);
        if ByteCount <= 0 then Break;
      end;
    end;
  except
    Clear;
  end;
  SourceFile.ReleaseHandle;
end;
{ @end $7B8DC0 }

{ @routine $7B8E70 TBufEC_LoadFromFile }
procedure TBufEC.LoadFromFile(SourceFile: TFileEC);
var
  ByteCount: Integer;
begin
  Clear;
  SourceFile.AcquireReadWriteHandle;
  try
    ByteCount := SourceFile.GetSize - SourceFile.GetPointer;
    SetSize(ByteCount);
    SourceFile.ReadBuffer(Data, ByteCount);
  except
    Clear;
  end;
  SourceFile.ReleaseHandle;
end;
{ @end $7B8E70 }

{ @routine $7B8EF8 TBufEC_LoadFromWideFilePath }
procedure TBufEC.LoadFromWideFilePath(FileName: PWideChar);
var
  SourceFile: TFileEC;
begin
  SourceFile := TFileEC.Create;
  try
    SourceFile.SetFileName(WideString(FileName));
    SourceFile.AcquireReadHandle(False);
    LoadFromFile(SourceFile);
  finally
    SourceFile.Free;
  end;
end;
{ @end $7B8EF8 }

{ @routine $7B8FA0 TBufEC_SaveToFile }
procedure TBufEC.SaveToFile(DestFile: TFileEC);
begin
  DestFile.WriteBuffer(Data, DataSize);
end;
{ @end $7B8FA0 }

end.
