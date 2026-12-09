# Карта игровой логики Space Rangers: release `origin/build-2025-10-13` (`730bdf6`)

## 0. Источник и метод

- **Авторитетный источник:** `origin/build-2025-10-13` = `730bdf6e630ee21e764ed7a89e294ff3ea9c99af`. Все факты ниже получены через `git ls-tree -r --name-only`, `git show`, `git grep` по этой ветке. Рабочая `main` **не** используется как эталон: `git merge-base origin/build-2025-10-13 main` пуст (несвязанные истории), `git diff --stat ... -- source` даёт 314 файлов, ~79.9k вставок / ~79.2k удалений — это другой вариант исходников, а не «предыдущая версия».
- **Метод графа:** все предложения `uses` извлечены по каждому unit'у и разделены на `interface` / `implementation`; system/runtime units (`source/runtime/`, 43 шт.) и `platform/DirectDraw.pas` исключены из игрового графа. Локальные имена резолвились в пути по имени unit'а. Счётчики: 1207 interface-рёбер, 2520 implementation-рёбер, 3703 суммарно (для 284 non-runtime, non-platform узлов; 285-й узел — пустая заглушка `platform/DirectDraw.pas`).
- **Проверка выборочных units:** `Rangers.dpr`, `Globals.pas`, `GlobalsV.pas`, `ui/GI_MessageLoop.pas`, `game/aSaveLoad.pas`, `game/aConst.pas`, `screens/fScore.pas`, `screens/fSaveManager.pas`, `resources/EC_HsFile.pas`, `resources/aPacket.pas`, `graphics/GR_gi.pas`, `resources/EC_CacheFont.pas`, `resources/EC_CacheHSAI.pas`, `resources/EC_CacheSound.pas`, `game/Robot.pas`, `quests/TextQuest.pas`, `script/aScript.pas`, `scene/SE_Space.pas`, `arcade/ab_MainForm.pas`, `audio/GR_Sound.pas` — просмотрены через `git show`. Ни один факт не взят из рабочей `main`.

## 1. Инвентарь и ответственность каталогов

329 файлов: 327 `.pas` + `Rangers.dpr` + `Rangers.res`. 266 075 строк (`find … -print0 | xargs -0 wc -l`; `Rangers.res` бинарный, в счёт не входит). Аннотации: 8455 `@routine`, 293 `@nested`, 0 `@unrecovered`. 12 пустых PACKAGEINFO-заглушек по 9 строк.

