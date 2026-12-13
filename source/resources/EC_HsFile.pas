unit EC_HsFile;

interface

uses SyncObjs;

type
  THsFolderEC = class;
  PPackEntryEC = ^TPackEntryEC;
  TPackEntryEC = packed record // @size 0x9E
    StoredSize: Cardinal; // @offset 0x00
    DataSize: Cardinal; // @offset 0x04
    UpperName: array[0..62] of AnsiChar; // @offset 0x08
    OriginalName: array[0..62] of AnsiChar; // @offset 0x47
    // Kind 2 is compressed data; kind 3 is a child folder.
    Kind: Integer; // @offset 0x86
    KindCopy: Integer; // @offset 0x8A
    Flags: Cardinal; // @offset 0x8E
    // The four bytes at +0x92 remain unresolved.
    Gap92: array[0..3] of Byte; { @offset 146 }
    TargetOffset: Cardinal; // @offset 0x96
    ChildFolder: THsFolderEC; // @offset 0x9A
  end;

  THsFolderEC = class(TObject) // @size 0x24
  public
    UpperName: AnsiString; // @offset 0x04
    OriginalName: AnsiString; // @offset 0x08
    HeaderSize: Cardinal; // @offset 0x0C
    EntryCount: Cardinal; // @offset 0x10
    EntryRecordSize: Cardinal; // @offset 0x14
    Parent: THsFolderEC; // @offset 0x18
    EntryBuffer: PPackEntryEC; // @offset 0x1C
    ChangedFlag: Boolean; // @offset 0x20
    InitializedEmptyFlag: Boolean; // @offset 0x21

    constructor Create(FolderName: AnsiString); // @addr 0x007B60AC
    constructor CreateChild(FolderName: AnsiString; Parent: THsFolderEC); // @addr 0x007B6168 @ida "THsFolderEC *__userpurge $name@<eax>(void *SelfOrClass@<eax>, unsigned __int8 Allocate@<dl>, char *FolderName@<ecx>, THsFolderEC *Parent);"
    destructor Destroy; override; // @addr 0x007B6228
    function GetEntry(Index: Cardinal): PPackEntryEC; // @addr 0x007B6248 @note "Returns nil for an out-of-range index."
    function FindEntry(EntryName: AnsiString): PPackEntryEC; // @addr 0x007B6264 @note "Uppercases EntryName and skips entries with nonzero Flags."
    procedure InitializeEmpty; // @addr 0x007B631C @note "Requires an unloaded folder."
    function Load(FileHandle: Cardinal; SubtreeOffset: Cardinal): Boolean; // @addr 0x007B6344 @note "Returns false when already loaded; flagged child folders are skipped."
    procedure Unload; // @addr 0x007B6508 @note "Marks this folder and its parent changed."
    function ResolveEntryByPath(EntryPath: AnsiString): PPackEntryEC; // @addr 0x007B6584 @note "Accepts slash and backslash separators; returns nil when absent."
    procedure UpdateParentEntry; // @addr 0x007B6640 @note "Invalidates the parent's stored target offset."
  end;

  THashSlotEC = packed record // @size 0x34
    FullHash: Cardinal; // @offset 0x00
    MappedValue: Integer; // @offset 0x04
    HitCount: Cardinal; // @offset 0x08
    Unknown0C: Integer; // @offset 0x0C
    KeySuffix: array[0..31] of AnsiChar; // @offset 0x10
    // +0x0C is set to one on insertion; +0x30 remains unresolved.
    Gap30: array[0..3] of Byte; { @offset 48 }
  end;
  THashSlotArray = array[0..1023] of THashSlotEC;

  TPackOpenSlotEC = packed record // @size 0x1E
    FileHandle: Cardinal; // @offset 0x00
    IsAvailable: Boolean; // @offset 0x04
    DataStartOffset: Cardinal; // @offset 0x05
    CurrentDataOffset: Cardinal; // @offset 0x09
    DataSize: Cardinal; // @offset 0x0D
    CompressedBlockBuffer: Pointer; // @offset 0x11
    DecompressedBlockBuffer: Pointer; // @offset 0x15
    UsesChainedBlocks: Boolean; // @offset 0x19
    CurrentBlockIndex: Integer; // @offset 0x1A
  end;
  TPackOpenSlotArray = array[0..15] of TPackOpenSlotEC;

  TPackFileEC = class(TObject) // @size 0x210
  public
    NextPack: TPackFileEC; // @offset 0x04
    PrevPack: TPackFileEC; // @offset 0x08
    UseLooseFiles: Boolean; // @offset 0x0C
    PackageHandle: Cardinal; // @offset 0x10
    PackagePath: AnsiString; // @offset 0x14
    RootFolder: THsFolderEC; // @offset 0x18
    OpenSlots: TPackOpenSlotArray; // @offset 0x1C
    RootSubtreeOffset: Cardinal; // @offset 0x1FC
    Gap200: array[0..11] of Byte; { @offset 512 }
    CollectionIndex: Integer; // @offset 0x20C

    constructor Create; // @addr 0x007B4EA4
    destructor Destroy; override; // @addr 0x007B4F18
    procedure SetPackagePath(NewPackagePath: AnsiString); // @addr 0x007B4F40 @note "Does not close an open package."
    procedure CloseAllOpenEntrySlots; // @addr 0x007B4F8C
    function Open: Boolean; // @addr 0x007B4FBC @note "Opens the package read/write; loose-file mode creates an empty root folder."
    function Close: Boolean; // @addr 0x007B51DC @note "Invalidates all open slots; returns false when already closed."
    function CloseForDestroy: Boolean; // @addr 0x007B5234
    function FindFreeOpenSlotIndex: Integer; // @addr 0x007B528C @note "Returns -1 when all sixteen slots are occupied."
    function OpenEntryByPath(EntryPath: AnsiString; DesiredAccess: Cardinal): Integer; // @addr 0x007B52AC @note "Returns a slot or -1; DesiredAccess applies only to loose files."
    function CreateLooseFile(FilePath: WideString): Integer; // @addr 0x007B55F4 @note "Creates or truncates a loose file for read/write access; returns a slot or -1."
    function CloseEntrySlot(SlotIndex: Cardinal): Boolean; // @addr 0x007B56C0
    function GetChainedBlockStoredSizeAtIndex(FirstBlockOffset: Cardinal; BlockIndex: Cardinal): Cardinal; // @addr 0x007B5884 @note "Leaves PackageHandle at the selected payload; I/O errors are unchecked."
    function ReadEntrySlot(SlotIndex: Cardinal; Buffer: Pointer; ByteCount: Cardinal): Boolean; // @addr 0x007B58D0 @note "Compressed reads do not enforce logical EOF or report decompressor and short-block failures."
    function WriteEntrySlot(SlotIndex: Cardinal; Buffer: Pointer; ByteCount: Cardinal): Boolean; // @addr 0x007B5B60 @note "Rejects compressed entries."
    function SeekEntrySlot(SlotIndex: Cardinal; Offset: Cardinal; Origin: Integer): Boolean; // @addr 0x007B5D18 @note "Origin 1 adds to the current position, 2 subtracts from size, otherwise Offset is absolute. Only compressed entries reject positions beyond DataSize."
    function GetEntrySlotPosition(SlotIndex: Cardinal): Cardinal; // @addr 0x007B5ED8 @note "Returns 0xFFFFFFFF for an unavailable slot or SlotIndex=0xFFFFFFFF."
    function GetEntrySlotSize(SlotIndex: Cardinal): Cardinal; // @addr 0x007B5FC4 @note "Returns 0xFFFFFFFF for an unavailable slot or SlotIndex=0xFFFFFFFF."
  end;
  TPackFileArray = array[0..127] of TPackFileEC;

  THashEC = class(TObject) // @size 0xD01C
  public
    OperationCount: Cardinal; // @offset 0x04
    HitCount: Cardinal; // @offset 0x08
    // Incremented on every hit alongside HitCount; no distinct use recovered.
    HitCountCopy: Cardinal; // @offset 0x0C
    StaleValueCount: Cardinal; // @offset 0x10
    MissCount: Cardinal; // @offset 0x14
    ReservedText: AnsiString; // @offset $18 Native THashEC cleanup owns this otherwise unused field.
    Slots: THashSlotArray; // @offset 0x1C

    constructor Create; // @addr 0x007B6DE4
    destructor Destroy; override; // @addr 0x007B6E1C
    function ComputeLookupBucketAndFullHash(var Key: AnsiString; out FullHash: Cardinal): Integer; // @addr 0x007B6E3C @note "Key is not modified; only its trailing 32 bytes contribute to the hash."
    function FindOrInsertKeySlot(Key: AnsiString): Integer; // @addr 0x007B6E88 @note "Returns -1 on failure. Native probing can reach slot 1024; promoted hits return the pre-swap index."
    procedure SetSlotMappedValue(SlotIndex: Integer; Value: Integer); // @addr 0x007B7004
    function InitializeEmptyTable(BucketCount: Integer): Boolean; // @addr 0x007B700C @note "Ignores BucketCount; the table has 1024 buckets. Always returns true."
    function ReleaseTable: Boolean; // @addr 0x007B7040 @note "Returns true without changing the table."
    function GetSlotMappedValue(SlotIndex: Integer): Integer; // @addr 0x007B7044
    procedure MaybeResetStatistics; // @addr 0x007B704C
    procedure NoteStaleMappedValue; // @addr 0x007B7084
  end;

  TPackCollectionEC = class(TObject) // @size 0x214
  public
    FirstPack: TPackFileEC; // @offset 0x04
    LastPack: TPackFileEC; // @offset 0x08
    NameToPackIndexHash: THashEC; // @offset 0x0C
    UseFastNameIndex: Boolean; // @offset 0x10
    PackByIndex: TPackFileArray; // @offset 0x14

    constructor Create; // @addr 0x007B675C
    destructor Destroy; override; // @addr 0x007B67A4 @note "Unlinks packs without freeing them."
    procedure Clear(FreePacks: Boolean); // @addr 0x007B67C8 @note "Frees the name hash even when FreePacks is false."
    // List mutations rebuild PackByIndex and CollectionIndex without clearing the name hash.
    // The fixed array's 128-package capacity is not checked.
    procedure AddPackToFront(Pack: TPackFileEC); // @addr 0x007B6808
    procedure AddPackToBack(Pack: TPackFileEC); // @addr 0x007B6880
    procedure RemovePack(Pack: TPackFileEC; FreePack: Boolean); // @addr 0x007B68F8 @note "When retained, Pack keeps its old links and CollectionIndex."
    function OpenAllPackages: Boolean; // @addr 0x007B6968 @note "A false result rolls back previously opened packages."
    function CloseAllPackages: Boolean; // @addr 0x007B69E0 @note "Returns true regardless of individual close results."
    function GetPackByIndex(PackIndex: Integer): TPackFileEC; // @addr 0x007B6A10 @note "Returns nil when out of range."
    function OpenEntryByPathAcrossPackages(EntryPath: AnsiString; DesiredAccess: Cardinal; FirstPackageOnly: Boolean): Integer; // @addr 0x007B6A24 @note "Returns package index * 16 + slot, or -1."
    function CreateLooseFile(FilePath: WideString): Integer; // @addr 0x007B6B8C @note "Uses the first package; truncates existing files. Returns a handle or -1."
    function CloseEntryHandle(Handle: Integer): Boolean; // @addr 0x007B6BEC
    function ReadEntryHandle(Handle: Integer; var Buffer; ByteCount: Cardinal): Boolean; // @addr 0x007B6C1C
    function WriteEntryHandle(Handle: Integer; var Buffer; ByteCount: Cardinal): Boolean; // @addr 0x007B6C60
    function SeekEntryHandle(Handle: Integer; Offset: Cardinal; Origin: Integer): Boolean; // @addr 0x007B6CA4
    function GetEntryHandlePosition(Handle: Integer): Cardinal; // @addr 0x007B6CE8 @note "Returns 0xFFFFFFFF for an invalid handle."
    function GetEntryHandleSize(Handle: Integer): Cardinal; // @addr 0x007B6D18 @note "Returns 0xFFFFFFFF for an invalid handle."
  end;

