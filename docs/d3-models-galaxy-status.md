# Пакет D, шаг 2: базовые модели и состояние галактики

Дата: 2026-12-08. Продолжение `docs/d1-resource-port-status.md`.

## D3a — базовые модели (`srhd::game::models`)

Файлы: `port/cpp/{include/srhd/game/models,src/game/models,tests/game/models}`.

- `enums.hpp`, `model_error.hpp` (`ModelFormatError`).
- `Item` + `read_item`/`write_item`, `migrate_saved_item_type` — порядок полей по
  `source/game/aItem.pas` `SaveToBuffer`/`LoadFromBuffer`, включая legacy-ветвления.
- `Hull` + `read_hull`/`write_hull`; `Ship` + `read_ship`/`write_ship`,
  `equipment_cache_slot`, `build_equipment_cache` — по `aShip.pas`.
- `Planet` + `read_planet`/`write_planet` — по `aPlanet.pas`.
- Внутренние `detail::Stream`/`detail::version` — курсор с проверками границ и
  версионные константы из `aConst.pas`.

Тесты: round-trip, побайтовая идентичность, legacy-версии, усечения, счётчики
>10000, висячие строки.

Не портировано: графические/объектные ссылки, генерация ID из `Galaxy`, поля
потомков `TItem`, таблица `HullSeriesDefinitions`, хвостовые поля `TShip` после
трёх списков предметов, внутренности `TSputnik.BuildStateBuffer`, разрешение
текст-квестов и глобал `MainPiratePlanet`.

## D3b — состояние галактики (`srhd::game::galaxy`)

Файлы: `port/cpp/{include/srhd/game/galaxy,src/game/galaxy,tests/game/galaxy}`.

- `GalaxyState`, `GalaxyCustomRules`, `GalaxyFormatError`.
- `read_galaxy`/`write_galaxy` (две перегрузки), `check_galaxy_version`,
  `next_galaxy_roll` — по `aGalaxy.pas`, `aGalaxyStruct.pas`, `aConst.pas`,
  `aMyFunction.pas` (`NextRandomIntRange`, включая `Seed div 7981`).
- Скаляры и порядок полей сверены с release ref; выдуманных полей нет.

Тесты: round-trip, порядок полей, повреждённые вводы, детерминированность RNG.

Не портировано: weapon/constellation/star/hole/stored/jump-gate записи,
`SharedScriptVariables`, скрипты, `PlayerOldQuests`, `PlanetNews`,
`CCInterface.Buffer`, фон, hangar-слоты, события/оверрайды; версии 44–166
отклонены; chaotic global `Random` не воспроизведён; `GenerateGalaxyLayout` и
`NextDay` не реализованы. Байтовая совместимость с реальным `.sav` не гарантирована.

## Интеграция и проверки

- Новые CMake-таргеты: `srhd_game_models`, `srhd_game_galaxy`; тесты
  `models_tests`, `galaxy_tests`. Все связаны с `srhd_resources`/`srhd_game`.
- Host `ctest` — **7/7** (package_reader, gi_decoder, core, resources,
  save_load, models, galaxy). Реальные `CFG/*.dat` читаются с `checksum_ok=1`.
- Vita: новые библиотеки компилируются `arm-vita-eabi-g++`, VPK пересобран.
- `git diff --check` чистый; коммит не создавался.

## Следующие домены

Galaxy simulation/AI/бой → quests/events/dialogs → полный save/load state →
UI/управление → robot battle. Для каждого нужны PC-reference сценарии без
игровых ассетов и явный список расхождений.