| Каталог | Units | Строк | Ответственность | Representative units |
|---|---:|---:|---|---|
| `source/` (root) | 8 + dpr + res | 12 675 | Программа, глобалы, реестр экранов, движок, Steam/достижения, чит-коды | `Rangers.dpr` (`start @$876AB4`), `Globals.pas` (диспетчер экранов), `GlobalsV.pas` (`TGameScreenId`), `GR_Main.pas` (91 external, загрузка конфигов), `Achievements.pas`, `NoSteamAchievemens.pas`, `SimpleSteamApi.pas`, `CheatCode.pas`, `Rangers.pas` |
| `source/core` | 12 | 4 758 | Фундамент: память, строки, структуры, CRC/xor, потоки, пути, утилиты | `CrcUnit.pas`, `EC_Mem.pas`, `EC_Str.pas`, `EC_Struct.pas`, `EC_Thread.pas`, `EC_Ether.pas`, `aMyFunction.pas`, `aPath.pas`, `WStringUtils.pas`, `SE_Garbage.pas` (stub: `PrintGameState.pas`) |
| `source/runtime` | 43 | 6 301 | Восстановленные RTL/VCL/WinAPI-заглушки (не игровая логика) | `Windows.pas`, `System.pas`, `SysUtils.pas`, `Classes.pas`, `Forms.pas`, `Direct3D9.pas`, `DirectSound.pas`, `VFW.pas`, `Registry.pas`, `FGInt.pas`, `jpeg.pas`, `TlHelp32.pas` |
| `source/resources` | 23 | 11 286 | Пакеты, кэш-менеджер и декодеры всех ресурсных форматов, text-block конфиги | `EC_HsFile.pas` (`.pkg`), `aPacket.pas` (коллекция пакетов), `EC_BlockPar.pas`, `EC_Data.pas` (корень кэша), `EC_Cache*.pas` (GI/GAI/HSAI/font/sound/bitmap/...), `aModsInfo.pas`, `ExceptionInfo.pas` |
| `source/graphics` | 29 | 11 983 | D3D9-обвязка, 2D-примитивы, загрузка/отрисовка GI/GAI, XviD | `GR_DX.pas`, `GR_gi.pas` (дисковые заголовки GI/GAI), `EC_OKGF.pas`, `GI_GI.pas`, `GI_GAI.pas`, `GI_GAIFile.pas`, `GI_GraphBuf.pas`, `GI_Image.pas`, `GI_RotateImage*.pas`, `GI_XviD.pas` |
| `source/ui` | 28 | 11 787 | Фреймворк виджетов и главный цикл сообщений | `GI_MessageLoop.pas` (`TMessageLoopGI.Run/RunContinuous`), `GI_Main.pas`, `GI_MessageBox.pas`, `GI_Panel.pas`, `GI_Window.pas`, `GI_Label.pas`, `GI_Grid.pas`, `GI_PlanetButton.pas` (единственный interface-`uses` в `scene`), `PopUp.pas` |
| `source/screens` | 45 | 61 915 | Экраны-формы (`TMessageLoopGI`), игровые UI-сценарии | `fStarMap.pas`, `fShip2.pas`, `fRuinsTalk.pas`, `fTalk.pas`, `fPlanet.pas`, `fSaveManager.pas`, `fGameLoad.pas`, `fGameSettings2.pas`, `fScore.pas`, `fLoadRobot.pas`, `fGov.pas`, `fGalaxy2.pas` (stub: `fGalaxy.pas`) |
| `source/scene` | 53 | 22 554 | Космическая сцена и эффекты: объекты, оружие, звёзды, планеты, фильмы | `SE_Space.pas`, `SE_Ship2.pas`, `SE_Planet.pas`, `SE_Missile.pas`, `SE_Weapon.pas`, `SE_Anim.pas`, `GI_Planet.pas`, `GI_PSWeapon*.pas` (16 вариантов), `aEFilm.pas`, `fFilm.pas`, `fFilmFile.pas` |
| `source/arcade` | 37 | 15 708 | Аркадный бой (arcade battle): движок, карты, корабли, ИИ, 18 волн | `ab_MainForm.pas`, `ab_Space.pas`, `ab_Ship.pas`, `ab_ShipAI.pas`, `ab_Hit.pas`, `ab_Object.pas`, `ab_Item.pas`, `ab_W.pas`/`ab_W01..W18.pas`, `abWall.pas`, `fLoadAB.pas` (stubs: `ab_Fast.pas`, `ab_ShipWall.pas`, `sb_W01.pas`) |
| `source/game` | 23 | 67 889 | **Ядро игровой симуляции**: галактика, корабли, предметы, планеты, рейнджеры, экономика, сохранения | `aGalaxy.pas`, `aShip.pas`, `aItem.pas`, `aPlanet.pas`, `aPlayer.pas`, `aRanger.pas`, `aConst.pas`, `aSaveLoad.pas`, `aGalaxyEvent.pas`, `ThreadCalc.pas`, `Robot.pas`, `aKling.pas`, `aPirate.pas`, `aWarrior.pas` |
| `source/quests` | 17 | 8 421 | Движок текстовых квестов/событий: парсеры, параметры, пути, локации | `TextQuest.pas`, `EventClass.pas`, `LocationClass.pas`, `PathClass.pas`, `ParameterClass.pas`, `CPVarClass.pas`, `CalcParseClass.pas`, `fLoadQuest.pas`, `fPlanetQuest.pas`, `MessageText.pas` |
| `source/script` | 3 | 28 520 | Скриптовый хост: выражения, VM, 16k-строчная библиотека встроенных функций | `EC_Expression.pas` (6948), `aScript.pas` (5182), `aScriptFun.pas` (16 390) |
| `source/audio` | 5 | 2 269 | Звук/музыка, потоковое чтение, Vorbis | `GR_Sound.pas`, `GR_Music.pas`, `SE_SoundRnd.pas`, `EC_FileStream.pas`, `VorbisFile.pas` |
| `source/platform` | 1 | 9 | Пустая заглушка PACKAGEINFO | `DirectDraw.pas` |

12 пустых заглушек (ровно по 9 строк, текст «Native PACKAGEINFO retains this unit…»): `core/PrintGameState`, `screens/fGalaxy`, `screens/fRating`, `ui/GI_CountBox`, `ui/GI_PolyFill`, `ui/GI_Track`, `arcade/ab_Fast`, `arcade/ab_ShipWall`, `arcade/sb_W01`, `graphics/GR_AMStream`, `graphics/GR_RectEx`, `platform/DirectDraw`.

## 2. Граф зависимостей (`uses`)

### 2.1 Interface-level: ацикличен и задаёт порядок порта

- 285 не-runtime unit'ов (включая platform-заглушку) образуют **DAG**: SCC-анализ дал 0 циклов. Это главный результат: interface-контракты можно портировать в строгом порядке.
- Крупные рёбра (число interface-`uses` между каталогами, посчитано по ref):

| От → К | Рёбер | От → К | Рёбер |
|---|---:|---|---:|
| `screens → ui` | 93 | `scene → ui` | 56 |
| `scene → core` | 50 | `graphics → resources` | 42 |
| `scene → resources` | 39 | `screens → game` | 37 |
| `scene → graphics` | 36 | `root → screens` | 32 |
| `arcade → core` | 29 | `game → resources` | 29 |
| `graphics → ui` | 29 | `arcade → scene` | 28 |
| `screens → resources` | 28 | `screens → graphics` | 27 |
| `ui → resources` | 26 | `game → core` | 22 |
| `ui → graphics` | 15 | `quests → core` | 14 |
| `resources → graphics` | 12 | `game → scene` | 12 |
| `script → game` | 7 | `script → core` | 5 |
| `resources → core` | 7 | `ui → scene` | **1** |
| `core → resources` | **1** | `quests → script` | 1 |

