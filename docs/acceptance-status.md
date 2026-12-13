# Приёмка: текущее состояние

Дата: 2026-12-13. Документ сводит доказательства по всем рубежам плана и явно
перечисляет открытые пункты. Логи предыдущего Vita3K-прогона принимаются как
валидные входные данные для дальнейших тестов.

## Играбельный вертикальный срез (2026-12-13)

Новый бинарь `srhd_vita_game` (title `SRHD00002`, отдельный VPK) проходит
полный маршрут на Vita3K; `verify_vita_game_run.py` → `PASS`.

Маршрут по маркерам `ux0:data/srhd/srhd-game.log`:

```
new game screen → route: new game → new game seed 123456 name <default> →
new game hash 0:2405276774 turn 1 → route: star map →
star map: selected 51 jump target 51 from star 7 → star map -> star scene →
route: move → move order 1 to 307,280 → route: jump →
jump order target 51 refused 0 distance 11 reach 45 days 2 →
route: turn → turn 1 -> 2 scripts 1 →
ship star 7 hyperspace 1 days left 2 fuel 139 order 3 →
route: turn → turn 2 -> 3 scripts 1 →
ship star 7 hyperspace 1 days left 1 fuel 139 order 3 →
route: turn → turn 3 -> 4 scripts 1 →
ship star 51 hyperspace 0 days left 0 fuel 139 order 0 →
jump arrival origin 7 target 51 landed 1 turns 3 → route: battle →
battle start 1 demo arena 1 map queued → battle tick 600 hostiles 1 →
battle closed won 1 reward 1 → route: reward → save bytes 15102 written 1 →
save hash 0:963588481 turn 4 → route: load → load hash match 1 →
load hash 0:963588481 turn 4 → route: done → exited cleanly after 2400 frames
```

Хеши `save` и `load` совпадают, то есть состояние переживает round-trip.

Прыжок в маршруте принят и идёт через travel-мост: топливо списано на
отправлении (`fuel 139` при дальности 11 и баке 150), корабль два хода в
гиперпространстве и оказывается в звезде 51 только на третьем ходу. Победа
даёт награду (`reward 1`).

### Что требует verifier

`verify_vita_game_run.py` проверяет именно то, что обещано в плане, и не
принимает отказ как доказательство:

- цель прыжка задана, приказ принят (`refused 0`), дальность положительна и не
  превышает `reach`, ходов не меньше двух;
- после прыжка корабль в гиперпространстве и дни отсчитываются;
- корабль прибывает в целевую звезду, отличную от исходной, не меньше чем за
  два хода (мгновенный телепорт не проходит);
- каждый ход даёт ровно +1 и запускает скрипты;
- бой выигран и награда доставлена (`reward != 0`);
- `save`/`load` дают одинаковый хеш.

Негативные проверки verifier-а (все шесть отклоняются): отказ прыжка, награда
`kNone`, прибытие за один ход, корабль не прибыл, нет гиперпространства,
разные хеши save/load.

Состав среза:

| Этап | Что сделано | Проверка |
|---|---|---|
| 1. Канонические часы | `prepare_galaxy_turn`/`advance_galaxy_turn`/`merge_turn_results`; `CurTurn` пишет в `GalaxyState::current_turn`; `run_turn()` идёт по порядку `aGalaxy.pas:2316-2400` | `galaxy_turn_tests`, `script_engine_tests`, `galaxy_runtime_tests` |
| 2. Bootstrap | `GameSession::new_game`: генерация, `player_star_id` 0-based, детерминированный корабль, одна очередь боя | `session_tests` |
| 3. Front-end | `AsciiKeyboard` (модель/геометрия/логика Vitagram, рендер CPU BGRA) + 4 view | `session_view_tests` |
| 4. Сцена/ход | `order_move`, многоходовый `order_jump` через travel-мост, `end_turn` по `ThreadCalc.pas:83-171` | `session_tests` |
| 5. Бой | `arcade_bridge`: корабли из staged-списка, награда в корабль, очередь по `StartAB` | `session_tests` |
| 6. Сохранение | `slice_save`: magic `SRHS`, версия 1, CRC32, атомарная запись, отказ чужому формату | `slice_save_tests` |
| 7. Vita-бинарь | `srhd_vita_game` + `srhd_vita_game.vpk` | Vita3K, `verify_vita_game_run.py` `PASS` |
| 8. Приёмка | 86/86 host-тестов в Release и ASan/UBSan | `ctest` |

### Награда за выигранный бой

Первый вариант среза вызывал `SimpleRewardFactory` с `danger` по умолчанию
(60), и награда не выдавалась примерно в 60% побед: для seed 123456 бой
заканчивался `battle closed won 1 reward 0`. Оригинал выдаёт предмет
безусловно, когда врагов не осталось (`ab_ShipAI.pas:299-302`, первая ветка
условия); ветки с порогами 50 и 60 действуют только пока враги живы.
`World::update_phase()` переходит в `kVictory` только при
`hostiles_alive(0) == 0`, поэтому выигранный бой всегда попадает в
безусловную ветку.

Срез теперь передаёт `danger = 100` (фабрика отклоняет бросок, когда он
превышает порог, то есть 100 означает «всегда»). Сама фабрика не менялась:
её поведение фиксировано прогоном `srhd_vita_slice`
(`arcade reward: class 1 size 2 level 3 cost 1500`).

Найденные и исправленные дефекты (не из нового кода):

1. `script_state_save.cpp` не восстанавливал `id`/`handle` звёзд, планет,
   кораблей, дыр и созвездий: после загрузки все хэндлы были 0, `ship.star`
   указывал в пустоту, и восстановленная игра готовила не ту звезду. Добавлена
   `rebuild_object_references()`.
2. Сериализатор `RemainingTurnState` рассинхронизировался на optional-полях
   (читатель пропускал байты, которые писатель всегда пишет).

### Регрессия хеша `srhd_vita_slice` и её исправление

Первый вариант среза расширил `GalaxyRuntime::state_hash()` полями `remaining`
и `ui`. `verify_vita_run.py` жёстко фиксирует строку