var
  PackageCollection: TPackCollectionEC; // @addr 0x0081CEC8
  PackageFileLock: TCriticalSection; // @addr 0x0081CECC
  LooseFileRoot: AnsiString; // @addr 0x0081CED0
function OffsetPackPointer(Data: Pointer; ByteOffset: Cardinal): Pointer; // @addr $7B4D00
function AnsiBeforeFirstDelimiter(Text: AnsiString; Delimiters: AnsiString): AnsiString; // @addr 0x007B4D04 @note "Returns Text when no delimiter occurs."
function AnsiAfterFirstDelimiter(Text: AnsiString; Delimiters: AnsiString): AnsiString; // @addr 0x007B4DCC @note "Returns an empty string when no delimiter occurs."
function MatchLookupKeySuffix(var Key: AnsiString; SuffixBytes: PAnsiChar; SuffixLength: Integer): Boolean; // @addr 0x007B6D48 @note "Ignores SuffixLength; compares up to 32 trailing key bytes without checking stored length. Key is not modified."
procedure CopyLookupKeySuffix(DestSuffixBytes: PAnsiChar; SuffixLength: Integer; var Key: AnsiString); // @addr 0x007B6DA0 @note "Ignores SuffixLength; copies up to 32 trailing key bytes without terminator or padding. Key is not modified."

{$IFDEF DECOMP_METADATA}
type
  PHsFolderEC = ^THsFolderEC;
{$ENDIF}

implementation

uses EC_OKGF, SysUtils, Windows;

const
  // A collection handle combines the package index and its four-bit open slot.
  PackOpenSlotShift = 4;
  PackOpenSlotCount = 1 shl PackOpenSlotShift;
  PackCompressionBlockShift = 16;
  PackCompressionBlockSize = 1 shl PackCompressionBlockShift;
  PackCompressedBufferSize = 72112;
  PackSlotRangeError = 'Номер файла не может быть более ';

{ @routine $7B4D00 OffsetPackPointer }
function OffsetPackPointer(Data: Pointer; ByteOffset: Cardinal): Pointer;
begin
  Result := PAnsiChar(Data) + Integer(ByteOffset);
end;
{ @end $7B4D00 }

{ @routine $7B4D04 AnsiBeforeFirstDelimiter }
function AnsiBeforeFirstDelimiter(Text, Delimiters: AnsiString): AnsiString;
var i, j: Integer;
begin
  i := 1;
  while i <= Length(Text) do
  begin
    for j := 1 to Length(Delimiters) do
      if Delimiters[j] = Text[i] then
      begin
        Result := Copy(Text, 1, i - 1);
        Exit;
      end;
    Inc(i);
  end;
  Result := Text;
end;
{ @end $7B4D04 }