- Две «обратные» связи подтверждены точечно:
  - `source/ui/GI_PlanetButton.pas:6` → `GI_Planet` (scene). `ui/GI_Main.pas` тоже тянет `scene`, но **только в implementation `uses`** (`:40`, после `implementation` на `:38`), поэтому на interface-уровне ребро единственное.
  - `source/core/EC_Ether.pas:6` → `EC_Buf` (resources); implementation добавляет `EC_Mem`, `EC_Str`.

### 2.2 Implementation-level: один большой SCC, и это безопасно

- При объединении interface+implementation рёбер все 284 игровых узла сливаются в **один SCC**. Причина: implementation-`uses` массово ссылаются «вверх» (например `GI_Main` implementation тянет `GR_Main`, `GI_Planet`, `GR_gi`; `aPacket`/`EC_Cache*` implementation тянут `Globals`, `GR_Main`).
- Почему это не блокер порта: в Pascal implementation-`uses` не являются частью interface-контракта — они нужны только для компиляции тел методов. Порядок собирается по interface-DAG; тела можно подключать после того, как объявлены все сигнатуры. В оригинале нет массового Pascal `initialization`: реальные секции есть только в `CheatCode.pas:1863`/`:1928` и `resources/ExceptionInfo.pas:106`. Вместо них — явные `Initialize*/Finalize*` процедуры (см. §3.3). SCC поэтому разрывается инициализацией во время выполнения, а не компоновкой.

### 2.3 Топологический порядок порта (L0 → L20)

Порядок получен как «высота» unit'а по interface-зависимостям (`height = 0`, если нет локальных interface-`uses`, иначе `1 + max(height(зависимостей))`); он в точности воспроизводит шкалу брифа. `Rangers.dpr` добавлен вручную как L20: его `uses` — program-level, а не interface/implementation.

| Уровень | Якорные units (проверено) |
|---|---|
| **L0** | `core/{CrcUnit, EC_Mem, EC_Str, EC_Struct, SE_Garbage}`, `resources/{EC_HsFile, aPacket}`, `graphics/{GR_DX, EC_OKGF}`, `GlobalsV`, а также `aGalaxyStruct`, exception-заглушки, 11 пустых PACKAGEINFO-заглушек (12-я — `platform/DirectDraw`) |
| L1 | `aConst`, `aMyFunction`, `aPath`, `aVector`, `EC_File`, `EC_Thread`, `GR_Rect`, `SimpleSteamApi`, `TextQuestInterface` |
| L2 | `EC_Buf`, `EC_FileStream`, `ThreadCalc`, `fGameSettings` |
| **L3** | `EC_BlockPar`, `GR_GraphBuf`, `EC_Ether`, `aSaveLoad`, `EC_Expression`, `aCalc`, `VorbisFile` |
| **L4** | `EC_Data`, `GI_MessageLoop`, `GR_gi`, `GR_Sound`, `GR_GraphBufPal`, `Achievements`, `EventClass` |
| L5 | `EC_Cache`, `GI_Main`, `GI_Frame`, `GI_Line`, `Robot`, `fIntroduction`, ... |
| **L6** | `EC_CacheGI`, `EC_CacheGAI`, `EC_CacheHSAI`, `EC_CacheFont`, `EC_CacheSound`, `EC_CacheBitmap*`, `GI_GraphBuf`, `GR_Main`, ... |
| L7 | `GI_GI`, `GI_GAI`, `GI_Planet`, `GI_RotateImage*`, `TextQuest`, ... |
| L8 | `GI_Image`, `SE_Space`, `ab_Space`, `GI_Door`, ... |
| **L9** | `aGalaxy`, `SE_Anim/Asteroid/Comet/Laser/Meteorite/Missile/...`, `fLoadAB`, `gi_*` |
| L10 | `aGalaxyEvent`, `GI_PlanetButton`, `GI_GraphButton`, `SE_Weapon`, ... |
| L11 | `fLoad`, `fGameLoad`, `fJump`, `CheatCode`, `SE_Ship2`, ... |
| L12 | `aItem`, `ab_W01..W18`, `aAsteroid`, `fJournal`, ... |
| L13 | `aPlanet`, `ab_Item`, `ab_ship`, ... |
| L14 | `aShip`, `ab_ShipAI` |
| **L15** | `aScript`, `aScriptFun`, `fStarMap`, `aGroup`, `aMissile`, ... |
| L16 | `aRanger`, `aTransport`, `fTalk`, `fScaner`, ... |
| L17 | `aPlayer`, `fPlanetQuest`, `fGov`, ... |
| L18 | `fShip2`, `fScore` |
| **L19** | `Globals.pas` |
| **L20** | `Rangers.dpr` |