```
script: turn 33 war 5 -2 7 seed 123456 stars 2 hash 0_1078777306 roundtrip 1
```

и расширенный хеш давал `0_4061191074`, то есть ломал принятый прогон
`srhd_vita_slice`. То же касалось зеркалирования хода в состояние скриптов из
`SetTurn`/`load()`: `ScriptFunState::current_turn` сериализуется, поэтому
зеркало меняло хеш.

Исправление:

- `GalaxyRuntime::state_hash()` сохраняет прежнее покрытие (галактика, ход,
  звёзды, области скриптов) и своё значение — принятый прогон не меняется;
- добавлен `GalaxyRuntime::full_state_hash()` с покрытием `remaining` и `ui`;
  `GameSession::state_hash()` и `slice_save` используют его;
- `SetTurn` и `load()` пишут только канонический счётчик; зеркало обновляет
  `run_turn()`, где ход скриптов действительно используется.

Регрессия теперь ловится на host: `script_host_tests` воспроизводит сценарий
строки `script:` и проверяет `1078777306`. Контрольный запуск с
расширенным `state_hash()` падает с
`slice hash low half is the pinned 1078777306 (got 3534951410, …)`.

Оба бинаря проверены на Vita3K после исправления:

- `verify_vita_run.py` → `PASS` (600 кадров, p50/p95 16 665/16 742 мкс);
- `verify_vita_game_run.py` → `PASS` (`save_hash == load_hash == 306949632`).

## Сводка по рубежам

