unit EC_File;

interface

uses EC_Struct;

type
  TFileEC = class(TObjectEx) // @size 0x10
    // Package index * 16 + open-entry slot; -1 while closed.
  public
    Handle: Integer; // @offset 0x04
    OpenDepth: Integer; // @offset 0x08
    FileName: WideString; // @offset 0x0C

    constructor Create; // @addr 0x007B712C
    destructor Destroy; override; // @addr 0x007B7168
    procedure Reset; // @addr 0x007B7194 @note "Closes even when OpenDepth is nonzero."
    procedure SetFileName(NewFileName: WideString); // @addr 0x007B71DC @note "Closes the current entry regardless of OpenDepth."
    // Nested acquisitions reuse the existing handle and access mode.
    // Opening converts FileName to ANSI for the package collection.
    procedure AcquireReadWriteHandle; // @addr 0x007B7230
    procedure AcquireReadHandle(FirstPackageOnly: Boolean); // @addr 0x007B7328
    function TryAcquireReadHandle(FirstPackageOnly: Boolean): Boolean; // @addr 0x007B7424 @note "False when the package lookup cannot open the file. A successful call acquires one handle reference, including when already open."
    procedure CreateNew; // @addr 0x007B74B4 @note "Truncates an existing file; ignores prior OpenDepth and leaves it at one."
    procedure ReleaseHandle; // @addr 0x007B75B4 @note "FileName is retained after closing."
    function GetSize: Cardinal; // @addr 0x007B75FC @note "If closed, opens for read/write and releases that acquisition on success."
    function GetFileName: WideString; // @addr $7B76EC
    function SetPointer(Offset: Cardinal; Origin: Integer): Cardinal; // @addr 0x007B7700 @note "Requires an open entry. Origin 0 is absolute, 1 adds Offset to the current position, 2 subtracts Offset from the size; returns the new position."
    function GetPointer: Cardinal; // @addr 0x007B7814 @note "Returns 0xFFFFFFFF when no entry is open."
    procedure ReadBuffer(Dest: Pointer; ByteCount: Cardinal); // @addr 0x007B7844 @note "Requires an open entry; raises on backend read failure, including short uncompressed reads."
    procedure WriteBuffer(Source: Pointer; ByteCount: Cardinal); // @addr 0x007B79CC @note "Requires an open writable uncompressed entry; raises on backend failure or a short write. Zero count does nothing."
    function ReadWideString: WideString; // @addr 0x007B7B04 @note "Consumes UTF-16 code units through the terminating NUL; requires an open entry."
  end;

implementation

uses EC_HsFile, SyncObjs, SysUtils, Windows;

{ @routine $7B712C TFileEC_Create }
constructor TFileEC.Create;
begin
  inherited Create;
  Handle := -1;
end;
{ @end $7B712C }

{ @routine $7B7168 TFileEC_Destroy }
destructor TFileEC.Destroy;
begin
  Reset;
  inherited Destroy;
end;
{ @end $7B7168 }

{ @routine $7B7194 TFileEC_Reset }
procedure TFileEC.Reset;
begin
  if Handle <> -1 then
  begin
    PackageFileLock.Enter;
    PackageCollection.CloseEntryHandle(Handle);
    PackageFileLock.Leave;
  end;
  OpenDepth := 0;
  Handle := -1;
  FileName := '';
end;
{ @end $7B7194 }

{ @routine $7B71DC TFileEC_SetFileName }
procedure TFileEC.SetFileName(NewFileName: WideString);
begin
  Reset;
  FileName := NewFileName;
end;
{ @end $7B71DC }

{ @routine $7B7230 TFileEC_AcquireReadWriteHandle }
procedure TFileEC.AcquireReadWriteHandle;
begin
  if OpenDepth = 0 then
  begin
    PackageFileLock.Enter;
    Handle := PackageCollection.OpenEntryByPathAcrossPackages(AnsiString(FileName), GENERIC_READ or GENERIC_WRITE, False);
    PackageFileLock.Leave;
    if Handle = -1 then raise Exception.Create('TFileEC.Open. FileName=' + FileName);
  end;
  Inc(OpenDepth);
end;
{ @end $7B7230 }

{ @routine $7B7328 TFileEC_AcquireReadHandle }
procedure TFileEC.AcquireReadHandle(FirstPackageOnly: Boolean);
begin
  if OpenDepth = 0 then
  begin
    PackageFileLock.Enter;
    Handle := PackageCollection.OpenEntryByPathAcrossPackages(AnsiString(FileName), GENERIC_READ, FirstPackageOnly);
    PackageFileLock.Leave;
    if Handle = -1 then raise Exception.Create('TFileEC.Open. FileName=' + FileName);
  end;
  Inc(OpenDepth);
end;
{ @end $7B7328 }

