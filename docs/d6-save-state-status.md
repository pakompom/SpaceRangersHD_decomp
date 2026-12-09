# Пакет D, шаг 5: полное состояние сохранения

Дата: 2026-12-08. Продолжение `docs/d5-quests-status.md`.

Основа — release ref `origin/build-2025-10-13`: `source/game/aSaveLoad.pas`,
`source/Globals.pas`, `source/screens/fSaveManager.pas`, `source/screens/fShip2.pas`,
`source/game/aPlayer.pas`, `source/game/aShip.pas`, `source/game/aConst.pas`.

## D6a — game-state block и memory snapshot

Файлы: `port/cpp/{include/srhd/game/save_state,src/game/save_state,tests/game/save_state}`.

- `UiState` + `write_ui_state`/`read_ui_state`: 28 байт, смещения 0/4/8/12/13/14/
  15/16/17/18/19/20/24, bool = 1 байт, reserved-слоты нулевые (`aSaveLoad.pas:182-194,326-342`).
- `PersistentPlayerMessage` + `write_message`/`read_message`: Key/Kind/ SoundKind/
  Turn/Text/literal False/3× ShipId/3× PlanetId/WasRead/NotificationSoundPlayed/
  `ImageNameOverride` только при `LoadedSaveVersion>=109` (`Globals.pas:1662-1701`).
- `HoldEntry` (byte, byte, u32), `write_hold`/`read_hold` — count u16, stride 6
  (`aSaveLoad.pas:205-210,254-260`, `fShip2.pas:11-21`).
- `GameStateBlock` (UI + messages + hold + **opaque galaxy_bytes**) —
  `write_game_state`/`read_game_state`; галактический поток намеренно непрозрачен,
  как в эталоне.
- `MemorySnapshot` + `write_snapshot`/`read_snapshot`/`apply_snapshot_xor` — внешний
  XOR seed, без CRC/zlib/заголовка/превью (`aSaveLoad.pas:399-452,455-592`).
- Тесты: точный 32-байтовый префикс до сообщений, round-trip, v108/v109, hold
  stride, XOR-идентичность с `apply_save_xor` на seed 0…2e9.

Не портировано: побочные эффекты UI (`RequestedScreenId`, `SpaceViewPosition`,
message-loop close/reopen, shop grid), `Galaxy.ObfuscateProtectedState` и token
`$17557455`, `PrimeIntegrityChecksum(1)`, компенсация `SaveCount`/`LoadCount`,
реальные `.sav`.

## D6b — менеджер сохранений и ядро игрока

Файлы: `port/cpp/{include/srhd/game/save_manager,src/game/save_manager,tests/game/save_manager}`.

- `SaveKind`/`SaveSlot` и чистые функции путей: `AutoSave.sav`, `TurnSave.sav`,
  `QuickSave{,2,3}.sav`, `.txt` sidecar (`fSaveManager.pas:762-765,882-911`).
- `read_save_version` — первые две UTF-16Z строки без проверки RSG
  (`fSaveManager.pas:1098-1108`); `is_scannable_version` 13..167 (`:1037`),
  `is_loadable_version` 44..167 (`:496`).
- `JournalEntry` + `write_journal`/`read_journal` — int32 DateTurn + UTF-16Z text,
  cap 10000 (`aPlayer.pas:240-253,509,669-676`).
- `PlayerCore` + `write_player_core`/`read_player_core` — подтверждённый префикс
  `aShip.pas`: money u32, name UTF-16Z, owner/pilot race byte, `BaseSkills[6]`;
  полный `TShip`/`TPlayer` поток не читается.
- Тесты: version 167, границы 12/13/44/167/168, подмена magic, пути и sidecar,
  journal round-trip/cap 10000/10001, player prefix.

Не портировано: UI-сортировка слотов, Wine-specific description, quick-save
  rotation, `BuildUniqueSavePath` `Name (N)`, `EncodedMoney`/tamper-проверка,
  реальные `.sav`, полный `TPlayer` и его version gates.

## Интеграция и проверки

- CMake: `srhd_game_save_state`, `srhd_game_save_manager` и два теста.
- Host `ctest` — **17/17**; Vita-компиляция новых библиотек проходит, VPK
  пересобран; `git diff --check` чистый; коммит не создавался.

## Дальше

UI/управление и robot battle — последние домены плана пакета D. Для каждого
нужны PC-reference сценарии без игровых ассетов и список известных расхождений.