| Рубеж | Статус | Доказательство |
|---|---|---|
| A1 release baseline | готово | `docs/source-baseline.md`: `730bdf6`, worktree, SHA-256 `Rangers.exe`/`okgf.dll`, отказ `reference/*.json` main для release-сверки |
| A2 формат `.gi` | готово | `docs/gi-format-analysis.md`: layout по смещениям, реальные форматы 0/1/2/3, карта okgf |
| A3 GXM audit | готово | `docs/gxm-integration-audit.md`: game-agnostic ядро, `psp2cgc` smoke `.gxp` |
| A4 карта логики | готово | `docs/game-logic-port-map.md`: граф `uses`, L0–L20, контракты, дыры |
| A5 `.pkg` reader | готово | host-тесты, реальные `mainmenu/forms/common.pkg`, Vita-компиляция |
| A6 vendor okgf | готово | `7f41bc64…`, LICENSE/BSD, host+Vita static, `docs/third-party.md` |
| A7 атрибуция | готово | `NOTICE.md`, `LICENSE` расширен на `port/cpp/` |
| B1/B2/B3 | готово | 3/3 базовых тестов на тот момент + Vita `.gxp`; `docs/slice-contract.md` |
| C1 интеграция | готово (emulator) | VPK, реальный decode, PPM-дамп, `START` exit; `docs/vita3k-slice-test.md` |
| C2 производительность | частично | emulator-only p50/p95, load, decode, heap; `docs/c2-performance-baseline.md` |
| D1–D7 | data-only готово | отчёты `docs/d1…d7-*.md` |
| D8 (NextDay/combat schedule) | частично | `docs/d8-next-day-status.md` |
| D8b (script turn engine/RunTurnCode) | выполнено (первый slice) | `docs/d8b-turn-script-engine-status.md`, `script_engine_tests`, Vita3K-прогон |
| D8c (сохранение активных скриптов) | выполнено | `docs/d8c-script-save-status.md`, `script_engine_tests`, Vita3K-прогон |
| D8d (сериализация скриптового состояния) | выполнено | `docs/d8d-script-state-save-status.md`, `script_engine_tests`, Vita3K-прогон |
| D10b (остатки хода: equipment cache, chaotic Rnd) | выполнено | `docs/d10-next-day-remaining-status.md` (D10b), `script_engine_tests`, Vita3K-прогон |
| D10c (домен планетарных боёв: RobotsMap, robotcomplate.dat) | выполнено | `docs/d10c-planet-battles-status.md`, `planet_battles_tests` |
| D9 (runtime save/restore) | готово на синтетике | `docs/d9-runtime-restore-status.md` |
| D10 (оставшиеся шаги хода) | частично | `docs/d10-next-day-remaining-status.md` |
| D11 (скриптовый движок) | подмножество | `docs/d11-script-status.md` |
| D12 (массивы/`for`) | подмножество | `docs/d12-script-arrays-status.md` |
| D13 (функции/исключения) | подмножество | `docs/d13-script-functions-status.md` |
| D14 (script host) | подмножество | `docs/d14-script-host-status.md` |
| D15 (script в слайсе) | выполнено | `docs/d15-slice-script-status.md`, Vita3K-прогон |
| D16 (`.scr` контейнер) | выполнено | `docs/d16-script-definition-status.md`, `scr_tests`, Vita3K-прогон |
| D17 (`script fun`) | выполнено | `docs/d17-script-fun-status.md`, `script_fun_tests`, Vita3K-прогон |
| D18 (состояния `.scr`) | выполнено | `docs/d18-script-states-status.md`, `script_fun_tests`, Vita3K-прогон |
| D19 (товары/руины) | выполнено | `docs/d19-goods-ruins-status.md`, `script_fun_tests`, Vita3K-прогон |
| D20 (корпус `.scr`) | выполнено | `docs/d20-script-corpus-status.md`, Vita3K-прогон |
| D21 (прогон миссий) | выполнено | `docs/d21-mission-run-status.md`, `script_fun_tests`, Vita3K-прогон |
| D22 (модель объектов) | выполнено | `docs/d22-object-model-status.md`, `script_fun_tests`, Vita3K-прогон |
| D23 (семейство `Array*`) | выполнено | `docs/d23-array-status.md`, `script_fun_tests`, Vita3K-прогон |
| D24 (слой предметов) | выполнено | `docs/d24-item-status.md`, `script_fun_tests`, Vita3K-прогон |
| D25 (контейнеры корабля) | выполнено | `docs/d25-ship-container-status.md`, `script_fun_tests`, Vita3K-прогон |
| D26 (планета/магазин/хранилище) | выполнено | `docs/d26-planet-shop-storage-status.md`, `script_fun_tests`, Vita3K-прогон |
| D27 (конфигурация микро-модулей) | выполнено | `docs/d27-micro-module-config-status.md`, `micro_module_tests`, `script_fun_tests`, Vita3K-прогон |
| D28 (текст микро-модулей) | выполнено | `docs/d28-micro-module-text-status.md`, `micro_module_tests`, `script_fun_tests`, Vita3K-прогон |
| D29 (аксессоры галактики/планеты/звезды/корабля) | выполнено | `docs/d29-galaxy-accessors-status.md`, `script_fun_tests`, Vita3K-прогон |
| D30 (модель `TEquipment`, спец-модули) | выполнено | `docs/d30-equipment-status.md`, `micro_module_tests`, `script_fun_tests`, Vita3K-прогон |
| D31 (прокачка корабля) | выполнено | `docs/d31-ship-improve-status.md`, `script_fun_tests`, Vita3K-прогон |
| D32 (звёздное соседство) | выполнено | `docs/d32-star-neighbourhood-status.md`, `script_fun_tests`, Vita3K-прогон |
| D33 (обслуживание корабля) | выполнено | `docs/d33-ship-service-status.md`, `script_fun_tests`, Vita3K-прогон |
| D34 (пиратский статус и теги) | выполнено | `docs/d34-pirate-and-tags-status.md`, `script_fun_tests`, Vita3K-прогон |
| D35 (запросы по галактике и флаги) | выполнено | `docs/d35-galaxy-queries-status.md`, `script_fun_tests`, Vita3K-прогон |
| D36 (космическая геометрия) | выполнено | `docs/d36-space-geometry-status.md`, `space_position_tests`, `script_fun_tests`, Vita3K-прогон |
| D37 (ранги, пираты, тюрьма) | выполнено | `docs/d37-pirate-ranks-status.md`, `script_fun_tests`, Vita3K-прогон |
| D38 (дыры) | выполнено | `docs/d38-holes-status.md`, `script_fun_tests`, Vita3K-прогон |
| D39 (приказы корабля) | выполнено | `docs/d39-orders-status.md`, `script_fun_tests`, Vita3K-прогон |
| D40 (навыки, статус, статистика, концовка) | выполнено | `docs/d40-skills-stats-status.md`, `script_fun_tests`, Vita3K-прогон |
| D41 (автономный модуль перелётов) | выполнено (модуль) | `docs/d41-travel-module-status.md`, `travel_simulation_tests` (VPK не менялся) |
| D42 (планетная наука) | выполнено | `docs/d42-planet-science-status.md`, `script_fun_tests`, Vita3K-прогон |
| D43 (список перелёта) | выполнено | `docs/d43-star-transit-status.md`, `script_fun_tests`, Vita3K-прогон |
| D44 (созвездия и сектора) | выполнено | `docs/d44-constellations-status.md`, `script_fun_tests`, Vita3K-прогон |
| D45 (перемирие) | выполнено | `docs/d45-truce-status.md`, `script_fun_tests`, Vita3K-прогон |
| D46 (диалог, богатство, партнёры) | выполнено | `docs/d46-talk-status.md`, `script_fun_tests`, Vita3K-прогон |
| D47 (игровая дата) | выполнено | `docs/d47-game-date-status.md`, `script_fun_tests`, Vita3K-прогон |
| D48 (текстовый квест, состояние) | выполнено | `docs/d48-text-quest-state-status.md`, `script_fun_tests`, Vita3K-прогон |
| D49 (список целей квеста) | выполнено | `docs/d49-quest-locations-status.md`, `script_fun_tests`, Vita3K-прогон |
| D50 (модуль хрупкости корпуса) | выполнено (модуль) | `docs/d50-hull-fragility-module-status.md`, `fragility_tests` (VPK не менялся) |
| D51 (подключение хрупкости) | выполнено | `docs/d51-hull-fragility-wiring-status.md`, `hull_fragility_tests`, `script_fun_tests`, Vita3K-прогон |
| D52 (достижения-заглушки, аксессоры) | выполнено | `docs/d52-achievements-misc-status.md`, `script_fun_tests`, Vita3K-прогон |
| D53 (мост перелётов, OrderJumpHole) | выполнено | `docs/d53-travel-bridge-status.md`, `travel_simulation_tests`, `script_fun_tests`, Vita3K-прогон |
| D54 (CapitalShipStats, GalaxyDiffLevels) | выполнено | `docs/d54-capital-ship-stats-status.md`, `script_fun_tests` |
| D55 (спец-корабли, TakeOff, киллы, руины) | выполнено | `docs/d55-special-ships-status.md`, `script_fun_tests` |
| D56 (BaseNodes, PlayerPirates, CanSellItem) | выполнено | `docs/d56-base-nodes-status.md`, `script_fun_tests` |
| D57 (закрытие неизвестных функций корпуса) | выполнено | `docs/d57-mission-corpus-closure-status.md`, `script_fun_tests`, `srhd_script_symbols` |
| D58 (закрытие неизвестных переменных корпуса) | выполнено | `docs/d58-mission-corpus-variables-status.md`, `scr_tests`, `script_fun_tests`, Vita3K-прогон |
| D59 (закрытие полного scope оригинала) | выполнено | `docs/d59-scope-closure-status.md`, `script_fun_tests`, `srhd_script_coverage`, Vita3K-прогон |
| G1 (генерация галактики: звёзды) | выполнено (модуль) | `docs/g1-galaxy-layout-status.md`, `generation_tests` (VPK не менялся) |
| G2 (генерация галактики: созвездия) | выполнено (модуль) | `docs/g2-constellations-status.md`, `generation_tests` (VPK не менялся) |
| G3 (генерация галактики: планеты) | выполнено (модуль) | `docs/g3-planets-status.md`, `generation_tests` (VPK не менялся) |
| G4 (мост генерации в ScriptFunState + слайс) | выполнено | `docs/g4-galaxy-bridge-status.md`, `galaxy_bridge_tests`, Vita3K-прогон |
| B1 (экономика: поля и бюджеты) | выполнено (модуль) | `docs/b1-economy-status.md`, `economy_tests` (VPK не менялся) |
| B2 (ShipRefit) | выполнено | `docs/b2-ship-refit-status.md`, `script_fun_tests`, Vita3K-прогон |
| B3 (BuyPirate/BuyTransport/BuyWarrior) | выполнено (скелет) | `docs/b3-buy-ships-status.md`, `script_fun_tests`, Vita3K-прогон |
| B4 (BuyRanger) | выполнено (скелет) | `docs/b4-buy-ranger-status.md`, `script_fun_tests`, Vita3K-прогон |
| T1 (ходовой тик script-галактики) | выполнено | `docs/t1-turn-cycle-status.md`, `script_fun_tests`, Vita3K-прогон |
| T2 (поля ходового цикла) | выполнено | `docs/t2-turn-fields-status.md`, `generation_tests`, `galaxy_bridge_tests`, Vita3K-прогон |
| T3 (OrderTakeOff/MakeShipEnterStar) | выполнено | `docs/t3-takeoff-enter-star-status.md`, `script_fun_tests`, Vita3K-прогон |
| T4 (ShipCanJump/ShipFreeFlight) | выполнено | `docs/t4-can-jump-free-flight-status.md`, `script_fun_tests`, Vita3K-прогон |
| C1 (конфиг оборудования `Items.*`) | выполнено | `docs/c1-equipment-config-status.md`, `equipment_config_tests`, Vita3K-прогон |
| C2 (экипировка по размерам) | выполнено | `docs/c2-equipment-spawn-status.md`, `script_fun_tests`, Vita3K-прогон |
| C3 (серии корпусов) | выполнено | `docs/c3-hull-series-status.md`, `hull_series_tests`, `script_fun_tests`, Vita3K-прогон |
| C4 (масштаб серии корпуса) | выполнено | `docs/c4-hull-scaling-status.md`, `script_fun_tests`, Vita3K-прогон |
| C5 (слоты корпуса) | выполнено | `docs/c5-hull-slots-status.md`, `hull_series_tests`, `script_fun_tests`, Vita3K-прогон |
| C6 (цена корпуса) | выполнено | `docs/c6-hull-cost-status.md`, `economy_tests`, `script_fun_tests`, Vita3K-прогон |
| C7 (цены оборудования) | выполнено | `docs/c7-equipment-costs-status.md`, `economy_tests`, `script_fun_tests`, Vita3K-прогон |
| C8a (сток магазина планеты) | выполнено | `docs/c8a-planet-shop-status.md`, `script_fun_tests`, Vita3K-прогон |
| C8b (покупка оборудования) | выполнено (упрощённо) | `docs/c8b-buy-equipment-status.md`, `script_fun_tests`, Vita3K-прогон |
| C8c (ремонт-робот/крюк/деф) | выполнено | `docs/c8c-shop-extra-status.md`, `economy_tests`, `script_fun_tests`, Vita3K-прогон |
| C8d (оружие) | выполнено | `docs/c8d-weapons-status.md`, `economy_tests`, `script_fun_tests`, Vita3K-прогон |
| C8e (замена/перепродажа) | выполнено (упрощённо) | `docs/c8e-buy-value-status.md`, `script_fun_tests`, Vita3K-прогон |
| C8f (оценка по статам) | выполнено (упрощённо) | `docs/c8f-effectiveness-status.md`, `script_fun_tests`, Vita3K-прогон |
| U1 (HUD-оверлей) | выполнено | `docs/u1-hud-overlay-status.md`, `overlay_tests`, Vita3K-прогон |
| U2/U3 (текст, CPU-кадр) | выполнено | `docs/u2u3-text-frame-status.md`, `font_tests`, Vita3K-прогон |
| U4 (экраны) | выполнено | `docs/u4-screens-status.md`, `ui_screens_tests`, Vita3K-прогон |
| U5 (выделение и управление) | выполнено | `docs/u5-selection-input-status.md`, `ui_screens_tests`, Vita3K-прогон |
| U6 (Return/скролл/ввод) | выполнено | `docs/u6-actions-scroll-status.md`, `ui_screens_tests`, `script_fun_tests`, Vita3K-прогон |
| U7 (раскладка из UI-конфига) | выполнено | `docs/u7-layout-status.md`, `layout_tests`, Vita3K-прогон |
| U8 (навигация через `srhd_ui_input`) | выполнено | `docs/u8-input-menu-status.md`, `menu_tests`, Vita3K-прогон |
| U9 (screen loop, события, сброс) | выполнено | `docs/u9-screen-loop-status.md`, `menu_tests`, Vita3K-прогон |
| U10 (реальная UI-раскладка из Main.dat) | выполнено | `docs/u10-real-layout-status.md`, `layout_tests`, Vita3K-прогон |
| U11 (hit-test и курсор) | выполнено | `docs/u11-hit-test-cursor-status.md`, `layout_tests`, Vita3K-прогон |
| U12 (индекс ресурсов CacheData) | выполнено | `docs/u12-cache-index-status.md`, `resources_tests`, Vita3K-прогон |
| U13 (клики по кнопкам) | выполнено | `docs/u13-click-actions-status.md`, `layout_tests`, Vita3K-прогон |
| U14 (GI-арт из пакета) | выполнено | `docs/u14-gi-art-status.md`, Vita3K-прогон |
| U15 (арт HUD-кнопок) | выполнено | `docs/u15-button-art-status.md`, `layout_tests`, Vita3K-прогон |
| U16 (арт оставшихся кнопок) | выполнено | `docs/u16-remaining-buttons-status.md`, Vita3K-прогон |
| U17 (все 11 кнопок) | выполнено | `docs/u17-all-buttons-status.md`, Vita3K-прогон |
| U18 (действие на карте) | выполнено | `docs/u18-map-action-status.md`, Vita3K-прогон |
| A1 (аркада: парсер .map) | выполнено | `docs/a1-arcade-map-status.md`, `arcade_map_tests`, Vita3K-прогон |
| A2 (аркада: зоны/ссылки/полигоны) | выполнено | `docs/a2-arcade-zones-polygons-status.md`, `arcade_map_tests`, Vita3K-прогон |
| A3 (аркада: рендер карты) | выполнено | `docs/a3-arcade-render-status.md`, Vita3K-прогон |
| A4 (аркада: перспектива/полигоны) | выполнено | `docs/a4-arcade-perspective-status.md`, Vita3K-прогон |
| A5 (аркада: физика/World::step) | выполнено | `docs/a5-arcade-world-status.md`, `arcade_world_tests`, Vita3K-прогон |
| A6 (аркада: гравитация/урон зон) | выполнено | `docs/a6-arcade-zones-status.md`, `arcade_world_tests`, Vita3K-прогон |
| A7 (аркада: коллизии/отражение) | выполнено | `docs/a7-arcade-collision-status.md`, `arcade_collision_tests`, `arcade_world_tests`, Vita3K-прогон |
| A8 (аркада: оружие/снаряды) | выполнено | `docs/a8-arcade-weapons-status.md`, `arcade_weapons_tests`, Vita3K-прогон |
| A9a (аркада: цикл) | выполнено | `docs/a9a-arcade-loop-status.md`, `arcade_ai_tests`, Vita3K-прогон |
| A9b1 (аркада: камера/маркеры) | выполнено | `docs/a9b1-camera-markers-status.md`, `arcade_camera_tests`, Vita3K-прогон |
| A9b2 (аркада: перепроекция/бары) | выполнено | `docs/a9b2-reprojection-status.md`, Vita3K-прогон |
| A9b3 (аркада: homing-оружие) | выполнено | `docs/a9b3-homing-status.md`, `arcade_weapons_tests`, Vita3K-прогон |
| A9b4 (аркада: навигация/repel) | выполнено | `docs/a9b4-navigation-status.md`, `arcade_nav_tests`, `arcade_world_tests`, Vita3K-прогон |
| A9b5 (аркада: переходы/награды) | выполнено | `docs/a9b5-transitions-rewards-status.md`, `arcade_transition_tests`, Vita3K-прогон |
| A9b6 (аркада: offscreen) | выполнено | `docs/a9b6-offscreen-status.md`, `arcade_camera_tests`, Vita3K-прогон |
| A9b7 (аркада: phase/exit) | выполнено | `docs/a9b7-phase-status.md`, `arcade_transition_tests`, Vita3K-прогон |
| A9b8 (аркада: W02/W05) | выполнено | `docs/a9b8-w02-w05-status.md`, `arcade_weapons_tests`, Vita3K-прогон |
| A9b9 (аркада: манёвры) | выполнено | `docs/a9b9-maneuvers-status.md`, `arcade_ai_tests`, Vita3K-прогон |
| A9b10 (аркада: сенсоры/обход) | выполнено | `docs/a9b10-sensors-status.md`, `arcade_ai_tests`, Vita3K-прогон |
| A9b11 (аркада: 8 сенсоров/камера) | выполнено | `docs/a9b11-sensors-camera-status.md`, `arcade_ai_tests`, `arcade_transition_state_tests`, Vita3K-прогон |
| A9b12 (аркада: награды) | выполнено | `docs/a9b12-rewards-status.md`, `arcade_transition_tests`, Vita3K-прогон |
| A9b13 (аркада: journey) | выполнено | `docs/a9b13-journey-status.md`, `arcade_journey_tests`, Vita3K-прогон |
| A9b14 (аркада: GAI-парсер) | выполнено | `docs/a9b14-gai-status.md`, `arcade_gai_tests`, Vita3K-прогон |
| A9b15 (аркада: GAI decode) | выполнено | `docs/a9b15-gai-decode-status.md`, Vita3K-прогон |
| A9b16 (аркада: blit) | выполнено | `docs/a9b16-blit-status.md`, `font_tests`, Vita3K-прогон |
| A9b17 (аркада: GAI origin) | выполнено | `docs/a9b17-gai-origin-status.md`, Vita3K-прогон |
| A9b18 (аркада: session) | выполнено | `docs/a9b18-session-status.md`, `arcade_session_tests`, Vita3K-прогон |
| A9b19 (аркада: награды) | выполнено | `docs/a9b19-reward-status.md`, `reward_tests`, Vita3K-прогон |
| A9b20 (аркада: GAI LRU) | выполнено | `docs/a9b20-gai-cache-status.md`, `gai_cache_tests`, Vita3K-прогон |
| A9b21 (аркада: respawn) | выполнено | `docs/a9b21-respawn-status.md`, `arcade_session_tests`, Vita3K-прогон |
| A9b22 (аркада: GAI-анимация) | выполнено | `docs/a9b22-gai-anim-status.md`, `gai_anim_tests`, Vita3K-прогон |
| A9b23 (аркада: выдача наград) | выполнено | `docs/a9b23-reward-delivery-status.md`, `reward_delivery_tests`, Vita3K-прогон |
| A9b24 (аркада: анимация на корабль) | выполнено | `docs/a9b24-ship-anim-status.md`, `gai_anim_tests`, Vita3K-прогон |
| A9b25 (аркада: map cache) | выполнено | `docs/a9b25-map-cache-status.md`, `map_cache_tests`, Vita3K-прогон |
| A9b26 (аркада: GXM update) | выполнено | `docs/a9b26-gxm-update-status.md`, Vita3K-прогон |
| A9b27 (аркада: растеризация) | выполнено | `docs/a9b27-map-raster-status.md`, `map_raster_tests`, Vita3K-прогон |
| A9b28 (аркада: compose) | выполнено | `docs/a9b28-compose-status.md`, `gai_compose_tests`, Vita3K-прогон |
| A9b29 (аркада: полигоны) | выполнено | `docs/a9b29-polygon-status.md`, `map_raster_tests`, Vita3K-прогон |
| A9b30 (аркада: ship-ассеты) | выполнено | `docs/a9b30-ship-assets-status.md`, `ship_assets_tests`, Vita3K-прогон |
| A9b31 (аркада: обводка) | выполнено | `docs/a9b31-polygon-outline-status.md`, `map_raster_tests`, Vita3K-прогон |
| A9b32 (аркада: compose base) | выполнено | `docs/a9b32-compose-base-status.md`, `gai_compose_tests`, Vita3K-прогон |
| A9b33 (аркада: HSAI) | выполнено | `docs/a9b33-hsai-status.md`, `hsai_tests`, Vita3K-прогон |
| A9b34 (аркада: painter) | выполнено | `docs/a9b34-painter-sort-status.md`, `map_raster_tests`, Vita3K-прогон |
| A9b35 (аркада: HSAI-анимация) | выполнено | `docs/a9b35-hsai-anim-status.md`, `hsai_anim_tests`/`hsai_cache_tests`, Vita3K-прогон |
| A9b36 (аркада: ship-состояния) | выполнено | `docs/a9b36-ship-states-status.md`, `ship_animation_tests`, Vita3K-прогон |
| A9b37 (аркада: opt-in compose) | выполнено | `docs/a9b37-compose-optin-status.md`, `compose_optin_tests`, Vita3K-прогон on/off |
| A9b38 (аркада: z-buffer) | выполнено | `docs/a9b38-zbuffer-status.md`, `map_raster_tests`, Vita3K-прогон |
| A9b39 (аркада: ship visual) | выполнено | `docs/a9b39-ship-visual-status.md`, `ship_animation_tests`, Vita3K-прогон |
| A9b40 (аркада: depth линий) | выполнено | `docs/a9b40-line-depth-status.md`, `map_raster_tests`, Vita3K-прогон |
| A9b41 (аркада: ship-клипы) | выполнено | `docs/a9b41-ship-sprites-status.md`, `ship_animation_tests`, Vita3K-прогон |
| A9b42 (аркада: кэш base) | выполнено | `docs/a9b42-base-cache-status.md`, `gai_base_cache_tests`, Vita3K-прогон |
| A9b43 (аркада: pivot) | выполнено | `docs/a9b43-sprite-pivot-status.md`, `ship_animation_tests`, Vita3K-прогон |
| A9b44 (аркада: поворот) | выполнено | `docs/a9b44-sprite-rotation-status.md`, `font_tests`, Vita3K-прогон |
| A9b45 (аркада: масштаб) | выполнено | `docs/a9b45-sprite-scale-status.md`, `ship_animation_tests`, Vita3K-прогон |
| A9b46 (аркада: facing по velocity) | выполнено | `docs/a9b46-velocity-facing-status.md`, `ship_animation_tests`, Vita3K-прогон |
| A9b47 (аркада: camera facing) | выполнено | `docs/a9b47-camera-facing-status.md`, `ship_animation_tests`, Vita3K-прогон |
| A9b48 (аркада: demo-спрайты) | выполнено | `docs/a9b48-demo-sprites-status.md`, Vita3K-прогон |
| A9b49 (аркада: общий HSAI-кэш) | выполнено | `docs/a9b49-shared-hsai-status.md`, Vita3K-прогон |
| A9b50 (аркада: порядок спрайтов) | выполнено | `docs/a9b50-sprite-order-status.md`, `ship_animation_tests`, Vita3K-прогон |
| A9b51 (аркада: второй HSAI) | выполнено | `docs/a9b51-multi-hsai-status.md`, `ship_assets_tests`, Vita3K-прогон |
| A9b52 (аркада: третий HSAI) | выполнено | `docs/a9b52-third-hsai-status.md`, Vita3K-прогон |
| A9b53 (аркада: depth спрайтов) | выполнено | `docs/a9b53-sprite-depth-status.md`, `font_tests`, Vita3K-прогон |
| A9b54 (аркада: depth карты) | выполнено | `docs/a9b54-map-depth-sprites-status.md`, `font_tests`, Vita3K-прогон |
| A9b55 (аркада: hull bars) | выполнено | `docs/a9b55-hull-bars-status.md`, `ship_animation_tests`, Vita3K-прогон |
| A9b56 (аркада: масштаб hull bars) | выполнено | `docs/a9b56-hull-bar-scale-status.md`, Vita3K-прогон |
| A9b57 (аркада: единый depth) | выполнено | `docs/a9b57-shared-depth-status.md`, Vita3K-прогон |
| A9b58 (аркада: щиты) | выполнено | `docs/a9b58-shield-bars-status.md`, Vita3K-прогон |
| A9b59 (аркада: симуляция щитов) | выполнено | `docs/a9b59-shield-sim-status.md`, `shield_tests`, Vita3K-прогон |
| A9b60 (аркада: задержка щита) | выполнено | `docs/a9b60-shield-regen-delay-status.md`, `shield_tests`, Vita3K-прогон |
| A9b61 (аркада: щит вне боя) | выполнено | `docs/a9b61-shield-out-of-combat-status.md`, `shield_tests`, Vita3K-прогон |
| A9b62 (аркада: зоны и щит) | выполнено | `docs/a9b62-zone-damage-shield-status.md`, `shield_tests`, Vita3K-прогон |
| A9b63 (аркада: заряд оружия) | выполнено | `docs/a9b63-weapon-charge-status.md`, `weapon_charge_tests`, Vita3K-прогон |
| A9b64 (аркада: реген патронов) | выполнено | `docs/a9b64-ammo-recharge-status.md`, `weapon_recharge_tests`, Vita3K-прогон |
| A9b65 (аркада: патроны вне боя) | выполнено | `docs/a9b65-ammo-out-of-combat-status.md`, `weapon_recharge_tests`, Vita3K-прогон |
| A9b66 (аркада: HUD оружия) | выполнено | `docs/a9b66-weapon-hud-status.md`, `weapon_charge_tests`, Vita3K-прогон |
| A9b67 (аркада: живой HUD-текст) | выполнено | `docs/a9b67-hud-text-status.md`, `weapon_charge_tests`, Vita3K-прогон |
| A9b68 (аркада: HUD по §3.2) | выполнено | `docs/a9b68-hud-design-status.md`, `ai_tests`, Vita3K-прогон |

