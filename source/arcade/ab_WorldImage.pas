unit ab_WorldImage;
// Grouped by native diagnostic prefix; original source-unit boundaries remain unresolved.

interface

uses EC_Struct, GI_Image;

const
  // ab_WorldImage_Update ($653CA4) applies these only when Dirty is set.
  // Other values, and ordinary front/back switches, preserve the current frame.
  animation_restart = 0;
  animation_random_start = 1;

type
  PabWorldImage = ^TabWorldImage;
  TabWorldImage = record // @size $40
    Prev: PabWorldImage; // @offset $00
    Next: PabWorldImage; // @offset $04
    Position: TVector3D; // @offset $08
    Image: TImageGI; // @offset $20
    FrontImagePath: WideString; // @offset $24
    BackImagePath: WideString; // @offset $28
    FrontDepth: Single; // @offset $2C
    BackDepth: Single; // @offset $30
    Dirty: Boolean; // @offset $34
    FrameMode: Integer; // @offset $38  afm* behavior when refreshed; stored as an Integer.
    LoopAnimation: Boolean; // @offset $3C
    Finished: Boolean; // @offset $3D
    StopAnimation: Boolean; // @offset $3E
  end;

var
  WorldImageHeap: Cardinal = 0; // @addr $80F76C
  FirstWorldImage: PabWorldImage = nil; // @addr $80F770
  LastWorldImage: PabWorldImage = nil; // @addr $80F774
procedure ab_WorldImage_Clear; // @addr $653A18
function ab_WorldImage_Add: PabWorldImage; // @addr $653A4C @note "Allocates and links a node owned by the world list."
procedure ab_WorldImage_Delete(Entry: PabWorldImage); // @addr $653AF4
function ab_WorldImage_Create(Position: TVector3D; const FrontPath: WideString; const BackPath: WideString; StopAnimation: Boolean): PabWorldImage; // @addr $653B68
procedure ab_WorldImage_Set(Entry: PabWorldImage; Position: TVector3D; const FrontPath: WideString; const BackPath: WideString); // @addr $653BE8
procedure ab_WorldImage_SetPosition(Entry: PabWorldImage; Position: TVector3D); // @addr $653C58
procedure ab_WorldImage_SetDepth(Entry: PabWorldImage; FrontDepth: Single; BackDepth: Single); // @addr $653C7C
procedure ab_WorldImage_SetFrameMode(Entry: PabWorldImage; Value: Integer); // @addr $653C94
procedure ab_WorldImage_SetLooping(Entry: PabWorldImage; Value: Boolean); // @addr $653C98
procedure ab_WorldImage_Update; // @addr $653CA4

implementation

uses Windows, Classes, SysUtils, EC_Mem, GI_Tail, ab_Global, Globals, aMyFunction;

{ @routine $653A18 ab_WorldImage_Clear }
procedure ab_WorldImage_Clear;
begin
  while FirstWorldImage <> nil do ab_WorldImage_Delete(LastWorldImage);
  if WorldImageHeap <> 0 then
  begin
    HeapDestroy(WorldImageHeap);
    WorldImageHeap := 0;
  end;
end;
{ @end $653A18 }

{ @routine $653A4C ab_WorldImage_Add }
function ab_WorldImage_Add: PabWorldImage;
var
  Entry: PabWorldImage;
begin
  if WorldImageHeap = 0 then
  begin
    WorldImageHeap := HeapCreate(1, $8000, 0);
    if WorldImageHeap = 0 then raise Exception.Create('ab_WorldImage_Add.HeapCreate');
  end;
  Entry := AllocClearFromHeapEC(WorldImageHeap, SizeOf(TabWorldImage));
  if LastWorldImage <> nil then LastWorldImage.Next := Entry;
  Entry.Prev := LastWorldImage;
  Entry.Next := nil;
  LastWorldImage := Entry;
  if FirstWorldImage = nil then FirstWorldImage := Entry;
  Result := Entry;