{ @routine $7B7424 TFileEC_TryAcquireReadHandle }
function TFileEC.TryAcquireReadHandle(FirstPackageOnly: Boolean): Boolean;
begin
  if OpenDepth = 0 then
  begin
    PackageFileLock.Enter;
    Handle := PackageCollection.OpenEntryByPathAcrossPackages(AnsiString(FileName), GENERIC_READ, FirstPackageOnly);
    PackageFileLock.Leave;
    if Handle = -1 then begin Result := False; Exit end;
  end;
  Inc(OpenDepth);
  Result := True;
end;
{ @end $7B7424 }

{ @routine $7B74B4 TFileEC_CreateNew }
procedure TFileEC.CreateNew;
begin
  OpenDepth := 1;
  ReleaseHandle;
  PackageFileLock.Enter;
  Handle := PackageCollection.CreateLooseFile(FileName);
  PackageFileLock.Leave;
  if Handle = -1 then
  begin
    Handle := -1;
    raise Exception.Create('TFileEC.CreateNew. FileName=' + FileName);
  end;
  OpenDepth := 1;
end;
{ @end $7B74B4 }

{ @routine $7B75B4 TFileEC_ReleaseHandle }
procedure TFileEC.ReleaseHandle;
begin
  Dec(OpenDepth);
  if OpenDepth > 0 then Exit;
  if Handle <> -1 then
  begin
    PackageFileLock.Enter;
    PackageCollection.CloseEntryHandle(Handle);
    PackageFileLock.Leave;
  end;
  Handle := -1;
  OpenDepth := 0;
end;
{ @end $7B75B4 }

{ @routine $7B75FC TFileEC_GetSize }
function TFileEC.GetSize: Cardinal;
var Size: Cardinal;
begin
  AcquireReadWriteHandle;
  PackageFileLock.Enter;
  Size := PackageCollection.GetEntryHandleSize(Handle);
  PackageFileLock.Leave;
  if Size = $FFFFFFFF then raise Exception.Create('TFileEC.GetSize. FileName=' + FileName);
  ReleaseHandle;
  Result := Size;
end;
{ @end $7B75FC }

{ @routine $7B76EC TFileEC_GetFileName }
function TFileEC.GetFileName: WideString;
begin
  Result := FileName;
end;
{ @end $7B76EC }

{ @routine $7B7700 TFileEC_SetPointer }
function TFileEC.SetPointer(Offset: Cardinal; Origin: Integer): Cardinal;
var Success: Boolean;
begin
  PackageFileLock.Enter;
  Success := PackageCollection.SeekEntryHandle(Handle, Offset, Origin);
  PackageFileLock.Leave;
  if not Success then raise Exception.Create('TFileEC.SetPointer. FileName=' + FileName);
  PackageFileLock.Enter;
  Result := PackageCollection.GetEntryHandlePosition(Handle);
  PackageFileLock.Leave;
end;
{ @end $7B7700 }

{ @routine $7B7814 TFileEC_GetPointer }
function TFileEC.GetPointer: Cardinal;
begin
  PackageFileLock.Enter;
  Result := PackageCollection.GetEntryHandlePosition(Handle);
  PackageFileLock.Leave;
end;
{ @end $7B7814 }

{ @routine $7B7844 TFileEC_ReadBuffer }
procedure TFileEC.ReadBuffer(Dest: Pointer; ByteCount: Cardinal);
var Success: Boolean;
begin
  PackageFileLock.Enter;
  Success := PackageCollection.ReadEntryHandle(Handle, Dest^, ByteCount);
  PackageFileLock.Leave;
  if not Success then raise Exception.Create('TFileEC.Read. FileName=' + FileName +
    ' kolbyte=' + SysUtils.IntToStr(ByteCount) + ' GetLastError=' + SysUtils.IntToStr(Windows.GetLastError));
end;
{ @end $7B7844 }

{ @routine $7B79CC TFileEC_WriteBuffer }
procedure TFileEC.WriteBuffer(Source: Pointer; ByteCount: Cardinal);
var Success: Boolean;
begin
  if ByteCount <= 0 then Exit;
  PackageFileLock.Enter;
  Success := PackageCollection.WriteEntryHandle(Handle, Source^, ByteCount);
  PackageFileLock.Leave;
  if not Success then raise Exception.Create('TFileEC.Write. FileName=' + FileName + ' kolbyte=' + SysUtils.IntToStr(ByteCount));
end;
{ @end $7B79CC }

{ @routine $7B7B04 TFileEC_ReadWideString }
function TFileEC.ReadWideString: WideString;
var Ch: WideChar;
begin
  Result := '';
  while True do
  begin
    ReadBuffer(@Ch, SizeOf(Ch));
    if Ch = #0 then Break;
    Result := Result + Ch;
  end;
end;
{ @end $7B7B04 }

end.