## Приёмка по логам Vita3K

После исправлений строк `.scr`, транзакционной загрузки runtime и буфера вершин
(`deea1f8`) добавлена асинхронная телеметрия. Итоговый прогон — 1200 кадров,
окно 1024 записи, GPU-статусы готовы после shutdown, verifier `PASS`.
Frame p50/p95 — 16 665/16 896 мкс. Наблюдаемый пик heap при живом дереве
конфигурации — 6 940 224 байта. Методика, хеш VPK и результаты находятся
в `docs/c2-performance-baseline.md`. На ПК прошли 39/39 тестов Release и ASan.
Физическая Vita недоступна на момент проверки.

Дополнительные прогоны Vita3K подтвердили 3600 кадров и выход по START.
Стресс-тест 120×120 спрайтов выявил перестановку цветовых каналов текстуры.
Исправление формата на `A8R8G8B8` прошло строгую сверку RGBA framebuffer-а
и отдельный production-прогон 1200 кадров с verifier `PASS`.
Подробности находятся в `docs/vita3k-slice-test.md`.

- Источник: `ux0:data/srhd/srhd-slice.log` и `srhd-slice-perf.{txt,csv}` из профиля
  `local/vita-tools/vita3k-wsl/profile/`.
- Проверка `port/cpp/tools/verify_vita_run.py --data-root ...` → `PASS`:
  - последовательность `reading package → decoding resource → decode →
    loading language configuration → language configuration: checksum 1
    blocks 74 micro modules 274 weapons 18 → language configuration us … →
    building reward list → reward list: count 79 text … →
    reading galaxy accessors → galaxy accessors: group 1 2 bad 1 speed 42 … →
    running equipment bindings → equipment bindings: own 7 total 7 … →
    equipment special: type 42 … →
    running ship improvement → ship improvement: answer 0 armor 12 … →
    reading star neighbourhood → star neighbourhood: count 3 self 1 … →
    running ship service → ship service: free 65 fuel 5 refuel 50 … →
    running pirate status and tags → pirate status: rank 2 clan 1 fear 0 … →
    running galaxy planet queries → galaxy queries: find 1 coalition 1 … →
    running space distances → space distances: ship 50 planet 100 … →
    running rank and pirate status → rank pirate: rank 0 next 100 … →
    running holes → holes: count 1 touching 1 x 1065 … →
    running ship orders → ship orders: takeoff 1 follow 6 … →
    running skills and stats → skills: acc 6 career 2 … →
    running planet advancement → planet advancement: high 1 … →
    running star transit list → star transit: count 2 … →
    running constellations → constellations: count 2 … →
    running truce → truce: first 0 second 0 link 1 →
    running talk and partners → talk partners: type 3 … →
    running game date → game date: 1 December 3301 →
    running text quest and state → text quest: count 1 state 1 →
    running quest locations → quest locations: count 2 first 1 →
    running hull fragility → hull fragility: suspect 94 … →
    running achievements and misc → misc: talk 0 home 7 … →
    running order advance → order advance: x 30 cleared 1 … →
    running game script → script: … → loading script definition →
    script definition: … → scanning script containers → 40 × script container →
    script containers: files 40 ok 40 → running mission scripts →
    объявленные переменные и 7 × `mission script:` / `mission script failed:` →
    mission scripts: files 7 ok 7 failed 0 → entering frame loop →
    exited cleanly`;
  - decode `40x704`, stride 160, 112 640 байт, FNV-1a `4023632054_3519354986` — совпадает с host/Vita3K;
  - 60 кадров, frame p50/p95 16 666/16 828 мкс, heap peak 6.94 МБ (пик разбора `Lang.dat`; кадровый heap 426 336 байт);
  - число строк CSV совпадает с `frames`.