end;
{ @end $653A4C }

{ @routine $653AF4 ab_WorldImage_Delete }
procedure ab_WorldImage_Delete(Entry: PabWorldImage);
begin
  if Entry.Prev <> nil then Entry.Prev.Next := Entry.Next;
  if Entry.Next <> nil then Entry.Next.Prev := Entry.Prev;
  if LastWorldImage = Entry then LastWorldImage := Entry.Prev;
  if FirstWorldImage = Entry then FirstWorldImage := Entry.Next;
  if Entry.Image <> nil then
  begin
    Entry.Image.Free;
    Entry.Image := nil;
  end;
  Entry.FrontImagePath := '';
  Entry.BackImagePath := '';
  if WorldImageHeap <> 0 then FreeFromHeapEC(WorldImageHeap, Entry);
end;
{ @end $653AF4 }

{ @routine $653B68 ab_WorldImage_Create }
function ab_WorldImage_Create(Position: TVector3D; const FrontPath, BackPath: WideString; StopAnimation: Boolean): PabWorldImage;
var
  Entry: PabWorldImage;
begin
  Entry := ab_WorldImage_Add;
  Entry.Position := Position;
  Entry.FrontImagePath := FrontPath;
  Entry.BackImagePath := BackPath;
  Entry.Dirty := True;
  Entry.LoopAnimation := True;
  Entry.Finished := False;
  Entry.FrontDepth := WorldImageFrontDepth;
  Entry.BackDepth := WorldImageBackDepth;
  Entry.FrameMode := animation_restart;
  Entry.StopAnimation := StopAnimation;
  Result := Entry;
end;
{ @end $653B68 }

{ @routine $653BE8 ab_WorldImage_Set }
procedure ab_WorldImage_Set(Entry: PabWorldImage; Position: TVector3D; const FrontPath, BackPath: WideString);
begin
  Entry.Position := Position;
  Entry.FrontImagePath := FrontPath;
  Entry.BackImagePath := BackPath;
  Entry.LoopAnimation := True;
  Entry.Finished := False;
  Entry.FrontDepth := WorldImageFrontDepth;
  Entry.BackDepth := WorldImageBackDepth;
  Entry.FrameMode := animation_restart;
  Entry.Dirty := True;
end;
{ @end $653BE8 }

{ @routine $653C58 ab_WorldImage_SetPosition }
procedure ab_WorldImage_SetPosition(Entry: PabWorldImage; Position: TVector3D);
begin
  Entry.Position := Position;
end;
{ @end $653C58 }

{ @routine $653C7C ab_WorldImage_SetDepth }
procedure ab_WorldImage_SetDepth(Entry: PabWorldImage; FrontDepth, BackDepth: Single);
begin
  Entry.FrontDepth := FrontDepth;
  Entry.BackDepth := BackDepth;
  Entry.Dirty := True;
end;
{ @end $653C7C }

{ @routine $653C94 ab_WorldImage_SetFrameMode }
procedure ab_WorldImage_SetFrameMode(Entry: PabWorldImage; Value: Integer);
begin
  Entry.FrameMode := Value;
end;
{ @end $653C94 }

{ @routine $653C98 ab_WorldImage_SetLooping }
procedure ab_WorldImage_SetLooping(Entry: PabWorldImage; Value: Boolean);
begin
  Entry.LoopAnimation := Value;
  Entry.Dirty := True;
  Entry.StopAnimation := False;
end;
{ @end $653C98 }

{ @routine $653CA4 ab_WorldImage_Update }
procedure ab_WorldImage_Update;
var
  Entry: PabWorldImage;
  Frame: Integer;
  Position, Center: TVector3D;