## 3. Точки входа и жизненный цикл

### 3.1 `source/Rangers.dpr` — `start @$876AB4` (`:556-803`)

`program Rangers`; `{$APPTYPE GUI}`, `{$IMAGEBASE $00400000}`, `{$R Rangers.res}`; ~300 unit'ов в program-level `uses`. `:554` — `{$I RecoveredExports.inc}` (**файла нет в ref**).

Проверенная последовательность внутри `start`:

1. Настройка рантайма: `DecimalSeparator`, `MainRuntimeThreadId`, `GR_Main.CCInterface := TCCInterface.Create`, callback-и, `Application.Initialize`, `TAD.Create`.
2. Мьютекс `EG_SpaceRangers_Run` → отказ второго экземпляра; разбор `-savemergedcfg`; `GetModuleFileNameA`, `SetCurrentDir`, регистрация `.VDO` в Registry.
3. `InitializeAchievementDefinitions` → `InitializePlatformRuntimeAndMainWindow` → выбор дистрибутива (`GameDistributor`: Steam/GOG/None), `LoadSteamApi`/`SteamInit`, либо `Lang.txt`, затем **`LoadLanguageAndPackages`**.
4. Steam-лидерборд/достижения → `InitializeScriptHostRuntime` → `LoadLocalAchievements` → Wine-детекция (логирование, без изменения поведения).
5. `while True` (цикл перезапуска): `LoadDatConfigAndModOverrides` / `LoadSelectedModInstallBlocks` / `LoadConfiguredPackages` → `InitializeRuntimeAndSettings` → `InitializeGlobalUiRuntime` → `InitializeRobotRuntime` → `TSteamCallbacksThread` → `timeBeginPeriod(1)`.
6. Если `Galaxy <> nil`: `RefreshAllShipDerivedState`, `ReapplyInterfaceOverrides`, `BindScriptImports`.
7. `RequestedScreenId := screenLoad`, `ScreenUsesCompositeLoadAssets(PostLoadScreenId)` → `RunMainScreenStateLoop` → `timeEndPeriod(1)` → снятие protection (`RestoreProtectedState`, `ClearIntegrityStatus`) → `FinalizeRobotRuntime` / `FinalizeGlobalUiRuntime` / `FinalizeRuntimeAndSettings`.
8. Выход: `TerminateThread`/`WaitForTurnCalculation`, `Galaxy.Free`, `FreeAllRandomSounds`, `UnloadSteamApi`, `FinalizeScriptHostRuntime`, `FinalizePlatformRuntime`, `PurgeCacheDirectoryFiles`. При исключении — «retry without mods» и тот же путь cleanup.

### 3.2 Диспетчер экранов

- `source/Globals.pas:1613-1638`, `RunMainScreenStateLoop @$8072B4`: пока `RequestedScreenId <> screenNone` и не `ExitScreenLoop`, подставляет `CurrentScreenId`, обнуляет запрос и вызывает `TMessageLoopGI(RegisteredScreens[Ord(CurrentScreenId)])`. Для `screenStarMap`, `screenFilm`, `screenArcadeBattle` — `RunContinuous`; для остальных — `Run`; `screenNone` — выход.
- `source/ui/GI_MessageLoop.pas`: `TMessageLoopGI.Run @$4CC90C` (`:1676-1835`), `RunContinuous @$4CD164` (`:1838-1984`). Оба обёрнуты в обработку ошибок по этапам (`RegisteredLoopName`, `Stage`), что важно при порте: нужно сохранить символические метки этапов.
- `source/GlobalsV.pas`: `TGameScreenId` — 42 значения (0..41, `screenNone=0`, `screenStarMap=16`, `screenFilm=17`, `screenArcadeBattle=21`, `screenLoad=22`, `screenAchievements=41`); `TGameScreenTable = array[0..41] of TObject`; `RegisteredScreens @0x888D00`, `FormToId @0x45E874`, `GetRegisteredScreenLoop @0x45E8D4`, `IsSpaceBackdropScreen`, `ScreenUsesCompositeLoadAssets`; набор return-id (`GalaxyReturnScreenId`, `SaveManagerReturnScreenId`, `GameMenuReturnScreenId`, `QuestReturnScreenId`, `Screen13ReturnScreenId` и др.).

### 3.3 Явные точки инициализации (вместо Pascal initialization)