- Комплект для физической Vita: `docs/vita-test-kit.md`; VPK и ZIP в
  `.local/vita-test/` (срез ресурсов) и `.local/vita-game-test/` (оба среза,
  пределы кадров и README).

### Прогон на физической Vita (2026-12-13)

Логи первого прогона с железа (`ux0:data/srhd/`, копия в
`/tmp/vita-hw-1/`, срез ресурсов — сборка `SRHD00001`, eboot
`bec207d5…`, побитово равен текущему `srhd_vita_slice.self`):

- **`srhd_vita_game` — PASS.** Полный маршрут прошёл на железе:
  `jump order target 51 refused 0 distance 11 reach 45 days 2` →
  `jump arrival origin 7 target 51 landed 1 turns 3` →
  `battle closed won 1 reward 1` → `save hash 0:963588481` =
  `load hash 0:963588481`. Хеши нового дерева совпали с эмулятором
  бит-в-бит; выход `exited cleanly after 1319 frames`.
- **`srhd_vita_slice` — perf в полосе, хвост лога не сошёлся.** `frames 1224`,
  frame p50/p95 **16 685/17 455 мкс**, GPU p50/p95 3 194/3 700 мкс,
  heap peak 6 972 016 байт; на пике CDRAM исчерпана (`cdram_free 0`), при
  shutdown освобождена полностью. Две причины несовпадения хвоста, обе
  устранимые повтором:
  1. комплект данных на карте был старый — без `DATA/FormLoadAB|FormLoadQuest|
     FormLoadRobot|FormMods` (арта кнопок), поэтому `ui button art: 7`
     вместо 11. Эти файлы берутся из GOG-пакетов `forms.pkg`/`ships.pkg`
     скриптом `package-vita-test.sh` только при заданном `PKG_EXTRACT`; в
     старом ZIP их не было. Комплект пересобран с извлечением (ZIP теперь
     85 файлов, SHA256 `94465324…`), новый ZIP положен на карту;
  2. `frames 1224 > 600` — лимит кадров срез отработал, но `START` был нажат
     позже, и лог содержит три прохода. Для verifier-а нужен один проход:
     не трогать консоль до окончания, собрать лог после `exited cleanly`.