begin
  Center := MakeVector3D(0, 0, 0);
  Center := ProjectPointByMatrix(SphereProjectionMatrix, Center);
  Entry := FirstWorldImage;
  while Entry <> nil do
  begin
    if Entry.Finished then
    begin
      if Entry.Image <> nil then Entry.Image.IsActive := False;
      Entry := Entry.Next;
      Continue;
    end;
    Position := ProjectPointByMatrix(SphereProjectionMatrix, Entry.Position);
    if Entry.Image = nil then Entry.Image := TImageGI.Create(ArcadeBattleScreen.WorldPanel);
    Frame := 0;
    if Entry.Image.GaiImageControl <> nil then Frame := Entry.Image.GaiImageControl.SequenceFrame;
    if not IsDepthBeforeSphereHorizon(Position.Z) then
    begin
      if (Entry.Image.Depth <> Entry.BackDepth) or Entry.Dirty then
      begin
        Entry.Image.IsActive := Entry.BackImagePath <> '';
        if Entry.Image.Active then
        begin
          Entry.Image.ImageSourcePath := Entry.BackImagePath;
          Entry.Image.ObjectSize := Entry.Image.GetContentSize;
          Entry.Image.Sme := HalfPoint(Entry.Image.ClientSize);
          if (Entry.Image.GaiImageControl <> nil) and not Entry.StopAnimation then
          begin
            Entry.Image.GaiImageControl.UserValue := Integer(Entry);
            if not Entry.LoopAnimation then Entry.Image.GaiImageControl.CycleCompleteCallback := ArcadeBattleScreen.WorldImageCycleComplete
            else Entry.Image.GaiImageControl.CycleCompleteCallback := nil;
            if (Entry.FrameMode = animation_restart) and Entry.Dirty then Entry.Image.GaiImageControl.SetSequenceFrame(0)
            else if (Entry.FrameMode = animation_random_start) and Entry.Dirty then
              Entry.Image.GaiImageControl.SetSequenceFrame(RandomIntRange(0, Entry.Image.GaiImageControl.SequenceFrameCount - 1))
            else Entry.Image.GaiImageControl.SetSequenceFrame(Frame);
            Entry.Image.RestartPlayback;
          end
          else Entry.Image.StopPlayback;
        end;
        Entry.Image.SetDepth(Entry.BackDepth);
      end;
    end
    else
    begin
      if (Entry.Image.Depth <> Entry.FrontDepth) or Entry.Dirty then
      begin
        Entry.Image.IsActive := Entry.FrontImagePath <> '';
        if Entry.Image.Active then
        begin
          Entry.Image.ImageSourcePath := Entry.FrontImagePath;
          Entry.Image.ObjectSize := Entry.Image.GetContentSize;
          Entry.Image.Sme := HalfPoint(Entry.Image.ClientSize);
          if (Entry.Image.GaiImageControl <> nil) and not Entry.StopAnimation then
          begin
            Entry.Image.GaiImageControl.UserValue := Integer(Entry);
            if not Entry.LoopAnimation then Entry.Image.GaiImageControl.CycleCompleteCallback := ArcadeBattleScreen.WorldImageCycleComplete
            else Entry.Image.GaiImageControl.CycleCompleteCallback := nil;
            if (Entry.FrameMode = animation_restart) and Entry.Dirty then Entry.Image.GaiImageControl.SetSequenceFrame(0)
            else if (Entry.FrameMode = animation_random_start) and Entry.Dirty then
              Entry.Image.GaiImageControl.SetSequenceFrame(RandomIntRange(0, Entry.Image.GaiImageControl.SequenceFrameCount - 1))
            else Entry.Image.GaiImageControl.SetSequenceFrame(Frame);
            Entry.Image.RestartPlayback;
          end
          else Entry.Image.StopPlayback;
        end;
        Entry.Image.SetDepth(Entry.FrontDepth);
      end;
    end;
    Entry.Dirty := False;
    Entry.Image.Pos := Classes.Point(Round(Position.X), Round(Position.Y));
    Entry := Entry.Next;
  end;
end;
{ @end $653CA4 }

end.