{ @routine $7B4DCC AnsiAfterFirstDelimiter }
function AnsiAfterFirstDelimiter(Text, Delimiters: AnsiString): AnsiString;
var i, j: Integer;
begin
  i := 1;
  while i <= Length(Text) do
  begin
    for j := 1 to Length(Delimiters) do
      if Delimiters[j] = Text[i] then
      begin
        Result := Copy(Text, i + 1, Length(Text) - i);
        Exit;
      end;
    Inc(i);
  end;
  Result := '';
end;
{ @end $7B4DCC }

{ @routine $7B4EA4 TPackFileEC_Create }
constructor TPackFileEC.Create;
var i: Integer;
begin
  PackageHandle := INVALID_HANDLE_VALUE;
  UseLooseFiles := False;
  PackagePath := '';
  RootFolder := nil;
  RootSubtreeOffset := 0;
  NextPack := nil;
  PrevPack := nil;
  CollectionIndex := -1;
  for i := Low(OpenSlots) to High(OpenSlots) do OpenSlots[i].IsAvailable := True;
end;
{ @end $7B4EA4 }

{ @routine $7B4F18 TPackFileEC_Destroy }
destructor TPackFileEC.Destroy;
begin
  CloseAllOpenEntrySlots;
  CloseForDestroy;
end;
{ @end $7B4F18 }

{ @routine $7B4F40 TPackFileEC_SetPackagePath }
procedure TPackFileEC.SetPackagePath(NewPackagePath: AnsiString);
begin
  PackagePath := NewPackagePath;
end;
{ @end $7B4F40 }

{ @routine $7B4F8C TPackFileEC_CloseAllOpenEntrySlots }
procedure TPackFileEC.CloseAllOpenEntrySlots;
var i: Integer;
begin
  for i := Low(OpenSlots) to High(OpenSlots) do
    if not OpenSlots[i].IsAvailable then
    begin
      CloseEntrySlot(i);
      OpenSlots[i].IsAvailable := True;
    end;
end;
{ @end $7B4F8C }