- Что железо подтвердило по пунктам C1/C2: загрузка `.gxp`, present без
  ошибок GXM, GPU-метрики через `sceGxmNotificationRegion` работают на
  железе (p50/p95 3 194/3 700 мкс на кадр).

### Прогон 2 на физической Vita (2026-12-13, позже)

`frames 1560` (четыре прохода — снова `START` позже лимита), frame
p50/p95 **16 684/17 207 мкс**, GPU p50/p95 2 973/3 204 мкс, heap peak
6 972 016 Б, при выходе CDRAM свободна 85 983 232 Б (утечек нет). Хвост
лога снова с `ui button art: 7`: ZIP на карте был новый, но не
распакован — папок арта в `ux0:data/srhd/DATA` не было. Распакованы
вручную (все 77 файлов, включая `DATA/Ship/x0–x2.hai`, которые срез
читает только как файлы).

**Decode-путь на железе совпадает с эмулятором побитово**: дамп
декодированного GI (`srhd-slice-image.ppm`, 40×704) с карты имеет SHA256
`9a598cd3…` — тот же, что у дампа в Vita3K. Это первый пиксельный
элемент доказательства C1.

**Остаток C1 закрыт инструментально**: `srhd_vita_game` (VPK от
2026-12-13 09:13, SHA256 `c44d69de…`, положен на карту) после завершения
маршрута пишет первый нарисованный кадр в `ux0:data/srhd/srhd-game-frame.ppm`
и его FNV-1a в лог строкой `frame dump <frame> checksum <hi>:<lo>`.
Эталон эмулятора для текущей сборки — `3771390900:2943358995` (сцена
звезды, 960×544). Прогон на железе с этим VPK, давший тот же checksum,
закрывает C1 для CPU-кадра, который отдаётся в GXM; расхождение цветов
после этого указывало бы только на шейдеры/present.

