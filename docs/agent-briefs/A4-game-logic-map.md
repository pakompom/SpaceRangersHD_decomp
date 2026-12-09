# Бриф A4. Построить карту игровой логики

- **Тип работы:** read-only анализ точной release source.
- **Владелец:** gameplay architecture агент.
- **Выход:** `docs/game-logic-port-map.md`.
- **Зависимости:** A1 (release ref).
- **Не делать:** не менять Pascal units, не начинать массовый механический перевод в C++.

## Входы

- `origin/build-2025-10-13` = `730bdf6`, читать через `git ls-tree -r --name-only origin/build-2025-10-13 -- source`, `git show`, `git grep`.
- `docs/declarations.md` — грамматика аннотаций `@routine/$ADDR`, `@offset`, `@size`, `@addr`; адреса относятся к Win32 exe.
- `source/Rangers.dpr` — программа; `source/Globals.pas`, `source/GlobalsV.pas`, `source/ui/GI_MessageLoop.pas` — жизненный цикл и главный цикл.

## Что уже установлено

**Инвентарь:** 329 файлов (327 `.pas` + `Rangers.dpr` + `Rangers.res`), 266 075 строк; 8 455 `@routine`, 293 `@nested`, 0 `@unrecovered`; 12 пустых PACKAGEINFO-заглушек (например `source/core/PrintGameState.pas`, `source/screens/fGalaxy.pas`, `source/ui/GI_CountBox.pas`).

| Каталог | Units | Строк |
|---|---:|---:|
| `source/core` | 12 | 4 758 |
| `source/runtime` | 43 | 6 301 |
| `source/resources` | 23 | 11 286 |
| `source/graphics` | 29 | 11 983 |
| `source/ui` | 28 | 11 787 |
| `source/screens` | 45 | 61 915 |
| `source/scene` | 53 | 22 554 |
| `source/arcade` | 37 | 15 708 |
| `source/game` | 23 | 67 889 |
| `source/quests` | 17 | 8 421 |
| `source/script` | 3 | 28 520 |
| `source/audio` | 5 | 2 269 |
| `source/platform` | 1 | 9 |
| root `source/*` | 8 + dpr | 12 675 |

**Граф зависимостей:** на уровне interface `uses` 285 не-runtime unit'ов ациличны; все циклы живут в implementation `uses`. Крупные ребра: `screens → ui, game, resources, graphics, core, scene, audio, script`; `game → resources, core, scene, ui, audio, graphics`; `scene → ui, graphics, resources, core, audio, game`; `script → game, core, resources`; `quests → core, resources, ui, game, script`; `arcade → core, scene, ui, graphics, resources, game, screens, script`; `graphics → resources, core, ui`; `resources → core, graphics`. Единственная обратная связь `ui → scene` — `source/ui/GI_PlanetButton.pas → source/scene/GI_Planet.pas`; `core → resources` — `source/core/EC_Ether.pas → EC_Buf`.

**Топологический порядок (21 уровень, L0 → L20):**
L0 `core/{CrcUnit,EC_Mem,EC_Str,EC_Struct,SE_Garbage}`, `resources/{EC_HsFile,aPacket}`, `graphics/{GR_DX,EC_OKGF}`, `GlobalsV`; L3 `EC_BlockPar`, `GR_GraphBuf`, `EC_Ether`, `aSaveLoad`, `EC_Expression`; L4–L6 `EC_Data`, `GI_MessageLoop`, `GR_gi`, `EC_Cache*`, `GR_Main`; L9–L17 `aGalaxy`, `SE_*`, `aItem`, `aPlanet`, `aShip`, `aScript*`, `aRanger`, `aPlayer`; L19 `Globals.pas`; L20 `Rangers.dpr`. Доменная группировка: core → resources/formats → UI framework → scene → galaxy simulation → scripts → quests → save/load → arcade → screens.

**Точки входа:**
- `source/Rangers.dpr` — `program Rangers`, `{$APPTYPE GUI}`, `{$IMAGEBASE $00400000}`, ~300 unit'ов в `uses`; `start` @ `$876AB4` (`:556-803`); `{$I RecoveredExports.inc}` (`:554`) — **файла нет в ref**.
- `source/Globals.pas` — `RunMainScreenStateLoop` @ `$8072B4` (`:1612-1641`): `screenStarMap`/`screenFilm`/`screenArcadeBattle` → `RunContinuous`, остальные → `Run`, `screenNone` → выход.
- `source/ui/GI_MessageLoop.pas` — `TMessageLoopGI.Run` (`$4CC90C`, `:1676-1835`), `RunContinuous` (`$4CD164`, `:1838`).
- Реестр экранов — `source/GlobalsV.pas`: `TGameScreenId` (42), `RegisteredScreens`, `FormToId`, `GetRegisteredScreenLoop`.
- Explicit lifecycle: `InitializePlatformRuntimeAndMainWindow`, `LoadLanguageAndPackages`, `InitializeRuntimeAndSettings`, `InitializeGlobalUiRuntime`, `InitializeRobotRuntime`, `InitializeScriptHostRuntime`, `InitializeSaveWriter`, `InitializePackageCollection`, `InitializeAchievementDefinitions` (в `Globals.pas`/`GR_Main.pas`/`game/Robot.pas`). Настоящий `initialization`/`finalization` код только в `CheatCode.pas` (`:1863`, `:1928`) и `resources/ExceptionInfo.pas` (`:106`).
- Worker threads: `TSteamCallbacksThread`, `TThreadCalc`, `TSaver`, `TThreadCreateNewGame`, `TCacheLoader`, `TThreadGameLoad`, `TfFilmLoader`, `TGAIFileThreadGI`, `TScriptThread`, `TFileStreamEC`, `TMusicUnit`/`TMusicControl`.