{ @routine $7B4FBC TPackFileEC_Open }
function TPackFileEC.Open: Boolean;
var BytesRead: Cardinal;
begin
  if (PackageHandle <> INVALID_HANDLE_VALUE) or (RootFolder <> nil) then Close;
  if UseLooseFiles then
  begin
    RootSubtreeOffset := 0;
    RootFolder := THsFolderEC.Create('');
    RootFolder.InitializeEmpty;
    Result := True;
    Exit;
  end;

  PackageHandle := Windows.CreateFileA(PAnsiChar(PackagePath), GENERIC_READ or GENERIC_WRITE,
    FILE_SHARE_READ or FILE_SHARE_WRITE, nil, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if PackageHandle = INVALID_HANDLE_VALUE then
  begin
    raise Exception.Create('Error openning package file [READ]:' + PackagePath);
    PackageHandle := INVALID_HANDLE_VALUE;
    Exit;
  end;

  if not Windows.ReadFile(PackageHandle, RootSubtreeOffset, SizeOf(RootSubtreeOffset), BytesRead, nil) then
  begin
    Windows.CloseHandle(PackageHandle);
    raise Exception.Create('Error reading package file:' + PackagePath);
    PackageHandle := INVALID_HANDLE_VALUE;
    Exit;
  end;

  RootFolder := THsFolderEC.Create('');
  if not RootFolder.Load(PackageHandle, RootSubtreeOffset) then
  begin
    RootFolder.Free;
    RootFolder := nil;
    Close;
    raise Exception.Create('Error reading file system of the package file:' + PackagePath);
    Exit;
  end;

  Result := True;
end;
{ @end $7B4FBC }

{ @routine $7B51DC TPackFileEC_Close }
function TPackFileEC.Close: Boolean;
var Success: Boolean;
begin
  Result := False;
  if (PackageHandle = INVALID_HANDLE_VALUE) and (RootFolder = nil) then Exit;
  CloseAllOpenEntrySlots;
  if RootFolder <> nil then
  begin
    RootFolder.Free;
    RootFolder := nil;
  end;
  if PackageHandle <> INVALID_HANDLE_VALUE then Success := Windows.CloseHandle(PackageHandle)
  else Success := True;
  PackageHandle := INVALID_HANDLE_VALUE;
  if Success then Result := True;
end;
{ @end $7B51DC }

{ @routine $7B5234 TPackFileEC_CloseForDestroy }
function TPackFileEC.CloseForDestroy: Boolean;
var Success: Boolean;
begin
  Result := False;
  if (PackageHandle = INVALID_HANDLE_VALUE) and (RootFolder = nil) then Exit;
  CloseAllOpenEntrySlots;
  if RootFolder <> nil then
  begin
    RootFolder.Free;
    RootFolder := nil;
  end;
  if PackageHandle <> INVALID_HANDLE_VALUE then Success := Windows.CloseHandle(PackageHandle)
  else Success := True;
  PackageHandle := INVALID_HANDLE_VALUE;
  if Success then Result := True;
end;
{ @end $7B5234 }

{ @routine $7B528C TPackFileEC_FindFreeOpenSlotIndex }
function TPackFileEC.FindFreeOpenSlotIndex: Integer;
var i: Integer;
begin
  for i := Low(OpenSlots) to High(OpenSlots) do
    if OpenSlots[i].IsAvailable then begin Result := i; Exit end;
  Result := -1;
end;
{ @end $7B528C }

{ @routine $7B52AC TPackFileEC_OpenEntryByPath }
function TPackFileEC.OpenEntryByPath(EntryPath: AnsiString; DesiredAccess: Cardinal): Integer;
var Slot: Integer; Entry: PPackEntryEC; Position: Cardinal;
begin
  Result := -1;
  Slot := FindFreeOpenSlotIndex;
  if Slot = -1 then Exit;
  if RootFolder = nil then raise Exception.Create('Package not opened :' + EntryPath);
  if not UseLooseFiles then
  begin
    Entry := RootFolder.ResolveEntryByPath(EntryPath);
    if Entry = nil then Exit;
  end
  else
  begin
    if not SysUtils.FileExists(LooseFileRoot + EntryPath) then Exit;
    OpenSlots[Slot].FileHandle := Windows.CreateFileA(PAnsiChar(LooseFileRoot + EntryPath), DesiredAccess,
      FILE_SHARE_READ, nil, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if OpenSlots[Slot].FileHandle = INVALID_HANDLE_VALUE then Exit;
    OpenSlots[Slot].DataStartOffset := 0;
    OpenSlots[Slot].CurrentDataOffset := 0;
    OpenSlots[Slot].DataSize := Windows.SetFilePointer(OpenSlots[Slot].FileHandle, 0, nil, FILE_END);
    OpenSlots[Slot].CompressedBlockBuffer := nil;
    OpenSlots[Slot].DecompressedBlockBuffer := nil;
    OpenSlots[Slot].UsesChainedBlocks := False;
    OpenSlots[Slot].CurrentBlockIndex := -1;
    if OpenSlots[Slot].DataSize = $FFFFFFFF then raise Exception.Create('Сбой в файловой системе :' + EntryPath);
    Position := Windows.SetFilePointer(OpenSlots[Slot].FileHandle, 0, nil, FILE_BEGIN);
    if Position = $FFFFFFFF then raise Exception.Create('Сбой в файловой системе:' + EntryPath);
    OpenSlots[Slot].IsAvailable := False;
    Result := Slot;
    Exit;
  end;
  if PackageHandle = INVALID_HANDLE_VALUE then Exit;
  OpenSlots[Slot].FileHandle := PackageHandle;
  OpenSlots[Slot].DataStartOffset := Entry.TargetOffset + 4;
  OpenSlots[Slot].CurrentDataOffset := Entry.TargetOffset + 4;
  OpenSlots[Slot].DataSize := Entry.DataSize;
  OpenSlots[Slot].IsAvailable := False;
  OpenSlots[Slot].UsesChainedBlocks := Entry.Kind = 2;
  OpenSlots[Slot].CurrentBlockIndex := -1;
  if OpenSlots[Slot].UsesChainedBlocks then
  begin
    OpenSlots[Slot].CompressedBlockBuffer := AllocMem(PackCompressedBufferSize);
    OpenSlots[Slot].DecompressedBlockBuffer := AllocMem(PackCompressionBlockSize);
  end
  else
  begin
    OpenSlots[Slot].CompressedBlockBuffer := nil;
    OpenSlots[Slot].DecompressedBlockBuffer := nil;
  end;
  Position := Windows.SetFilePointer(OpenSlots[Slot].FileHandle, OpenSlots[Slot].CurrentDataOffset, nil, FILE_BEGIN);
  if Position = $FFFFFFFF then raise Exception.Create('Сбой в пакетном файле :' + PackagePath + ':' + EntryPath);
  Result := Slot;
end;
{ @end $7B52AC }

{ @routine $7B55F4 TPackFileEC_CreateLooseFile }
function TPackFileEC.CreateLooseFile(FilePath: WideString): Integer;
var Slot: Integer;
begin
  Result := -1;
  Slot := FindFreeOpenSlotIndex;
  if Slot = -1 then Exit;
  OpenSlots[Slot].FileHandle := Windows.CreateFileW(PWideChar(FilePath), GENERIC_READ or GENERIC_WRITE,
    FILE_SHARE_READ, nil, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if OpenSlots[Slot].FileHandle = INVALID_HANDLE_VALUE then Exit;
  OpenSlots[Slot].DataStartOffset := 0;
  OpenSlots[Slot].CurrentDataOffset := 0;
  OpenSlots[Slot].DataSize := 0;
  OpenSlots[Slot].CompressedBlockBuffer := nil;
  OpenSlots[Slot].DecompressedBlockBuffer := nil;
  OpenSlots[Slot].UsesChainedBlocks := False;
  OpenSlots[Slot].CurrentBlockIndex := -1;
  OpenSlots[Slot].IsAvailable := False;
  Result := Slot;
end;
{ @end $7B55F4 }

{ @routine $7B56C0 TPackFileEC_CloseEntrySlot }
function TPackFileEC.CloseEntrySlot(SlotIndex: Cardinal): Boolean;
begin
  Result := False;
  if SlotIndex = $FFFFFFFF then Exit;
  if SlotIndex > High(OpenSlots) then
    raise Exception.Create(PackSlotRangeError + SysUtils.IntToStr(High(OpenSlots)) + ': ' + SysUtils.IntToStr(SlotIndex));
  if OpenSlots[SlotIndex].IsAvailable then Exit;
  Result := True;
  if OpenSlots[SlotIndex].FileHandle = PackageHandle then
  begin
    if OpenSlots[SlotIndex].UsesChainedBlocks then
    begin
      FreeMem(OpenSlots[SlotIndex].CompressedBlockBuffer);
      OpenSlots[SlotIndex].CompressedBlockBuffer := nil;
      FreeMem(OpenSlots[SlotIndex].DecompressedBlockBuffer);
      OpenSlots[SlotIndex].DecompressedBlockBuffer := nil;
    end;
    OpenSlots[SlotIndex].IsAvailable := True;
    Exit;
  end;
  if not Boolean(Windows.CloseHandle(OpenSlots[SlotIndex].FileHandle)) then
    raise Exception.Create('Ошибка закрытия файла : ' + SysUtils.IntToStr(SlotIndex));
  if OpenSlots[SlotIndex].UsesChainedBlocks then
  begin
    FreeMem(OpenSlots[SlotIndex].CompressedBlockBuffer);
    OpenSlots[SlotIndex].CompressedBlockBuffer := nil;
    FreeMem(OpenSlots[SlotIndex].DecompressedBlockBuffer);
    OpenSlots[SlotIndex].DecompressedBlockBuffer := nil;
  end;
  OpenSlots[SlotIndex].IsAvailable := True;
end;
{ @end $7B56C0 }

{ @routine $7B5884 TPackFileEC_GetChainedBlockStoredSizeAtIndex }
function TPackFileEC.GetChainedBlockStoredSizeAtIndex(FirstBlockOffset, BlockIndex: Cardinal): Cardinal;
var BytesRead, StoredSize, Offset: Cardinal;
begin
  Offset := FirstBlockOffset;
  while True do
  begin
    Windows.SetFilePointer(PackageHandle, Offset, nil, FILE_BEGIN);
    Windows.ReadFile(PackageHandle, StoredSize, SizeOf(StoredSize), BytesRead, nil);
    if BlockIndex = 0 then Break;
    Dec(BlockIndex);
    Offset := Offset + StoredSize + SizeOf(StoredSize);
  end;
  Result := StoredSize;
end;
{ @end $7B5884 }

{ @routine $7B58D0 TPackFileEC_ReadEntrySlot }
function TPackFileEC.ReadEntrySlot(SlotIndex: Cardinal; Buffer: Pointer; ByteCount: Cardinal): Boolean;
var BytesRead, BlockIndex, BlockOffset, ChunkSize, StoredSize, RelativeOffset: Cardinal;
    Decoded, Dest: Pointer;
begin
  Result := False;
  if SlotIndex = $FFFFFFFF then Exit;
  if SlotIndex > High(OpenSlots) then
    raise Exception.Create(PackSlotRangeError + SysUtils.IntToStr(High(OpenSlots)) + ': ' + SysUtils.IntToStr(SlotIndex));
  if OpenSlots[SlotIndex].IsAvailable then Exit;
  if OpenSlots[SlotIndex].UsesChainedBlocks then
  begin
    Decoded := OpenSlots[SlotIndex].DecompressedBlockBuffer;
    Dest := Buffer;
    while ByteCount <> 0 do
    begin
      RelativeOffset := OpenSlots[SlotIndex].CurrentDataOffset - OpenSlots[SlotIndex].DataStartOffset;
      BlockIndex := RelativeOffset shr PackCompressionBlockShift;
      BlockOffset := RelativeOffset - BlockIndex * PackCompressionBlockSize;
      ChunkSize := ByteCount;
      if PackCompressionBlockSize - BlockOffset < ChunkSize then
        ChunkSize := PackCompressionBlockSize - BlockOffset;
      if OpenSlots[SlotIndex].CurrentBlockIndex <> Integer(BlockIndex) then
      begin
        StoredSize := GetChainedBlockStoredSizeAtIndex(OpenSlots[SlotIndex].DataStartOffset, BlockIndex);
        Result := Windows.ReadFile(PackageHandle, OpenSlots[SlotIndex].CompressedBlockBuffer^, StoredSize, BytesRead, nil);
        if not Result then Exit;
        OKGF_ZLib_UnCompress2(OpenSlots[SlotIndex].DecompressedBlockBuffer, PackCompressionBlockSize,
          OpenSlots[SlotIndex].CompressedBlockBuffer, StoredSize);
        OpenSlots[SlotIndex].CurrentBlockIndex := BlockIndex;
      end;
      Move(OffsetPackPointer(Decoded, BlockOffset)^, Dest^, ChunkSize);
      Dest := OffsetPackPointer(Dest, ChunkSize);
      Dec(ByteCount, ChunkSize);
      Inc(OpenSlots[SlotIndex].CurrentDataOffset, ChunkSize);
    end;
    Result := True;
  end
  else
  begin
    Windows.SetFilePointer(OpenSlots[SlotIndex].FileHandle, OpenSlots[SlotIndex].CurrentDataOffset, nil, FILE_BEGIN);
    Result := Windows.ReadFile(OpenSlots[SlotIndex].FileHandle, Buffer^, ByteCount, BytesRead, nil);
    Result := Result and (ByteCount = BytesRead);
    Inc(OpenSlots[SlotIndex].CurrentDataOffset, BytesRead);
  end;
end;
{ @end $7B58D0 }

{ @routine $7B5B60 TPackFileEC_WriteEntrySlot }
function TPackFileEC.WriteEntrySlot(SlotIndex: Cardinal; Buffer: Pointer; ByteCount: Cardinal): Boolean;
var BytesWritten, Size: Cardinal;
begin
  Result := False;
  if SlotIndex = $FFFFFFFF then Exit;
  if SlotIndex > High(OpenSlots) then
    raise Exception.Create(PackSlotRangeError + SysUtils.IntToStr(High(OpenSlots)) + ': ' + SysUtils.IntToStr(SlotIndex));
  if OpenSlots[SlotIndex].IsAvailable then Exit;
  if OpenSlots[SlotIndex].UsesChainedBlocks then raise Exception.Create('Ошибочная операция записи в сжатый файл');
  Windows.SetFilePointer(OpenSlots[SlotIndex].FileHandle, OpenSlots[SlotIndex].CurrentDataOffset, nil, FILE_BEGIN);
  Result := Windows.WriteFile(OpenSlots[SlotIndex].FileHandle, Buffer^, ByteCount, BytesWritten, nil);
  Result := Result and (ByteCount = BytesWritten);
  Inc(OpenSlots[SlotIndex].CurrentDataOffset, BytesWritten);
  Size := OpenSlots[SlotIndex].CurrentDataOffset - OpenSlots[SlotIndex].DataStartOffset;
  if Size > OpenSlots[SlotIndex].DataSize then OpenSlots[SlotIndex].DataSize := Size;
end;
{ @end $7B5B60 }

{ @routine $7B5D18 TPackFileEC_SeekEntrySlot }
function TPackFileEC.SeekEntrySlot(SlotIndex, Offset: Cardinal; Origin: Integer): Boolean;
var Position, BlockIndex: Cardinal;
begin
  Result := False;
  if SlotIndex = $FFFFFFFF then Exit;
  if SlotIndex > High(OpenSlots) then
    raise Exception.Create(PackSlotRangeError + SysUtils.IntToStr(High(OpenSlots)) + ': ' + SysUtils.IntToStr(SlotIndex));
  if OpenSlots[SlotIndex].IsAvailable then Exit;
  if Origin = FILE_CURRENT then Offset := OpenSlots[SlotIndex].CurrentDataOffset + Offset - OpenSlots[SlotIndex].DataStartOffset
  else if Origin = FILE_END then Offset := OpenSlots[SlotIndex].DataSize - Offset;
  if OpenSlots[SlotIndex].UsesChainedBlocks then
  begin
    if Offset > OpenSlots[SlotIndex].DataSize then Exit;
    BlockIndex := Offset shr PackCompressionBlockShift;
    if BlockIndex <> Cardinal(OpenSlots[SlotIndex].CurrentBlockIndex) then OpenSlots[SlotIndex].CurrentBlockIndex := -1;
    OpenSlots[SlotIndex].CurrentDataOffset := OpenSlots[SlotIndex].DataStartOffset + Offset;
  end
  else
  begin
    Position := Windows.SetFilePointer(OpenSlots[SlotIndex].FileHandle, OpenSlots[SlotIndex].DataStartOffset + Offset, nil, FILE_BEGIN);
    if Position = $FFFFFFFF then raise Exception.Create('Ошибка установки указателя в пакетном файле :' + PackagePath);
    OpenSlots[SlotIndex].CurrentDataOffset := Position;
  end;
  Result := True;
end;
{ @end $7B5D18 }

{ @routine $7B5ED8 TPackFileEC_GetEntrySlotPosition }
function TPackFileEC.GetEntrySlotPosition(SlotIndex: Cardinal): Cardinal;
begin
  Result := $FFFFFFFF;
  if SlotIndex = $FFFFFFFF then Exit;
  if SlotIndex > High(OpenSlots) then
    raise Exception.Create(PackSlotRangeError + SysUtils.IntToStr(High(OpenSlots)) + ': ' + SysUtils.IntToStr(SlotIndex));
  if OpenSlots[SlotIndex].IsAvailable then Exit;
  Result := OpenSlots[SlotIndex].CurrentDataOffset - OpenSlots[SlotIndex].DataStartOffset;
end;
{ @end $7B5ED8 }

{ @routine $7B5FC4 TPackFileEC_GetEntrySlotSize }
function TPackFileEC.GetEntrySlotSize(SlotIndex: Cardinal): Cardinal;
begin
  Result := $FFFFFFFF;
  if SlotIndex = $FFFFFFFF then Exit;
  if SlotIndex > High(OpenSlots) then
    raise Exception.Create(PackSlotRangeError + SysUtils.IntToStr(High(OpenSlots)) + ': ' + SysUtils.IntToStr(SlotIndex));
  if OpenSlots[SlotIndex].IsAvailable then Exit;
  Result := OpenSlots[SlotIndex].DataSize;
end;
{ @end $7B5FC4 }

{ @routine $7B60AC THsFolderEC_Create }
constructor THsFolderEC.Create(FolderName: AnsiString);
begin
  EntryBuffer := nil;
  HeaderSize := 12;
  EntryCount := 0;
  EntryRecordSize := SizeOf(TPackEntryEC);
  Parent := nil;
  OriginalName := FolderName;
  UpperName := SysUtils.UpperCase(FolderName);
  ChangedFlag := False;
  InitializedEmptyFlag := False;
end;
{ @end $7B60AC }

{ @routine $7B6168 THsFolderEC_CreateChild }
constructor THsFolderEC.CreateChild(FolderName: AnsiString; Parent: THsFolderEC);
begin
  EntryBuffer := nil;
  HeaderSize := 12;
  EntryCount := 0;
  EntryRecordSize := SizeOf(TPackEntryEC);
  Self.Parent := Parent;
  OriginalName := FolderName;
  UpperName := SysUtils.UpperCase(FolderName);
  ChangedFlag := False;
  InitializedEmptyFlag := False;
end;
{ @end $7B6168 }

{ @routine $7B6228 THsFolderEC_Destroy }
destructor THsFolderEC.Destroy;
begin
  Unload;
end;
{ @end $7B6228 }

{ @routine $7B6248 THsFolderEC_GetEntry }
function THsFolderEC.GetEntry(Index: Cardinal): PPackEntryEC;
begin
  if Index < EntryCount then Result := OffsetPackPointer(EntryBuffer, EntryRecordSize * Index)
  else Result := nil;
end;
{ @end $7B6248 }

{ @routine $7B6264 THsFolderEC_FindEntry }
function THsFolderEC.FindEntry(EntryName: AnsiString): PPackEntryEC;
var i: Integer; Entry: PPackEntryEC;
begin
  EntryName := SysUtils.UpperCase(EntryName);
  Result := nil;
  for i := 0 to EntryCount - 1 do
  begin
    Entry := GetEntry(i);
    if Entry.Flags = 0 then
      if SysUtils.StrComp(Entry.UpperName, PAnsiChar(EntryName)) = 0 then
      begin
        Result := Entry;
        Break;
      end;
  end;
end;
{ @end $7B6264 }

{ @routine $7B631C THsFolderEC_InitializeEmpty }
procedure THsFolderEC.InitializeEmpty;
begin
  EntryCount := 0;
  EntryRecordSize := SizeOf(TPackEntryEC);
  HeaderSize := EntryRecordSize * EntryCount + 12;
  EntryBuffer := nil;
  InitializedEmptyFlag := True;
  UpdateParentEntry;
end;
{ @end $7B631C }

{ @routine $7B6344 THsFolderEC_Load }
function THsFolderEC.Load(FileHandle, SubtreeOffset: Cardinal): Boolean;
var BytesRead: Cardinal; Success: Boolean; i: Integer; Entry: PPackEntryEC; Folder: THsFolderEC;
begin
  Result := False;
  if EntryBuffer <> nil then Exit;
  InitializedEmptyFlag := False;
  ChangedFlag := False;
  Windows.SetFilePointer(FileHandle, SubtreeOffset, nil, FILE_BEGIN);
  Success := Windows.ReadFile(FileHandle, HeaderSize, 12, BytesRead, nil);
  if not Success then Exit;
  if BytesRead <> 12 then Exit;
  if EntryRecordSize <> SizeOf(TPackEntryEC) then Exit;
  EntryBuffer := AllocMem(EntryCount * EntryRecordSize);
  for i := 0 to EntryCount - 1 do
  begin
    Success := Windows.ReadFile(FileHandle, GetEntry(i)^, EntryRecordSize, BytesRead, nil);
    if not Success or (BytesRead <> EntryRecordSize) then begin Unload; Exit end;
  end;
  for i := 0 to EntryCount - 1 do
  begin
    Entry := GetEntry(i);
    Entry.ChildFolder := nil;
    Entry.KindCopy := Entry.Kind;
  end;
  for i := 0 to EntryCount - 1 do
  begin
    Entry := GetEntry(i);
    if (Entry.Kind = 3) and (Entry.Flags = 0) then
    begin
      Folder := THsFolderEC.CreateChild(Entry.OriginalName + '', Self);
      Entry.ChildFolder := Folder;
      Success := Folder.Load(FileHandle, Entry.TargetOffset);
      if not Success then begin Unload; Exit end;
    end;
  end;
  Result := True;
end;
{ @end $7B6344 }

{ @routine $7B6508 THsFolderEC_Unload }
procedure THsFolderEC.Unload;
var i: Integer; Entry: PPackEntryEC;
begin
  if EntryBuffer = nil then Exit;
  for i := 0 to EntryCount - 1 do
  begin
    Entry := GetEntry(i);
    if (Entry.Kind = 3) and (Entry.Flags = 0) then
    begin
      if Entry.ChildFolder <> nil then Entry.ChildFolder.Free;
      Entry.ChildFolder := nil;
    end;
  end;
  FreeMem(EntryBuffer);
  EntryBuffer := nil;
  EntryCount := 0;
  HeaderSize := EntryCount * EntryRecordSize + 12;
  ChangedFlag := True;
  UpdateParentEntry;
end;
{ @end $7B6508 }

{ @routine $7B6584 THsFolderEC_ResolveEntryByPath }
function THsFolderEC.ResolveEntryByPath(EntryPath: AnsiString): PPackEntryEC;
var Head, Tail: AnsiString; Entry: PPackEntryEC; Folder: THsFolderEC;
begin
  Result := nil;
  Head := AnsiBeforeFirstDelimiter(EntryPath, '/\');
  Tail := AnsiAfterFirstDelimiter(EntryPath, '/\');
  Entry := FindEntry(Head);
  if Entry <> nil then
  begin
    if Entry.Kind = 3 then
    begin
      if Tail = '' then Result := Entry
      else
      begin
        Folder := Entry.ChildFolder;
        Result := Folder.ResolveEntryByPath(Tail);
      end;
    end
    else if Tail = '' then Result := Entry;
  end;
end;
{ @end $7B6584 }

{ @routine $7B6640 THsFolderEC_UpdateParentEntry }
procedure THsFolderEC.UpdateParentEntry;
var Entry: PPackEntryEC;
begin
  if Parent = nil then Exit;
  Entry := Parent.FindEntry(OriginalName);
  if Entry = nil then raise Exception.Create('Сбой в файловой системе пакетного файла - Folder: ' + UpperName);
  if Entry.Kind <> 3 then raise Exception.Create('Конфликт имен файл/директория: ' + UpperName);
  Entry.StoredSize := HeaderSize;
  Entry.TargetOffset := 0;
  Parent.ChangedFlag := True;
end;
{ @end $7B6640 }

{ @routine $7B675C TPackCollectionEC_Create }
constructor TPackCollectionEC.Create;
var i: Integer;
begin
  NameToPackIndexHash := nil;
  UseFastNameIndex := False;
  LastPack := nil;
  FirstPack := nil;
  for i := Low(PackByIndex) to High(PackByIndex) do PackByIndex[i] := nil;
end;
{ @end $7B675C }

{ @routine $7B67A4 TPackCollectionEC_Destroy }
destructor TPackCollectionEC.Destroy;
begin
  Clear(False);
end;
{ @end $7B67A4 }

{ @routine $7B67C8 TPackCollectionEC_Clear }
procedure TPackCollectionEC.Clear(FreePacks: Boolean);
var i: Integer;
begin
  for i := Low(PackByIndex) to High(PackByIndex) do PackByIndex[i] := nil;
  if NameToPackIndexHash <> nil then
  begin
    NameToPackIndexHash.Free;
    NameToPackIndexHash := nil;
  end;
  while FirstPack <> nil do RemovePack(FirstPack, FreePacks);
end;
{ @end $7B67C8 }

{ @routine $7B6808 TPackCollectionEC_AddPackToFront }
procedure TPackCollectionEC.AddPackToFront(Pack: TPackFileEC);
var Item: TPackFileEC; Count, i: Integer;
begin
  for i := Low(PackByIndex) to High(PackByIndex) do PackByIndex[i] := nil;
  if FirstPack = nil then
  begin
    FirstPack := Pack;
    LastPack := Pack;
    Pack.NextPack := nil;
    Pack.PrevPack := nil;
    Item := FirstPack;
    Count := 0;
    while Item <> nil do
    begin
      Item.CollectionIndex := Count;
      PackByIndex[Count] := Item;
      Inc(Count);
      Item := Item.NextPack;
    end;
  end
  else
  begin
    Pack.PrevPack := nil;
    Pack.NextPack := FirstPack;
    FirstPack.PrevPack := Pack;
    FirstPack := Pack;
    Item := FirstPack;
    Count := 0;
    while Item <> nil do
    begin
      Item.CollectionIndex := Count;
      PackByIndex[Count] := Item;
      Inc(Count);
      Item := Item.NextPack;
    end;
  end;
end;
{ @end $7B6808 }

{ @routine $7B6880 TPackCollectionEC_AddPackToBack }
procedure TPackCollectionEC.AddPackToBack(Pack: TPackFileEC);
var Item: TPackFileEC; Count, i: Integer;
begin
  for i := Low(PackByIndex) to High(PackByIndex) do PackByIndex[i] := nil;
  if FirstPack = nil then
  begin
    FirstPack := Pack;
    LastPack := Pack;
    Pack.NextPack := nil;
    Pack.PrevPack := nil;
    Item := FirstPack;
    Count := 0;
    while Item <> nil do
    begin
      Item.CollectionIndex := Count;
      PackByIndex[Count] := Item;
      Inc(Count);
      Item := Item.NextPack;
    end;
  end
  else
  begin
    Pack.PrevPack := LastPack;
    Pack.NextPack := nil;
    LastPack.NextPack := Pack;
    LastPack := Pack;
    Item := FirstPack;
    Count := 0;
    while Item <> nil do
    begin
      Item.CollectionIndex := Count;
      PackByIndex[Count] := Item;
      Inc(Count);
      Item := Item.NextPack;
    end;
  end;
end;
{ @end $7B6880 }

{ @routine $7B68F8 TPackCollectionEC_RemovePack }
procedure TPackCollectionEC.RemovePack(Pack: TPackFileEC; FreePack: Boolean);
var Item: TPackFileEC; Count, i: Integer;
begin
  for i := Low(PackByIndex) to High(PackByIndex) do PackByIndex[i] := nil;
  if Pack.PrevPack <> nil then Pack.PrevPack.NextPack := Pack.NextPack;
  if Pack.NextPack <> nil then Pack.NextPack.PrevPack := Pack.PrevPack;
  if FirstPack = Pack then FirstPack := Pack.NextPack;
  if LastPack = Pack then LastPack := Pack.PrevPack;
  if FreePack then Pack.Free;
  Item := FirstPack;
  Count := 0;
  while Item <> nil do
  begin
    Item.CollectionIndex := Count;
    PackByIndex[Count] := Item;
    Inc(Count);
    Item := Item.NextPack;
  end;
end;
{ @end $7B68F8 }

{ @routine $7B6968 TPackCollectionEC_OpenAllPackages }
function TPackCollectionEC.OpenAllPackages: Boolean;
var Pack: TPackFileEC;
begin
  Result := False;
  if UseFastNameIndex then
  begin
    if NameToPackIndexHash <> nil then NameToPackIndexHash.Free;
    NameToPackIndexHash := THashEC.Create;
    NameToPackIndexHash.InitializeEmptyTable(Length(NameToPackIndexHash.Slots));
  end;
  Pack := FirstPack;
  while Pack <> nil do
  begin
    if not Pack.Open then Break;
    Pack := Pack.NextPack;
  end;
  if Pack <> nil then
  begin
    Pack := Pack.PrevPack;
    while Pack <> nil do
    begin
      Pack.Close;
      Pack := Pack.PrevPack;
    end;
    Exit;
  end;
  Result := True;
end;
{ @end $7B6968 }

{ @routine $7B69E0 TPackCollectionEC_CloseAllPackages }
function TPackCollectionEC.CloseAllPackages: Boolean;
var Pack: TPackFileEC;
begin
  Pack := FirstPack;
  while Pack <> nil do
  begin
    Pack.Close;
    Pack := Pack.NextPack;
  end;
  if NameToPackIndexHash <> nil then
  begin
    NameToPackIndexHash.Free;
    NameToPackIndexHash := nil;
  end;
  Result := True;
end;
{ @end $7B69E0 }

{ @routine $7B6A10 TPackCollectionEC_GetPackByIndex }
function TPackCollectionEC.GetPackByIndex(PackIndex: Integer): TPackFileEC;
var Pack: TPackFileEC;
begin
  Pack := FirstPack;
  while Pack <> nil do
  begin
    if PackIndex = 0 then Break;
    Pack := Pack.NextPack;
    Dec(PackIndex);
  end;
  Result := Pack;
end;
{ @end $7B6A10 }

{ @routine $7B6A24 TPackCollectionEC_OpenEntryByPathAcrossPackages }
function TPackCollectionEC.OpenEntryByPathAcrossPackages(EntryPath: AnsiString; DesiredAccess: Cardinal; FirstPackageOnly: Boolean): Integer;
var Pack: TPackFileEC; Slot, Index, HashSlot, MappedIndex: Integer;
begin
  Result := -1;
  Index := 0;
  Slot := -1;
  if UseFastNameIndex and not FirstPackageOnly then
  begin
    HashSlot := NameToPackIndexHash.FindOrInsertKeySlot(EntryPath);
    if HashSlot <> -1 then
    begin
      MappedIndex := NameToPackIndexHash.GetSlotMappedValue(HashSlot);
      if MappedIndex = -1 then
      begin
        Pack := FirstPack;
        while Pack <> nil do
        begin
          Slot := Pack.OpenEntryByPath(EntryPath, DesiredAccess);
          if Slot <> -1 then Break;
          Pack := Pack.NextPack;
        end;
        if Slot = -1 then Exit;
        MappedIndex := Pack.CollectionIndex;
        NameToPackIndexHash.SetSlotMappedValue(HashSlot, MappedIndex);
      end
      else
      begin
        Pack := PackByIndex[MappedIndex];
        Slot := Pack.OpenEntryByPath(EntryPath, DesiredAccess);
        if Slot = -1 then NameToPackIndexHash.NoteStaleMappedValue;
      end;
      if Slot <> -1 then
      begin
        Result := MappedIndex * PackOpenSlotCount + Slot;
        Exit;
      end;
    end;
  end;
  Pack := FirstPack;
  while Pack <> nil do
  begin
    Slot := Pack.OpenEntryByPath(EntryPath, DesiredAccess);
    if Slot <> -1 then Break;
    if FirstPackageOnly then Exit;
    Pack := Pack.NextPack;
    Inc(Index);
  end;
  if Slot <> -1 then Result := Index * PackOpenSlotCount + Slot;
end;
{ @end $7B6A24 }

{ @routine $7B6B8C TPackCollectionEC_CreateLooseFile }
function TPackCollectionEC.CreateLooseFile(FilePath: WideString): Integer;
var Slot: Integer;
begin
  Result := -1;
  if FirstPack = nil then Exit;
  Slot := FirstPack.CreateLooseFile(FilePath);
  if Slot <> -1 then Result := Slot;
end;
{ @end $7B6B8C }

{ @routine $7B6BEC TPackCollectionEC_CloseEntryHandle }
function TPackCollectionEC.CloseEntryHandle(Handle: Integer): Boolean;
var Pack: TPackFileEC; Index: Integer;
begin
  Result := False;
  Index := Handle shr PackOpenSlotShift;
  Pack := GetPackByIndex(Index);
  if Pack <> nil then Result := Pack.CloseEntrySlot(Handle - Index * PackOpenSlotCount);
end;
{ @end $7B6BEC }

{ @routine $7B6C1C TPackCollectionEC_ReadEntryHandle }
function TPackCollectionEC.ReadEntryHandle(Handle: Integer; var Buffer; ByteCount: Cardinal): Boolean;
var Pack: TPackFileEC; Index: Integer;
begin
  Result := False;
  Index := Handle shr PackOpenSlotShift;
  Pack := GetPackByIndex(Index);
  if Pack <> nil then Result := Pack.ReadEntrySlot(Handle - Index * PackOpenSlotCount, @Buffer, ByteCount);
end;
{ @end $7B6C1C }

{ @routine $7B6C60 TPackCollectionEC_WriteEntryHandle }
function TPackCollectionEC.WriteEntryHandle(Handle: Integer; var Buffer; ByteCount: Cardinal): Boolean;
var Pack: TPackFileEC; Index: Integer;
begin
  Result := False;
  Index := Handle shr PackOpenSlotShift;
  Pack := GetPackByIndex(Index);
  if Pack <> nil then Result := Pack.WriteEntrySlot(Handle - Index * PackOpenSlotCount, @Buffer, ByteCount);
end;
{ @end $7B6C60 }

{ @routine $7B6CA4 TPackCollectionEC_SeekEntryHandle }
function TPackCollectionEC.SeekEntryHandle(Handle: Integer; Offset: Cardinal; Origin: Integer): Boolean;
var Pack: TPackFileEC; Index: Integer;
begin
  Result := False;
  Index := Handle shr PackOpenSlotShift;
  Pack := GetPackByIndex(Index);
  if Pack <> nil then Result := Pack.SeekEntrySlot(Handle - Index * PackOpenSlotCount, Offset, Origin);
end;
{ @end $7B6CA4 }

{ @routine $7B6CE8 TPackCollectionEC_GetEntryHandlePosition }
function TPackCollectionEC.GetEntryHandlePosition(Handle: Integer): Cardinal;
var Pack: TPackFileEC; Index: Integer;
begin
  Result := $FFFFFFFF;
  Index := Handle shr PackOpenSlotShift;
  Pack := GetPackByIndex(Index);
  if Pack <> nil then Result := Pack.GetEntrySlotPosition(Handle - Index * PackOpenSlotCount);
end;
{ @end $7B6CE8 }

{ @routine $7B6D18 TPackCollectionEC_GetEntryHandleSize }
function TPackCollectionEC.GetEntryHandleSize(Handle: Integer): Cardinal;
var Pack: TPackFileEC; Index: Integer;
begin
  Result := $FFFFFFFF;
  Index := Handle shr PackOpenSlotShift;
  Pack := GetPackByIndex(Index);
  if Pack <> nil then Result := Pack.GetEntrySlotSize(Handle - Index * PackOpenSlotCount);
end;
{ @end $7B6D18 }

{ @routine $7B6D48 MatchLookupKeySuffix }
function MatchLookupKeySuffix(var Key: AnsiString; SuffixBytes: PAnsiChar; SuffixLength: Integer): Boolean;
var i, j, First, KeyLength: Integer;
begin
  KeyLength := Length(Key);
  if KeyLength > 32 then First := KeyLength - 31 else First := 1;
  j := 0;
  Result := True;
  for i := First to KeyLength do
  begin
    if Key[i] <> SuffixBytes[j] then begin Result := False; Break end;
    Inc(j);
  end;
end;
{ @end $7B6D48 }

{ @routine $7B6DA0 CopyLookupKeySuffix }
procedure CopyLookupKeySuffix(DestSuffixBytes: PAnsiChar; SuffixLength: Integer; var Key: AnsiString);
var i, j, First, KeyLength: Integer;
begin
  KeyLength := Length(Key);
  if KeyLength > 32 then First := KeyLength - 31 else First := 1;
  j := 0;
  for i := First to KeyLength do
  begin
    DestSuffixBytes[j] := Key[i];
    Inc(j);
  end;
end;
{ @end $7B6DA0 }

{ @routine $7B6DE4 THashEC_Create }
constructor THashEC.Create;
begin
  InitializeEmptyTable(Length(Slots));
end;
{ @end $7B6DE4 }

{ @routine $7B6E1C THashEC_Destroy }
destructor THashEC.Destroy;
begin
  ReleaseTable;
end;
{ @end $7B6E1C }

{ @routine $7B6E3C THashEC_ComputeLookupBucketAndFullHash }
function THashEC.ComputeLookupBucketAndFullHash(var Key: AnsiString; out FullHash: Cardinal): Integer;
var Hash: Cardinal; i, First, KeyLength: Integer;
begin
  KeyLength := Length(Key);
  if KeyLength > 32 then First := KeyLength - 31 else First := 1;
  Hash := 0;
  for i := First to KeyLength do Hash := Ord(Key[i]) + Hash * 2;
  FullHash := Hash;
  Result := Hash and High(Slots);
end;
{ @end $7B6E3C }

{ @routine $7B6E88 THashEC_FindOrInsertKeySlot }
function THashEC.FindOrInsertKeySlot(Key: AnsiString): Integer;
var Bucket, Hash, i: Cardinal; Found: Integer; Temp: THashSlotEC;
begin
  Bucket := ComputeLookupBucketAndFullHash(Key, Hash);
  Found := -1;
  for i := Bucket to Bucket + 5 do
  begin
    if Slots[i].MappedValue <> -1 then
    begin
      if (Slots[i].FullHash = Hash) and MatchLookupKeySuffix(Key, @Slots[i].KeySuffix, 32) then
      begin
        Found := i;
        Inc(Slots[i].HitCount);
        Inc(OperationCount);
        Inc(HitCount);
        Inc(HitCountCopy);
        MaybeResetStatistics;
        if (i > Bucket) and (i < Cardinal(Length(Slots))) then
          if Slots[i].HitCount > Slots[i - 1].HitCount then
          begin
            Temp := Slots[i];
            Slots[i] := Slots[i - 1];
            Slots[i - 1] := Temp;
          end;
        Break;
      end;
    end
    else
    begin
      Slots[i].FullHash := Hash;
      Slots[i].HitCount := 1;
      Slots[i].Unknown0C := 1;
      CopyLookupKeySuffix(@Slots[i].KeySuffix, 32, Key);
      Found := i;
      Inc(OperationCount);
      Inc(MissCount);
      MaybeResetStatistics;
      Break;
    end;
    if i > High(Slots) then Break;
  end;
  if Found = -1 then
  begin
    Inc(OperationCount);
    Inc(MissCount);
    MaybeResetStatistics;
  end;
  Result := Found;
end;
{ @end $7B6E88 }

{ @routine $7B7004 THashEC_SetSlotMappedValue }
procedure THashEC.SetSlotMappedValue(SlotIndex, Value: Integer);
begin
  Slots[SlotIndex].MappedValue := Value;
end;
{ @end $7B7004 }

{ @routine $7B700C THashEC_InitializeEmptyTable }
function THashEC.InitializeEmptyTable(BucketCount: Integer): Boolean;
var i: Integer;
begin
  OperationCount := 0;
  HitCount := 0;
  HitCountCopy := 0;
  StaleValueCount := 0;
  MissCount := 0;
  for i := Low(Slots) to High(Slots) do Slots[i].MappedValue := -1;
  Result := True;
end;
{ @end $7B700C }

{ @routine $7B7040 THashEC_ReleaseTable }
function THashEC.ReleaseTable: Boolean;
begin
  Result := True;
end;
{ @end $7B7040 }

{ @routine $7B7044 THashEC_GetSlotMappedValue }
function THashEC.GetSlotMappedValue(SlotIndex: Integer): Integer;
begin
  Result := Slots[SlotIndex].MappedValue;
end;
{ @end $7B7044 }

{ @routine $7B704C THashEC_MaybeResetStatistics }
procedure THashEC.MaybeResetStatistics;
begin
  if (OperationCount mod 100 = 0) and (OperationCount <> 0) then
  begin
    OperationCount := 0;
    HitCount := 0;
    HitCountCopy := 0;
    StaleValueCount := 0;
    MissCount := 0;
  end;
end;
{ @end $7B704C }

{ @routine $7B7084 THashEC_NoteStaleMappedValue }
procedure THashEC.NoteStaleMappedValue;
begin
  Inc(StaleValueCount);
end;
{ @end $7B7084 }

end.
