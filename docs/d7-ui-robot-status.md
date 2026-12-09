# Пакет D, финальные домены: UI/управление и robot battle

Дата: 2026-12-08. Продолжение `docs/d6-save-state-status.md`.

Основа — release ref `origin/build-2025-10-13`: `source/ui/GI_Main.pas`,
`source/ui/GI_MessageLoop.pas`, `source/GlobalsV.pas`, `source/Globals.pas`,
`source/screens/fStarMap.pas`, `source/game/Robot.pas`, `source/screens/fLoadRobot.pas`.

## D7a1 — data-only конфигурация UI

Файлы: `port/cpp/{include/srhd/ui/config,src/ui/config,tests/ui/config}`.

- `ControlKind` (45 имён из `GI_Main.pas:43-91`), `control_kind_from_name`,
  `control_kind_name`; strict case-sensitive mapping.
- Enum-парсеры `ImageKindX/Y`, `TextAlignX/Y`, `parse_enabled_name_gi` (только
  `Yes, yes, True, true, TRUE, 1`), `get_color/get_point/get_float_point/get_rect`,
  `parse_auto_geometry_flags_gi` (`pos`=1, `size`=2), `BreakUiMessage`.
- `ControlConfig`/`parse_control_block` (атрибуты `Style,Pos,PosZ,Size,Sme,Name,
  Help,Active,MouseBlocking,MouseBlockingTest,ScrollUpdate,MVUpdate,PosAutoCorrection*`),
  `SoundGroupConfig`/`parse_sound_group`.
- Тест: все 45 имён, unknown/case, enabled-строки, точные ошибки, `Pos="1,2,3,w"`,
  `Active=False`, веса sound group.

Не портировано: создание виджетов, `SuppressExceptionLogCopy`, локализация;
`get_color` packing считается `0x00RRGGBB` (в эталоне зависит от `CurrentPixelFormat`).

## D7a2 — ядро ввода и менеджер экранов

Файлы: `port/cpp/{include/srhd/ui/input,src/ui/input,tests/ui/input}`.

- `ControlTree`: `contains_point` (правый/нижний край исключён), reverse-sibling
  `find_deepest_child_at_point`, `query_point_occlusion_state` (1/-1/0),
  focus/hover хуки.
- `UiEvent`/`UiAction`/`UiInputState`/`dispatch_window_message`,
  `TranslateVitaButton` (D-pad→стрелки, Cross→Return, Circle→Escape, Triangle→Tab,
  Square→Space, L/R→Prior/Next, Start/Select→F2/F3), `next_follow_mode`,
  `message_box_key`, `DeferredCodeQueue`.
- `TimerQueue` (равные `DueTick` в reverse insertion order), `GameScreenId` с
  явными значениями 0..41, `ScreenRegistry`, `form_to_id`,
  `run_main_screen_state_loop` (continuous только `screenStarMap`/`screenFilm`/
  `screenArcadeBattle`; `screenNone` → выход).
- Тесты 4/4: geometry/hit, occlusion, focus hooks, equal timers, Vita map/wheel,
  screen dispatch.

Не портировано: рендер/шрифты/курсор/звук, viewport transform, `ExecuteUiCode`
(скрипты), состояние приказа игрока (`follow_mode_active` задаётся внешне),
неизвестный screen id 13.

## D7b — robot battle data/bridge

Файлы: `port/cpp/{include/srhd/game/robot,src/game/robot,tests/game/robot}`.

- `RobotMapSpec`/`parse_robot_map_defs`/`find_robot_map_index` (`Globals.pas:287-317,2210-2295`),
  `select_planet_battle_map` (`aPlayer.pas:2502-2543`).
- Completion DB `robotcomplate.dat`: `load/save_completion_db`, `record_completion`,
  `get_unlocked_access`, `get_completion_counts` (`fLoadRobot.pas:819-946`):
  CRC32 `[4,size)`, u32 at 0, int32 count, пары Score/Level.
- `IRobotInterface`/`RobotCallbacks`/`DisplaySettings`/`RobotBattleRequest`/
  `RobotHost`/`run_planetary_battle` — только host-side `FRun` (`Robot.pas:541-675`)
  с test double; Support()=0, нулевые stats, result>=100 → error, 0 → exit,
  3 → completion.
- Тесты 4/4: completion round-trip/corruption/grow/level rules, unlock boundary,
  selection determinism, bridge result codes.

**Главное ограничение:** симуляция, AI, рендер и definition win/loss находятся
в `matrixgame.dll`, которой нет в репозитории. Перенесён только data-only контракт
и host-side обвязка; end-to-end бой непроверим без DLL/ассетов.

## Итог пакета D и проверки

- CMake: `srhd_ui_config`, `srhd_ui_input`, `srhd_game_robot` + девять тестов.
- Host `ctest` — **26/26**; Vita-компиляция новых библиотек проходит, VPK
  пересобран; `git diff --check` чистый; коммит не создавался.
- Все домены карты A4 затронуты на уровне data-only контрактов. Это **не**
  играбельный порт: отсутствуют рендер сцен, реальные ассеты/скрипты, полный
  `TGalaxy.NextDay`/`TStar.NextDay` и симуляция `matrixgame.dll`. Для приёмки
  нужны PC-reference сценарии по каждому домену и прогон на Vita.