### Прогон 3 на физической Vita (2026-12-13) — финальный

Оба verifier'а — **PASS на железе**. Логи с карты скопированы в
`/tmp/vita-hw-3/` (архив прогона).

`SRHD00002` (`verify_vita_game_run.py` → `PASS`):

```
frame dump 782 checksum 3771390900:2943358995
save hash 0:963588481 = load hash 0:963588481
jump order target 51 refused 0 distance 11 reach 45 days 2
jump arrival origin 7 target 51 landed 1 turns 3
battle closed won 1 reward 1
```

Кадр `srhd-game-frame.ppm` с железа — SHA256 `969910f8…`, **побитово
равен** дампу эмулятора. CPU-кадр, который отдаётся в GXM, на железе
идентичен эмулятору; расхождение цветов возможно только в шейдерах/present.

`SRHD00001` (`verify_vita_run.py` → `PASS`): `ui button art: 11`,
frame p50/p95 **16 685/17 305 мкс**, GPU p50/p95 3 034/3 270 мкс,
heap peak 6 972 016 Б, без ошибок. Лог содержит пять проходов (лимит
кадров срез отрабатывает, `START` нажимался позже); verifier проверен
на последнем полном проходе — для чистого PASS достаточно не трогать
консоль до `exited cleanly`.