**Сериализованные контракты:** `.pkg` (`EC_HsFile.pas`), `.gi/.gai` (`GR_gi.pas`, `EC_CacheGI/GAI`), `.aft` (`EC_CacheFont.pas`), HSAI (`EC_CacheHSAI.pas`), WAV (`EC_CacheSound.pas`), `.sav` (`game/aSaveLoad.pas`: 8 NUL-terminated UTF-16 строк, два preview блока, `TSaveStateEnvelope @0x0C` = CRC32 + XOR seed + size, zlib, film block; версии 167/44 в `game/aConst.pas:194-195`), `score.dat` (v2, `fScore.pas`), `QuestComplate.dat`, `achievements.dat`, `robotcomplate.dat`. Крупнейшие сериализаторы: `aItem.pas` (182 ссылки `SaveToBuffer`/`LoadFromBuffer`), `aGalaxy.pas` (107), `aPlayer.pas` (24), `aPlanet.pas` (22).

**Внешние зависимости:** 91 `external`-импорт в `source/GR_Main.pas` (okgf, ZLib, Win32); Direct3D9/DirectSound/VFW/Vorbis/XviD/Registry/Steam в `source/runtime/` и `source/audio/`; отсутствующие units `ShlObj`, `ShellAPI`, `AclAPI`, `AccCtrl`, `PsAPI`.

**Горячие точки по размеру:** `script/aScriptFun.pas` 16 390, `game/aGalaxy.pas` 14 856, `game/aShip.pas` 14 420, `game/aItem.pas` 6 604, `script/EC_Expression.pas` 6 948, `script/aScript.pas` 5 182, `game/aPlanet.pas` 5 195, `screens/fStarMap.pas` 7 894, `screens/fShip2.pas` 8 020, `screens/fRuinsTalk.pas` 7 524, `game/aRanger.pas` 4 654, `GR_Main.pas` 4 957, `Globals.pas` 3 539, `arcade/ab_MainForm.pas` 4 490, `game/aConst.pas` 3 322.

**Release vs main:** истории несвязанные; для graphics/resources — 50 файлов, 5 490 вставок / 5 561 удалений, в основном адреса, переименования и стиль; формат `.gi`-структур идентичен (подробнее — A2).

## Шаги

1. Сгруппировать units по ответственности, сверив representative units таблицы выше с фактическим кодом.
2. Построить граф зависимостей по `uses` (interface vs implementation) и порядок порта; объяснить, почему циклы implementation-safe.
3. Выписать точки входа, последовательность старта из `Rangers.dpr` и реестр экранов; отдельно отметить отсутствующие файлы.
4. Зафиксировать сериализованные контракты с точными unit'ами и версиями; разделить «бинарный layout» и «текстовые конфиги».
5. Разбить перенос на независимые домены после общего core, для каждого домена указать проверяемые этапы: ресурсы/скрипты, galaxy simulation, combat, quests/events, save/load, UI, robot battle.
6. Выявить критичные игровые сценарии (новая галактика, полёт/переходы, экономика, диалоги/квесты, бой, robot battle, сохранение/загрузка) и привязать их к units.

## Команды проверки

```sh
git ls-tree -r --name-only origin/build-2025-10-13 -- source | wc -l
git grep -n "procedure RunMainScreenStateLoop\|TGameScreenId\|CurrentSaveVersion" origin/build-2025-10-13 -- source
git diff --stat origin/build-2025-10-13 main -- source | tail -5
```

## Критерии готовности

Карта показывает порядок зависимостей, точки входа, сериализованные контракты и отдельные проверяемые этапы для ресурсов/скриптов, galaxy simulation, combat, quests/events, save/load, UI и robot battle.

## Ограничения и блокеры

- Не менять Pascal units и не начинать массовый mechanical перевод.
- `reference/*.json` привязан к prerelease-хешу (см. A1) — использовать только с оговоркой.

## Handoff

Вернуть: граф зависимостей, список доменов в порядке порта, таблицу сериализованных форматов, список точек входа и критичных сценариев, перечень известных дыр (отсутствующие units/include).
