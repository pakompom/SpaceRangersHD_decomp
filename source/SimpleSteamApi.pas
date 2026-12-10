unit SimpleSteamApi;

interface

uses WStringUtils;

type
  PAchievementData = ^TAchievementData;
  TAchievementData = record // @size $28 Caller-owned buffers used by both Steam and local achievement queries.
    Name: PStartupWideString; // @offset $00
    Description: PStartupWideString; // @offset $04
    Achieved: Boolean; // @offset $08
    HasProgress: Boolean; // @offset $09
    Reserved0C: Integer; // @offset $0C Native local backend and allocator set zero; meaning unresolved.
    MaxValue: Integer; // @offset $10
    Value: Integer; // @offset $14
    IconPath: PStartupWideString; // @offset $18
    Date: Int64; // @offset $20
  end;
  TSteamAchievementData = procedure(Index: Integer; Data: PAchievementData); cdecl;
  TSteamUserId = function: Int64; cdecl;
  TSteamInit = function (var Language: WideString; var AvailableLanguages: WideString): Boolean; cdecl;
  TSteamCreateAchievements = procedure(Count: Integer); cdecl;
  TSteamInitAchievement = procedure (Index: Integer; const AchievementName: AnsiString; const StatName: AnsiString; MaxValue: Integer); cdecl;
  TSteamSetLeaderboardName = procedure(const Name: AnsiString); cdecl;
  TSteamLeaderboardFound = function: Boolean; cdecl;
  TSteamUploadScore = procedure(Score: Integer); cdecl;
  TSteamLocal = function(AppId: Integer): Boolean; cdecl;
  TSteamRunCallbacks = procedure; cdecl;
  TSteamUnlockAchievement = function(Index: Integer): Boolean; cdecl;
  TSteamIncreaseStat = function (Index: Integer; Amount: Integer): Boolean; cdecl;
  TSteamFree = procedure; cdecl;
  TSteamAchievementsCount = function: Integer; cdecl;

var
  SteamInitialized: Boolean = False; // @addr $80E740
  SteamUserId: TSteamUserId; // @addr $81AD68
  SteamInit: TSteamInit; // @addr $81AD6C
  SteamCreateAchievements: TSteamCreateAchievements; // @addr $81AD70
  SteamInitAchievement: TSteamInitAchievement; // @addr $81AD74
  SteamSetLeaderboardName: TSteamSetLeaderboardName; // @addr $81AD78
  SteamLeaderboardFound: TSteamLeaderboardFound; // @addr $81AD7C
  SteamUploadScore: TSteamUploadScore; // @addr $81AD80
  SteamLocal: TSteamLocal; // @addr $81AD84
  SteamRunCallbacks: TSteamRunCallbacks; // @addr $81AD88 @note "steamCallBacks export loaded from steam_ach.dll; called without arguments by TSteamCallbacksThread."
  SteamResetAchievements: Pointer; // @addr $81AD8C @note "steamResetAchievements export; full signature remains unresolved."
  SteamUnlockAchievement: TSteamUnlockAchievement; // @addr $81AD90
  SteamStat: Pointer; // @addr $81AD94 @note "steamStat export; full signature remains unresolved."
  SteamIncreaseStat: TSteamIncreaseStat; // @addr $81AD98
  SteamFree: TSteamFree; // @addr $81AD9C
  SteamAchievementsOverlay: Pointer; // @addr $81ADA0 @note "steamAchievementsOverlay export; full signature remains unresolved."
  SteamAchievementsCount: TSteamAchievementsCount; // @addr $81ADA4
  SteamAchievementData: TSteamAchievementData; // @addr $81ADA8
  SteamStatus: Pointer; // @addr $81ADAC @note "steamStatus export; full signature remains unresolved."

procedure LoadSteamApi; // @addr $4C74E8 @note "Loads steam_ach.dll and resolves exports without checking individual addresses."
procedure UnloadSteamApi; // @addr $4C78C0 @note "Calls steamFree and releases the module if present; export pointers are left unchanged."
procedure InitializeSteamAchievements; // @addr $4C78F0

implementation

uses Windows, SysUtils, EC_BlockPar, Achievements;

{ @routine $4C74E8 LoadSteamApi }
procedure LoadSteamApi;
var
  Module: HMODULE;
  Error: Integer;
begin
  Module := Windows.LoadLibrary('steam_ach.dll');
  if Module = 0 then
  begin
    Error := GetLastError;
    if Error = ERROR_MOD_NOT_FOUND then
      raise Exception.Create('cant load steam_ach.dll, missing some file')
    else if Error = ERROR_BAD_EXE_FORMAT then
      raise Exception.Create('cant load steam_ach.dll, module versions mismatch')
    else
      raise Exception.Create('cant load steam_ach.dll, lasterror=' + IntToStr(Error));
  end;
  SteamUserId := GetProcAddress(Module, 'steamUserID');
  SteamInit := GetProcAddress(Module, 'steamInit');
  SteamCreateAchievements := GetProcAddress(Module, 'createAchievements');
  SteamInitAchievement := GetProcAddress(Module, 'initAchievement');
  SteamSetLeaderboardName := GetProcAddress(Module, 'steamSetLeaderBoardName');
  SteamLeaderboardFound := GetProcAddress(Module, 'steamLeaderBoardFound');
  SteamUploadScore := GetProcAddress(Module, 'steamUploadScore');
  SteamLocal := GetProcAddress(Module, 'steamLocal');
  SteamRunCallbacks := GetProcAddress(Module, 'steamCallBacks');
  SteamResetAchievements := GetProcAddress(Module, 'steamResetAchievements');
  SteamUnlockAchievement := GetProcAddress(Module, 'steamAchievement');
  SteamStat := GetProcAddress(Module, 'steamStat');
  SteamIncreaseStat := GetProcAddress(Module, 'steamStatIncrease');
  SteamFree := GetProcAddress(Module, 'steamFree');
  SteamAchievementsOverlay := GetProcAddress(Module, 'steamAchievementsOverlay');
  SteamAchievementsCount := GetProcAddress(Module, 'steamAchievementsCount');
  SteamAchievementData := GetProcAddress(Module, 'steamAchievementData');
  SteamStatus := GetProcAddress(Module, 'steamStatus');
end;
{ @end $4C74E8 }

{ @routine $4C78C0 UnloadSteamApi }
procedure UnloadSteamApi;
var Module: HMODULE;
begin
  Module := Windows.GetModuleHandle('steam_ach.dll');
  if Module <> 0 then
  begin
    SteamFree;
    FreeLibrary(Module);
  end;
end;
{ @end $4C78C0 }

{ @routine $4C78F0 InitializeSteamAchievements }
procedure InitializeSteamAchievements;
var
  Index, MaxValue, Number: Integer;
  Block: TBlockParEC;
  AchievementName, StatName: AnsiString;
begin
  SteamCreateAchievements(High(AchievementDefinitionTable));
  for Index := 0 to AchievementDefinitions.BlockCount - 1 do
  begin
    Block := AchievementDefinitions.Blocks[Index];
    AchievementName := AnsiString(AchievementDefinitions.BlockNames[Index]);
    Number := StrToInt(AnsiString(Block.Params['Num']));
    MaxValue := StrToInt(AnsiString(Block.Params['MaxValue']));
    if MaxValue > 0 then StatName := 'STAT_' + AchievementName
    else StatName := 'null';
    AchievementName := 'ACH_' + AchievementName;
    SteamInitAchievement(Number, AchievementName, StatName, MaxValue);
  end;
end;
{ @end $4C78F0 }

end.