| Процедура | Unit |
|---|---|
| `InitializePlatformRuntimeAndMainWindow` / `FinalizePlatformRuntime` | `GR_Main.pas` |
| `LoadLanguageAndPackages`, `LoadDatConfigAndModOverrides`, `LoadConfiguredPackages`, `ResetInstalledPackageState` | `GR_Main.pas`, `resources/aPacket.pas` |
| `InitializeRuntimeAndSettings` / `FinalizeRuntimeAndSettings`, `InitializeGlobalUiRuntime` / `FinalizeGlobalUiRuntime`, `InitializeAchievementDefinitions` | `Globals.pas`, `GR_Main.pas` |
| `InitializeRobotRuntime @$7E8014` / `FinalizeRobotRuntime @$7E82E8` | `game/Robot.pas` |
| `InitializeScriptHostRuntime` / `FinalizeScriptHostRuntime`, `ResetScriptHostRuntimeState` | `script/aScript.pas`, `GR_Main.pas` |
| `InitializeSaveWriter @$60264C` / `FinalizeSaveWriter @$602660` | `game/aSaveLoad.pas` |
| `InitializePackageCollection @$4B81CC` / `FinalizePackageCollection @$4B8544` | `resources/aPacket.pas` |
| `InitializeModInfos @$5321A8`, `LoadLocalAchievements`, `InitializeSteamAchievements` | `resources/aModsInfo.pas`, `NoSteamAchievemens.pas`, `Achievements.pas` |

### 3.4 Рабочие потоки

`TSteamCallbacksThread` (`SimpleSteamApi.pas`), `TThreadCalc` (`game/ThreadCalc.pas`) + обёртки `aCalc.pas`, `TSaver` (`game/aSaveLoad.pas`), `TThreadCreateNewGame` (`screens/fGameSettings.pas`), `TCacheLoader` (`screens/fLoad.pas`), `TThreadGameLoad` (`screens/fGameLoad.pas`), `TfFilmLoader` (`scene/fFilm.pas`), `TGAIFileThreadGI` (`graphics/GI_GAIFile.pas`), `TScriptThread` (`script/aScript.pas`), `TFileStreamEC` (`audio/EC_FileStream.pas`), `TMusicUnit`/`TMusicControl` (`audio/GR_Music.pas`). Все, кроме `TSteamCallbacksThread`, наследуют `TThreadEC` (`core/EC_Thread.pas`) — единая точка порта потоковой модели.

## 4. Сериализованные контракты

### 4.1 Бинарные форматы (layout важен, версии обязательны)

| Формат | Unit(ы) | Подтверждённая структура / версия |
|---|---|---|
| `.pkg` (пакеты) | `resources/EC_HsFile.pas`, `resources/aPacket.pas` | `TPackFileEC` читает `RootSubtreeOffset` и subtree через `CreateFileA/ReadFile`; `LoadConfiguredPackages` берёт пути из блоков `Packages` конфигов (language-mod → language → mod → base). Литерала `.pkg` в `.pas` нет — расширение приходит из конфиг-данных. Коллекция фиксирована на 128 пакетов (проверка границы отсутствует). |
| `.gi` | `graphics/GR_gi.pas`, `graphics/GI_GI.pas`, `resources/EC_CacheGI.pas` | `TgiHeaderGR @size 0x40` (Magic, Version, Bounds, RGBA-маски, Format, PlaneCount, ClipRectCount, ClipRectTableOffset), `TgiPlaneGR @size 0x20`, `TgiClipRectDiskGR @size 0x08`. |
| `.gai` | `graphics/GR_gi.pas`, `graphics/GI_GAI.pas`, `graphics/GI_GAIFile.pas`, `resources/EC_CacheGAI.pas` | `TGaiHeader @size 0x30` (Bounds +0x08, FrameCount +0x18, Flags +0x1C, SequenceTableOffset +0x20), `TGaiFrameEntry @size 0x08`, `TGaiSequenceTableHeader/DataBlock @size 0x08/0x04`, `TGaiSequenceFrameEntry @size 0x08`. |
| `.aft` (шрифты) | `resources/EC_CacheFont.pas` | `TAftHeaderEC @size 0x20`, `TAftGlyphPlaneEC @size 0x18`, `TAftGlyphEC @size 0x40`; reader требует `aft version 1` и ≥0x20 байт; глифы — `1-based` смещения. |
| HSAI | `resources/EC_CacheHSAI.pas` | `THSAIHeaderEC @size 0x34`; кадры и палитра → `IDirect3DTexture9` (`GetOrCreateFrameSurface`); pitch берёт `Width`, а не `PitchBytes`. |
| WAV | `resources/EC_CacheSound.pas`, `audio/GR_Sound.pas` | `TWaveFormatEx @size 0x12`, `TWaveFileHeader @size 0x2C` (44 байта); PCM «принудительно», RIFF/WAVE/fmt **не** валидируются; если `data` нет по смещению 36 — сканирование всего буфера. |
| `.sav` (сохранения) | `game/aSaveLoad.pas`, `screens/fSaveManager.pas`, `game/aConst.pas` | Заголовок: 8 NUL-терминированных UTF-16 строк `RSG, v<version>, description, turn, money, pilot name, race/emblem, EZ`; далее два preview-блока с 4-байтовой длиной каждый; затем `TSaveStateEnvelope @size 0x0C` = `CompressedCrc32 + XorSeed + PayloadSize`; payload XOR→CRC32→zlib; хвост до EOF — zlib film block (`FilmHistory`). Версии: `CurrentSaveVersion=167 @0x87C260`, `MinimumLoadableSaveVersion=44 @0x87C264`. Сканер `fSaveManager` принимает 13..167 (`fSaveManager.pas:1037`), а load-action отклоняет `<44` (`:496`). Имя файла `AutoSave.sav`, `QuickSave[2,3].sav`, `TurnSave.sav`. |
| `score.dat` | `screens/fScore.pas` | zlib → `Version=2` (иначе `EAbort`), XOR PRNG (seed из байтов 4..7), аддитивная контрольная сумма `UInt32 @8` (байты 12..EOF xor `$FF`), затем 11 записей `TfScoreUnit.SaveToBuffer/LoadFromBuffer`. |
| `QuestComplate.dat` | `quests/fLoadQuest.pas` | CRC32 → Int32 count → Int32-entries (`:54`, `:730-760`). |
| `achievements.dat` | `NoSteamAchievemens.pas` | zlib → decode → аддитивная контрольная сумма; при повреждении `EAbort Create('Error unpacking achievements.dat')`. |
| `robotcomplate.dat` | `screens/fLoadRobot.pas` | `LoadCompletionData` (`:827`) / `SaveCompletionData` (`:846-859`). |
| editable save config | `game/aSaveLoad.pas`, `screens/fSaveManager.pas` | `EditableSaveBlock.SaveTextFile` рядом с `.sav`, включая UnicodeDump-вариант. |
| `film` block | `scene/fFilmFile.pas`, `scene/aEFilm.pas` | Внутри `.sav`: count + length-prefixed записи `TFilmHistoryEntry.SaveEntryToBuffer`. |