## Открытые пункты

1. **C1 на железе** — **закрыто** (2026-12-13): CPU-кадр перед GXM побитово
   совпадает с эмулятором (`969910f8…`); decode-GI тоже (`9a598cd3…`).
2. **C2 на железе** — GPU-тайминг подтверждён на физической Vita
   (p50/p95 3 034/3 270 мкс на кадр, стабильные 60 FPS по p50 во всех
   трёх прогонах); остаются audio underruns и фиксированные
   firmware/частоты — вне рамок среза.
3. **PC-reference сверка** — реальные `.sav`/`.qmm`/`robotcomplate.dat` в этой среде
   не найдены; все тесты D синтетические. Оригинальный `okgf.dll` доступен как бинарник,
   но `mingw`-компилятора для вызова его экспортов нет — поведенческая сверка
   с DLL не выполнена.
4. **Играбельность** — `TGalaxy.NextDay`/`TStar.NextDay` портированы частично
   (D8); восстановление состояния между запусками проверено на синтетике (D9).
   Вертикальный срез 2026-12-13 покрывает маршрут New Game → карта → сцена →
   приказ → ход → бой → награда → save/load на эмуляторе и на железе, но
   рендер сцен, скрипты/ассеты и симуляция `matrixgame.dll` не портированы.
   Пакет D остаётся data-only контрактами, не игровым процессом.
5. **Поставка** — VPK, инструкция и комплект железа готовы. Ветка
   `main` (`31df969`, 178 коммитов поверх origin) запушена в форк
   `ing156/SpaceRangersHD_decomp` (прямой пуш в `pakompom` недоступен —
   учётка `ing156` не коллаборатор), открыт
   [PR #3](https://github.com/pakompom/SpaceRangersHD_decomp/pull/3).
6. **Срез на железе** — закрыт: оба verifier'а PASS на физической Vita.
   Бой идёт в демо-арене, потому что установленных данных `ABMap` в
   репозитории нет; HUD честно пишет `DEMO ARENA`.

## Следующие действия

1. Слить [PR #3](https://github.com/pakompom/SpaceRangersHD_decomp/pull/3)
   в `pakompom/SpaceRangersHD_decomp` — решение владельца репозитория.
   PR проверен: `mergeable: true`, конфликтов с `7948700` нет, на PR
   опубликована сводка верификации для ревью
   ([комментарий](https://github.com/pakompom/SpaceRangersHD_decomp/pull/3#issuecomment-7667878343)).
   Слить с этой машины нельзя: учётка `ing156` не имеет прав на пуш в
   upstream.
2. П.3 (достать reference-файлы/-windows toolchain) и только после этого
   считать порт принятым по полному игровому маршруту.
