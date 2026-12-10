unit fCustom;

interface

uses GI_MessageLoop, EC_BlockPar;

type
  TfCustomLoop = class(TMessageLoopGI) // @size $D8
  public
    ReservedBeforeText: WideString; // @offset $D0 Managed string; purpose unresolved.
    ReservedAfterText: WideString; // @offset $D4
    procedure ProcessCallbackTimers; override; // @addr $5F5F10
    procedure InitializeLayout; override; // @addr $5F5F08
    procedure ExecuteUiCode(Block: TBlockParEC; Key: Cardinal); override; // @addr $5F5F38
  end;

var
  CurrentCustomDialog: TMessageLoopGI = nil; // @addr $80F6D0 Borrowed while ShowCustomDialog is active; nested custom dialogs restore the previous value.
function ShowCustomDialog(Parent: TMessageLoopGI; const ScreenName: WideString): Integer; // @addr $5F5FA4 @note "Loads the named layout and executes its opening/closing script text. Restores the previous active custom dialog on return."

implementation

uses ThreadCalc, aCalc, GR_Main, Globals, GlobalsV, GI_GraphBuf, aGalaxy, aGalaxyStruct, aScript;

{ @routine $5F5F08 TfCustomLoop_InitializeLayout }
procedure TfCustomLoop.InitializeLayout;
begin
  inherited;
end;
{ @end $5F5F08 }

{ @routine $5F5F10 TfCustomLoop_ProcessCallbackTimers }
procedure TfCustomLoop.ProcessCallbackTimers;
begin
  inherited;
  if ParentLoop.ExitCode <> 0 then
    if ExitCode = 0 then RequestClose(255);
end;
{ @end $5F5F10 }

{ @routine $5F5F38 TfCustomLoop_ExecuteUiCode }
procedure TfCustomLoop.ExecuteUiCode(Block: TBlockParEC; Key: Cardinal);
begin
  if not ExitScreenLoop and (TurnCalculationPhase in [turn_idle,turn_galaxy_finished,turn_player_star_finished,turn_player_star_prepared]) then
  begin
    if Galaxy <> nil then Galaxy.CheckIntegrityChecksum(30011);
    ExecuteGameplayUiCode(Block,Key);
    if Galaxy <> nil then Galaxy.PrimeIntegrityChecksum(40011);
  end;
end;
{ @end $5F5F38 }

{ @routine $5F5FA4 ShowCustomDialog }
function ShowCustomDialog(Parent: TMessageLoopGI; const ScreenName: WideString): Integer;
var
  Dialog: TfCustomLoop;
  Previous: TMessageLoopGI;
  Block: TBlockParEC;
  Background: TObjectGI;
  BeforeCode, AfterCode: WideString;
  State: TCursorStateGI;
begin
  Parent.RootUiObject.OnModalSuspend;
  Parent.CaptureCursorState(@State);
  Parent.ShowCursor := False;
  Parent.DrawQueuedUpdateRects;
  CaptureScreenBackground(False,0);
  Dialog := TfCustomLoop.Create;
  Dialog.ParentLoop := Parent;
  Parent.ChildLoop := Dialog;
  Dialog.InitializeFromConfig(UiStyleConfig,ScreenName,True);
  Block := UiStyleConfig.GetBlock(ScreenName).FindBlock('CodeBeforeRun');
  if Block <> nil then BeforeCode := Block.ConcatenateValues else BeforeCode := '';
  Block := UiStyleConfig.GetBlock(ScreenName).FindBlock('CodeAfterRun');
  if Block <> nil then AfterCode := Block.ConcatenateValues else AfterCode := '';
  Dialog.InitializeLayout;
  Previous := CurrentCustomDialog;
  try
    CurrentCustomDialog := Dialog;
    ExecuteScriptText(BeforeCode,nil);
    Background := Dialog.FindControlByPath('BGBuf');
    if Background <> nil then
    begin
      CaptureScreenBackground(True,0);
      (Background as TGraphBufGI).BindExternalGraphBuf(AuxRenderBuffer);
    end;
    Result := Dialog.Run;
    ExecuteScriptText(AfterCode,nil);
    Parent.InvalidateViewport;
  finally
    Parent.ChildLoop := nil;
    CurrentCustomDialog := Previous;
    Dialog.Free;
  end;
  Parent.RestoreCursorState(@State);
  Parent.UpdateCursorPosition;
  Parent.RootUiObject.OnModalResume;
end;
{ @end $5F5FA4 }

end.