Крупнейшие сериализаторы (число упоминаний `SaveToBuffer|LoadFromBuffer`): `game/aItem.pas` — 182, `game/aGalaxy.pas` — 107, `game/aPlayer.pas` — 24, `game/aPlanet.pas` — 22. Плюс `script/aScript.pas` (состояние VM), `scene/aEFilm.pas`, `screens/fEquipmentShop.pas`.

### 4.2 Текстовые конфиги (не бинарный layout; парсятся `EC_BlockPar`)

`CFG\Main.dat`, `CFG\CacheData.dat`, `CFG\<Lang>\Lang.dat` и их `Mods\...\` аналоги — `GR_Main.pas:2569-2622` (`LoadBlockDatConfig`, `LoadCacheDatConfig`); `Mods\ModCFG.txt`, `UserSettings`, `NewGameSettings`, `Lang.txt`, `InstallConfig` (`GameDistributor`, `Packages`, `Lang`). Это «dat»-файлы, но по природе — text-block конфигурация, а не сериализованные структуры; портируются через парсер `EC_BlockPar`, а не через `TBufEC`.

## 5. Внешние API-зависимости

- `source/GR_Main.pas` — ровно **91** `external`-объявление: `okgf.dll` ×88, `ZLib.dll` ×2, `kernel32` ×1 (`GlobalMemoryStatusEx`). Дополнительно `EC_OKGF.pas` — `ZLib.dll`/`OKGF_ZLib_UnCompress2` (ZL02 header), `ui/GI_Cursor.pas` — `gdi32.dll/CreateDIBSection`.
- По всему исходнику: `okgf.dll` ×88, `AVIFIL32.DLL` ×8, `winmm.dll` ×5, `ZLib.dll` ×3, `kernel32`, `gdi32.dll`, `dsound.dll` — по одному.
- Компоненты RTL/VCL в `source/runtime/`: `Direct3D9`, `DirectSound`, `VFW`, `jpeg`, `Registry`, `MMSystem`, `TlHelp32`, `DwmApi`, `UxTheme`, `FGInt`/`FGIntRSA` (RSA), Windows-обвязка. Steam — через `SimpleSteamApi.pas` (`steam_ach.dll`, `steamCallBacks`) и `Achievements.pas`.
- **Отсутствующие unit'ы**, на которые ссылается код: `ShlObj` (`GR_Main.pas:728`), `ShellAPI` (`screens/fGameMenu.pas:32`), `AclAPI`, `AccCtrl`, `PsAPI` (`core/SE_Garbage.pas:14`). В ref их файлов нет — при порте нужны заглушки/эквиваленты.

## 6. Горячие точки (строки, проверено)

| Unit | Строк | Unit | Строк |
|---|---:|---|---:|
| `script/aScriptFun.pas` | 16 390 | `game/aItem.pas` | 6 604 |
| `game/aGalaxy.pas` | 14 856 | `game/aPlanet.pas` | 5 195 |
| `game/aShip.pas` | 14 420 | `script/aScript.pas` | 5 182 |
| `screens/fShip2.pas` | 8 020 | `GR_Main.pas` | 4 957 |
| `screens/fStarMap.pas` | 7 894 | `game/aRanger.pas` | 4 654 |
| `screens/fRuinsTalk.pas` | 7 524 | `arcade/ab_MainForm.pas` | 4 490 |
| `script/EC_Expression.pas` | 6 948 | `game/aConst.pas` | 3 322 |
| | | `Globals.pas` | 3 539 |

Приоритет mechanical-перевода: сначала L0–L6 (фундамент), затем `aGalaxy`/`aShip`/`aItem`/`aPlanet`, и только потом `aScriptFun` и экраны.

## 7. Известные дыры

1. `{$I RecoveredExports.inc}` в `Rangers.dpr:554` — файла нет ни в ref, ни в дереве. Нужна явная таблица экспортов при порте.
2. Пять отсутствующих system unit'ов: `ShlObj`, `ShellAPI`, `AclAPI`, `AccCtrl`, `PsAPI`.
3. 12 пустых PACKAGEINFO-заглушек (список в §1): PACKAGEINFO сохраняет имя, но кода/данных нет; поведение нужно выводить из вызывающих.
4. `platform/DirectDraw.pas` — полностью пустой unit (9 строк).
5. `reference/*.json` привязан к prerelease-хешу (A1) — использовать только с оговоркой; адреса `@routine` относятся к Win32 exe, не к новому бинарнику.
6. `screenNone=0`, но `TGameScreenId` неплотный (пропущены 2, 9, 13, 14, 29 и др.); `Screen13ReturnScreenId` остаётся неразгаданным — не заполнять «по порядку».

## 8. Разбиение на домены и проверяемые этапы порта

Общий prerequisite — **L0–L6** (`core`, `resources`, `graphics`, `ui`, `GR_Main`, `GlobalsV`): без него ни один домен не соберётся. Далее домены идут в порядке увеличения L-уровня и могут портиться параллельно после него.

| Домен | Ключевые units | Этап 1 (проверка контракта) | Этап 2 (проверка поведения) | Этап 3 (интеграция) |
|---|---|---|---|---|
| **Ресурсы/скрипты** | `EC_HsFile`, `aPacket`, `EC_Cache*`, `GR_gi`, `EC_Expression`, `aScript`, `aScriptFun` | Сверить `uses`: домен не добавляет interface-рёбер в `game`/`screens`; размеры структур совпадают (0x40 GI, 0x30 GAI, 0x20 aft, 0x34 HSAI, 0x2C WAV) | Round-trip: загрузить и записать `.gi`/`.gai`/`.aft`/WAV, сравнить байты; выполнить скриптовый сниппет через `EC_Expression` | `LoadLanguageAndPackages` + `InitializeScriptHostRuntime` на реальных пакетах; `Galaxy.BindScriptImports` не падает |
| **Galaxy simulation** | `aGalaxy`, `aGalaxyStruct`, `aGalaxyEvent`, `aConst`, `ThreadCalc`, `aCalc`, `aPlanet`, `aShip`, `aItem` | `aGalaxy` на L9, его `SaveToBuffer/LoadFromBuffer` (107 вызовов) работают с тем же `TBufEC`, что и `aSaveLoad` | `TGalaxy.GenerateGalaxyLayout(PlayerRace)` → `NextDay`/`CompleteDay` → `TransferShipsInTransit`/`RebuildStarDistances` дают одинаковый набор ID | integrity: `XorProtectedState`/`ComputeIntegrityChecksum`/`RestoreProtectedState` не меняют состояние после `start`-цикла |
| **Combat** | `aShip`, `aMissile`, `aKling`, `aPirate`, `aWarrior`, `aNormalShip`, `SE_Weapon`, `SE_Missile`, `arcade/ab_*` | `aShip` на L14, `SE_*` на L9–L10; аркадный движок не тянет `screens` на interface-уровне (только 2 ребра) | Симулировать бой: урон/защита (`aConst.FragilityByDamageClass`), ракеты, эффекты оружия `GI_PSWeapon*`; в аркаде — волна `ab_W01..W18` | `screenArcadeBattle` через `RunContinuous`; результат боя попадает в `aPlayer`/`aRanger` |
| **Quests/events** | `quests/*` (17), `aGalaxyEvent`, `fLoadQuest`, `fPlanetQuest`, `fJournal`, `fTalk`, `fRuinsTalk` | `EventClass`/`LocationClass`/`PathClass` на L4–L6, `TextQuest` на L7; `uses` не петляет в `screens` на interface | Загрузить квест, пройти `TSequence`/`TPath`, записать `QuestComplate.dat` (CRC32 + Int32 count) и прочитать обратно | Диалог → награда → запись в журнал/квест; return-id (`QuestReturnScreenId`) восстанавливает экран |
| **Save/load** | `aSaveLoad`, `fSaveManager`, `fGameLoad`, `fFilmFile`, `aEFilm`, `NoSteamAchievemens`, `fScore` | 8 UTF-16 строк + два preview + `TSaveStateEnvelope 0x0C`; версии 167/44; `score.dat` v2 | Round-trip `.sav`: XOR → CRC32 → zlib → film block; проверить отказ при `<44` и повреждённом CRC | `TSaver` в `Save.tmp` → замена файла; `LoadGameFromFile` заменяет `Galaxy`; memory snapshot preserve/restore |
| **UI** | `GI_MessageLoop`, `GI_Main`, `GI_Window`, `GI_Panel*`, все `screens/*` | `GI_MessageLoop` на L4; `ui→scene` только `GI_PlanetButton→GI_Planet`; реестр 42 id | `Run` и `RunContinuous` для трёх «непрерывных» экранов; `FormToId`/`GetRegisteredScreenLoop` без out-of-range | Полный цикл `RunMainScreenStateLoop` с return-id и `ExitScreenLoop` |
| **Robot battle** | `game/Robot.pas`, `screens/fLoadRobot`, `screens/fGov`, `audio/GR_Sound` (callbacks) | `InitializeRobotRuntime`/`FinalizeRobotRuntime` на L5; таблица `TRobotCallbacks`/`TRobotInterfacePrefix` (stdcall) совпадает по сигнатурам | `FRun(MapName, StartText, WinText, LossText, TerronName)` с подменёнными sound/text/progress callbacks | `robotcomplate.dat` round-trip; `screenLoadRobot` и `fGov` вызывают `SaveCompletionData`; парная инициализация в `start` |

## 9. Критичные игровые сценарии

| Сценарий | Цепочка units |
|---|---|
| Новая галактика | `fGameSettings2` → `TThreadCreateNewGame` → `TGalaxy.GenerateGalaxyLayout` (`aGalaxy.pas`) → `InitializeCampaignState` → `screenStarMap` |
| Полёт/переходы | `fStarMap` → `aGalaxy.NextDay`/`CompleteDay`, `TransferShipsInTransit` → `fJump`/`SE_Gate`/`SE_Hole` → `screenFilm` (`scene/fFilm`, `aEFilm`) → `screenArcadeBattle` |
| Экономика | `aItem`, `aPlayer`, `fEquipmentShop`, `fGoodsShop2`, `fHangar`, `aPlayer.SaveEquipmentConfiguration`, `fShip2` |
| Диалоги/квесты | `fTalk`, `fRuinsTalk`, `quests/{TextQuest,EventClass,PathClass,ParameterClass}`, `fPlanetQuest`, `fJournal`, `fLoadQuest` + `QuestComplate.dat` |
| Бой | `aShip`, `aMissile`, `aKling`/`aPirate`/`aWarrior`, `SE_Weapon`, `GI_PSWeapon*`, `arcade/ab_*` |
| Robot battle | `game/Robot.pas` (`TRobotRun`, `FRun`), `fLoadRobot`, `fGov`, `robotcomplate.dat`, `GR_Sound` callbacks |
| Сохранение/загрузка | `fSaveManager` → `aSaveLoad.SaveGameToFile` → `TSaver` → `.sav`; `fGameLoad`/`LoadGameFromFile` → `Galaxy.LoadFromBuffer` → `RunMainScreenStateLoop` |

## 10. Расхождения с брифом и блокеры

**Расхождений по существу нет** — все числа и утверждения брифа подтверждены по `730bdf6`. Уточнения:

- «285 не-runtime unit'ов» = 329 − 43 (`runtime/`) − 1 (`platform/`); мой SCC-анализ без platform-заглушки дал 284 узла, с ней — 285. Оба варианта ациличны на interface-уровне.
- `wc -l` по `git show` даёт 266 131 из-за разницы в обработке последней строки; эталонный подсчёт `find -print0 | xargs -0 wc -l` даёт ровно **266 075** ↔ бриф.
- В `fSaveManager` две разные границы версии: сканер принимает `13..CurrentSaveVersion` (`:1037`), а load-action отклоняет `< MinimumLoadableSaveVersion=44` (`:496`). Бриф упоминает только 167/44 — это не конфликт, а два уровня проверки.
- `core → resources` и `ui → scene` — единственные interface-рёбра «вниз»; но на implementation-уровне `ui/GI_Main.pas:40` тоже тянет `scene` и `GR_Main`, поэтому полный граф — один SCC (§2.2).

**Блокеры:**

1. Нет `RecoveredExports.inc` — неизвестен точный состав экспортируемых символов `start`; требуется явная таблица.
2. Нет `ShlObj`/`ShellAPI`/`AclAPI`/`AccCtrl`/`PsAPI` — нужны заглушки до сборки `GR_Main`, `fGameMenu`, `SE_Garbage`.
3. 12 PACKAGEINFO-заглушек и неразгаданный `screen id 13` — поведение восстанавливается только из вызывающего кода.
4. `reference/*.json` привязан к другому хешу (A1) — не является доказательством для этого ref.
5. Работа ограничена read-only анализом: mechanical-перевод и правки `source/`, `port/`, README, `.vscode`, MP2 не выполнялись.
