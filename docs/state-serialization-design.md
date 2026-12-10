# Сериализация runtime-состояния script-fun

Проектный документ (read-only исследование, код не менялся). Задача — спроектировать,
как runtime-поля `script_fun::ScriptFunState` (добавленные в D24–D44) переживают
сохранение и загрузку, не ломая существующий бинарный формат `models::*` и `.sav`.
Новый файл — только этот.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source`; ссылки на порт — по
`port/cpp/...`. Все номера строк проверены по текущему дереву.

## 0. Резюме

- Сейчас сохраняется только «сырой» galaxy-поток (`galaxy::GalaxyState`), блок
  game-state (UI + сообщения + hold) и необязательный film-хвост. `ScriptFunState`
  не сериализуется **вообще**, и моста `models::* ↔ script_fun` в коде нет:
  `models::*` лишь повторяют формат записей оригинального `.sav` и используются
  только в тестах.
- `models::*` **нельзя** просто расширить новыми полями: их контракт — побайтовая
  совместимость с записями оригинального сейва (набор version-gate'ов вида
  `kCustomFactionVersion`), и они не описывают handle-граф script-fun, `HoleInfo`,
  `ConstellationInfo`, `ScriptItemObject` D30 и т.п.
- Предлагается **отдельная script-fun-секция внутри game-state** (sidecar-раздел,
  не отдельный файл), с версией секции и length-prefix, вставляемая перед
  непрозрачным `galaxy_bytes`. Глобальная версия `.sav` поднимается один раз
  (167 → 168); galaxy-тело остаётся версии 167.
- Handle-идентичность восстанавливается из таблицы `objects` (порядок = handle),
  а не из отдельных полей `handle`; freed-элементы не компактятся.
- Первый срез: каркас секции + глобалы + `objects` + `ShipInfo`/`PlanetInfo`/
  `StarInfo`/`HoleInfo`/`ConstellationInfo`/`ScriptItemInfo`/`ScriptPlaceInfo` и
  ядро `ScriptItemObject` (D24–D26). Богатая матрица D30 и периферия
  (эфиры/события/новости/оверрайды/склад/движущиеся дропы) откладываются.

## 1. Что уже сериализуется сегодня

### 1.1 Конверт `.sav`

Файл (`port/cpp/src/game/save_load.cpp`):

1. 8 UTF-16Z-строк заголовка; проверяются `RSG`, `EZ` и диапазон версии
   (`save_load.cpp:133-150`), поле версии — `header.fields[1]` (`v167`).
2. Два preview-блока с `i32`-длиной (`save_load.cpp:309-310`).
3. Envelope 12 байт: `crc32`, `xor_seed`, `payload_size` (`save_load.cpp:157-187`).
4. XOR-зашифрованный zlib-поток game-state (`save_load.cpp:321-336`).
5. Film-блок (zlib, count + записи) до конца файла (`save_load.cpp:338-341`,
   `235-294`).

Константы: `kCurrentSaveVersion = 167`, `kMinimumLoadableSaveVersion = 44`
(`port/cpp/include/srhd/game/save_load.hpp:12-13`). Те же числа продублированы в
`galaxy_state.hpp:10-11`.

### 1.2 `save_state::GameStateBlock`

`port/cpp/include/srhd/game/save_state/save_state.hpp:63-69`:

- `UiState` — ровно 28 байт (`save_state.cpp:65-100`);
- `std::vector<PersistentPlayerMessage>` — count `i32` + записи;
- `std::vector<HoldEntry>` — `u16 count` + по 6 байт (`save_state.cpp:150-180`);
- `std::vector<std::uint8_t> galaxy_bytes` — **непрозрачный остаток**:
  `read_game_state` читает его как `read_remaining(...)` (`save_state.cpp:212`).

`runtime::GalaxyRuntime::save()/load()` кладёт туда `galaxy::write_galaxy`
(`port/cpp/src/game/runtime/galaxy_runtime.cpp:195-212,214-256`), а хвост
turn/star-состояния — в film-блок (`galaxy_runtime.cpp:114-128,208-210`).

### 1.3 `galaxy::GalaxyState`

`port/cpp/src/game/galaxy/galaxy_serialization.cpp`:

- пишет только скаляры галактики и **счётчики** сущностей
  (`constellation_count`, `star_count`, `hole_count`, `planet_count`, …),
  но не сами записи звёзд/планет/дыр/созвездий (`:100-209`);
- читатель требует `version == 167` (`:14-25`), затем проверяет отсутствие
  trailing bytes (`:433-436`);
- модель полей — `port/cpp/include/srhd/game/galaxy/galaxy_state.hpp:62-142`.

То есть galaxy-поток уже содержит `current_turn`, `random_state`,
`pirate_win_type/turn`, `coalition_defeated_turn`,
`pending_player_follow_target_id`, `next_ship_id`, `next_item_id`,
`blazer/keller/terron`-поля, `constellation_count`, `hole_count`, `star_count`,
`planet_count` — часть из них дублирует `ScriptFunState`.

### 1.4 `models::*`

Точные кодеки записей оригинального сейва, с version-gate'ами:

- `Item` — `item.cpp:12-17,45-88`;
- `Hull` — `hull.cpp:12-19,40-113`;
- `Ship` — `ship.cpp:13-22,82-174`;
- `Planet` — `planet.cpp:14-19,39-278`.

Они **не используются** в save/load-пути (grep по `read_ship|write_ship|read_planet|…`
вне `src/game/models/` находит только тесты), не связаны с `save_state`/`galaxy`,
и не имеют парсера для `TStar`/`THole`/`TConstellation`.

### 1.5 `ScriptFunState` — не сериализуется, моста нет

`ScriptFunState` определён в `port/cpp/include/srhd/game/script_fun/script_fun.hpp:672-888`.
Grep по `models::Ship|models::Planet|…` в `script_fun`-коде пуст; grep по
`script_fun` вне самого модуля находит только `tools/srhd_vita_slice.cpp` и тесты.
Сериализатора нет.

## 2. Инвентаризация полей `ScriptFunState`

Категории:

- **M** — must-serialize: без него round-trip меняет наблюдаемое поведение скриптов.
- **T** — transient: сессионный/UI-вывод, можно не сохранять.
- **H** — host-seeded (config/generation): заполняется из `CFG`/таблиц/генератора,
  не пишется в сейв.
- **D** — derived: вычисляется при загрузке из других полей.

### 2.1 Глобалы `ScriptFunState` (`script_fun.hpp:672-824`)

| Поле | Стр. | Кат. | Замечание |
|---|---:|---|---|
| `turn` | 674 | M | `SF_Turn`; отдельно от `current_turn` (см. §6, дубли) |
| `ships/planets/stars/holes/constellations` | 675-681 | M | порядок = id = handle-пространство |
| `objects` | 686 | M | таблица handle'ов; порядок критичен |
| `items` | 687 | M | `ScriptItemInfo` |
| `item_objects` | 690 | M | `ScriptItemObject`, включая `freed` |
| `places` | 691 | M | |
| `storage` | 695 | M | `StorageEntry` |
| `group_ships` | 696 | M | хранит **handle** (`script_fun.cpp:2470`), комментарий на `:696` устарел |
| `tips` | 697 | D/H | в UI-сейве есть `UiState::shown_player_tips`; маппится |
| `sounds` | 698 | T | очередь звуков текущего кадра |
| `dialog_log` | 699 | T | транскрипт активного диалога |
| `player_ship` | 700 | M | handle, 0 = nil |
| `ethers` | 702 | M | `SF_Ether*` |
| `galaxy_events` | 703 | M | `GalaxyEvent*` |
| `planet_news` | 704 | M | `AddPlanetNews` |
| `dialog_overrides` | 705 | M | `AddDialogOverride` |
| `calls` | 711 | T | только для `CallCount`/диагностики |
| `domiks_defeated` | 713 | M | прогресс |
| `dialog_index` | 714 | T | сессия диалога |
| `current_dialog` | 715 | T | сессия диалога |
| `current_state` | 716 | T | сессия диалога |
| `skip_greeting` | 717 | T | сессионный флаг |
| `goods_market` | 729 | H | жёстко зашитые строки `aConst.pas` |
| `goods_names` | 734 | H | статическая таблица |
| `ship_type_names` | 737 | H | заполняется вызывающим |
| `micro_module_templates` | 745 | H | из `Lang.dat` |
| `weapon_templates` | 751 | H | из `Lang.dat` |
| `ruins_proxy` | 755 | M | `GetPlayer.RuinsProxy` |
| `ruins_saved_docked_to` | 756 | M | `RuinsSavedDockedTo` |
| `goods_event_duration_factor` | 758 | H | difficulty-tuning |
| `next_ship_id` | 764 | M | счётчик идентичности (не «derived», чтобы не переиспользовать id) |
| `next_planet_id` | 765 | M | то же |
| `main_pirate_planet` | 766 | M | |
| `coalition_defeated_turn` | 767 | M | дубль galaxy (`galaxy_state.hpp:124`) |
| `random_state` | 768 | M | продолжение RNG |
| `current_turn` | 772 | M | дубль galaxy (`galaxy_state.hpp:90`) |
| `player_race` | 773 | M | `GetPlayer.PilotRace` |
| `robot_support/scan_locked/talk_locked/no_jump` | 774-777 | M | |
| `galaxy_tech_level` | 782 | M | нет в `GalaxyState`, есть в turn-state |
| `pending_dock_dialogue` | 785 | M | `PendingDockDialogue` |
| `pirate_clan_count/pirate_count` | 790-791 | M | дубль galaxy |
| `pirate_clan_real` | 796 | M | `TPlayer.PirateClanReal` |
| `in_prison` | 799 | M | |
| `pirate_win_type/pirate_win_turn` | 800-801 | M | дубль galaxy |
| `game_end_reason` | 805 | M | `GameEndReason` |
| `requested_screen` | 806 | M | one-shot UI-запрос (27/31); по заданию сохраняем |
| `about_return_to_scores` | 807 | M | endgame-экран |
| `pending_player_follow_target` | 808 | M | дубль galaxy (`pending_player_follow_target_id`) |
| `black_hole_kill_count/hyperspace_kill_count` | 810-811 | M | `ShipStatistic` kinds 7/8 |
| `blazer_*`, `keller_*`, `terron_*` | 816-824 | M | дубли полей galaxy |

### 2.2 `ShipInfo` (`script_fun.hpp:367-512`)

| Группа | Стр. | Кат. |
|---|---|---:|
| `id`, `name` | 368,370 | M |
| `handle` | 369 | **D** — из позиции в `objects` |
| `group`, `money`, `star`, `planet`, `in_space`, `destroyed` | 371-376 | M |
| `type_name`, `cargo`, `fuel`, `fuel_capacity`, `hull_points`, `hull_weight`, `landing_target`, `landing_absolute` | 384-391 | M |
| `order`, `order_target`, `order_data`, `order_destination_x/y`, `order_absolute` | 395-400 | M |
| `cargo_goods[8]`, `shop_goods[8]`, `type_id`, `docked_to`, `random_state`, `targeting_restriction`, `is_ruins` | 410-417 | M |
| `program_counts` | 429 | M |
| `in_hyperspace`, `in_script`, `absolute_script_order`, `partner`, `partnership_days`, `pirate_rank` | 430-435 | M |
| `ranger_relations` | 436 | M |
| `rank`, `rank_points`, `pirate_rank_points`, `pirate_type`, `prison_term_remaining` | 438-442 | M |
| `base_skills[6]`, `career_status[3]` | 446-447 | M |
| счётчики убийств, `trade_loss_balance`, `contraband_profit` | 448-456 | M |
| `creation_turn`, `home_planet` | 457-458 | M |
| `no_drop/no_scan/no_talk/in_fear` | 459-462 | M |
| `pilot_race`, `no_landing`, `x`, `y`, `galaxy_id`, `destroy_queued`, `graph_name`, `script_chameleon` | 464-471 | M |
| `enemy_ship`, `owner`, `speed` | 481-483 | M (см. ниже) |
| `stat_bonus[43]` | 489 | M |
| `inventory`, `artefacts`, `equipped_hull`, `equipment_shop` | 503-511 | M (handle'ы) |

`speed` в оригинале derived (`RefreshDerivedStats`), но порт его не пересчитывает
(комментарий `:478-483`) — поэтому сохраняем. `handle` не пишем (§3.7).
`order_target`, `partner`, `enemy_ship`, `home_planet`, элементы `inventory/
artefacts/equipment_shop` — handle'ы, пишутся как `u32`.

### 2.3 `PlanetInfo` (`script_fun.hpp:517-558`)

| Поле | Стр. | Кат. |
|---|---:|---|
| `id`, `name` | 518,520 | M |
| `handle` | 519 | **D** |
| `goods[8]` | 521 | M |
| `star`, `owner`, `galaxy_id` | 526-528 | M |
| `ranger_relations` | 529 | M |
| `race` | 536 | M |
| `coalition_owned` | 537 | **D** — `TPlanet.UpdateOwnerFlags` из `owner` (маска `k_planet_owner_mask_coalition`, `:271`) |
| `no_landing` | 538 | M |
| `invention_levels[20]` | 541 | M (int32, не uint8 как в модели) |
| `economy` | 542 | M |
| `orbit_radius`, `orbit_angle_degrees`, `orbital_velocity` | 546-548 | M (double) |
| `surface_items`, `equipment_shop` | 556-557 | M (handle'ы) |

`coalition_owned` можно не писать и пересчитать; но безопаснее писать и валидировать.
В `models::Planet` `invention_levels` — `uint8[20]`, а в runtime — `int32[20]`
(`planet.hpp:68` против `script_fun.hpp:541`) — прямое переиспользование модели
потеряет диапазон.

### 2.4 `StarInfo` (`script_fun.hpp:572-605`)

`id`, `name` (573,575) — M; `handle` (574) — D; `x`, `y` (576-577) — M;
`items` (581), `moving_items` (583) — M; `control_faction` (594), `no_come_kling`
(595), `battle` (596), `custom_faction` (601), `random_state` (603) — M;
`constellation` (604) — M (handle созвездия, 0 = none).

`TStar.Planets` намеренно не хранится — связь идёт через `PlanetInfo::star`
(`:588-593`), сохраняется через планеты.

### 2.5 `HoleInfo` / `ConstellationInfo`

`HoleInfo` (`script_fun.hpp:611-623`): `id` M; `handle` D; `star1/star2` (handle'ы,
0 = nil) M; `position1_x/y`, `position2_x/y` (float) M; `created_turn`, `hole_type`,
`arcade_map_name` M. Ни одно поле не transient.

`ConstellationInfo` (`script_fun.hpp:628-636`): `id` M; `handle` D; `name`, `visible`
M; `stars`, `adjacent` (handle'ы) M; `home_distance_tier` M. Членство/смежность
host-seeded генерацией (`:625-627`), но после создания скрипты их меняют
(`visible`, `AssignStarToConstellation`), поэтому список надо сохранять, а не
перегенерировать.

### 2.6 `ScriptItemObject` и прочие записи

`ScriptItemObject` (`script_fun.hpp:276-353`) — **всё M**, кроме `handle` (278, D):
`id`, `cls`, `item_type`, `config_name`, `script_item`, `owner`, `subrace`,
`weight`, `cost`, `level`, `quantity`, `natural`, `hull_points`, `hull_type`,
`hull_series`, `micro_module_index`, `satellite_type`, `destroy_flag`,
`water/land/hill_exploration`, `pirate_built`, `broken`, `condition_percent`,
`no_drop_flag`, `equipped_flag`, `assigned_slot`, `special_module_index`,
`detail_improvement`, `armor`, `capacity`, `engine_speed`, `jump_range`,
`radar_range`, `scan_power`, `repair_points`, `pickup_power`, `hook_range`,
`min/max_pull_speed`, `damage_factor` (double), `max_damage`, `weapon_range`,
`ammo_capacity`, `custom_faction` (UTF-8!), `extra_specials`, `position_x/y`,
`freed` (сохранять, чтобы handle'ы не «съезжали»).

`ScriptItemInfo` (89-97), `ScriptObject` (78-83), `ScriptPlaceInfo` (357-362),
`MovingDropItem` (563-567), `StorageEntry` (664-667), `EtherEntry` (640-644),
`GalaxyEventEntry` (647-651), `DialogOverride` (654-658) — все M.
`ScriptObject::handle` отсутствует (это и есть индекс), `ScriptObject` —
авторитет порядка handle'ов.

### 2.7 Итог по категориям

- **H (не писать):** `goods_market`, `goods_names`, `ship_type_names`,
  `micro_module_templates`, `weapon_templates`, `goods_event_duration_factor`.
- **T (не писать):** `calls`, `sounds`, `dialog_log`, `dialog_index`,
  `current_dialog`, `current_state`, `skip_greeting`; `tips` — через `UiState`.
- **D (не писать, пересчитать):** все `handle`-поля; `planet.coalition_owned`;
  `group` можно пересчитать из `group_ships`, но проще писать и валидировать.
- Остальное — **M**.

## 3. Предлагаемый подход

### 3.1 Почему sidecar-секция, а не расширение `models::*`

1. `models::*` — воспроизведение **оригинальных** записей `.sav` (`aItem/aShip/
   aPlanet.pas`), с version-gate'ами. Запись в них новых полей либо сломает
   побайтовую совместимость с оригиналом, либо потребует «фейковой» версии,
   которой в оригинале нет.
2. `models::*` не покрывают handle-граф script-fun (`objects`, handle'ы,
   `item_objects`, `holes`, `constellations`, `places`) и большую часть
   `ScriptItemObject` D30.
3. `models::Ship/Planet` хранят **полные** вложенные предметы
   (`ShipInventoryItem`/`PlanetSurfaceLootEntry`), тогда как runtime хранит
   **handle'ы** в общий `item_objects`. Прямой маппинг потребовал бы дублировать
   предметы и терять идентичность.

Вывод: `models::*` не трогаем (байты не меняются), а состояние script-fun
кладём отдельной секцией. В будущем возможна унификация («одна entity-модель»),
но это отдельный шаг.

### 3.2 Раскладка game-state (v168)

`read_game_state` сейчас читает galaxy как остаток (`save_state.cpp:212`).
Чтобы не менять смысл остатка, секцию script-fun вставляем **перед** galaxy:

```
GameStateBlock (v <= 167, обратная совместимость):
  UiState (28)
  i32 message_count ; messages...
  hold...
  galaxy_bytes = remainder

GameStateBlock (v >= 168):
  UiState (28)
  i32 message_count ; messages...
  hold...
  u32 script_fun_length          // NEW
  script_fun_section[length]     // NEW
  galaxy_bytes = remainder
```

- Reader для `version < 168` работает по-старому (нет script-fun префикса).
- Reader для `version >= 168` читает `u32` длину, ровно `length` байт секции,
  затем galaxy = остаток.
- `save_state::GameStateBlock` получает поле `std::vector<std::uint8_t>
  script_fun_bytes` (по аналогии с `galaxy_bytes`), но длина пишется явно.
- `runtime::GalaxyRuntime::load()` должен передавать в `read_game_state`
  **фактическую** версию из заголовка (`extract_save_version`), а не
  `kCurrentSaveVersion` (`galaxy_runtime.cpp:219`).
- Writer всегда пишет v168. `GalaxyState` внутри остаётся версии 167 (его формат
  не меняется), поэтому galaxy-читатель либо принимает `44..168`, либо получает
  отдельную константу версии тела (рекомендуется `kGalaxyStateVersion = 167` и
  передавать её явно; см. §6).

Отдельный внешний `.txt`-sidecar (как `sidecar_file_name`, `save_manager.cpp:163-165`)
**не** рекомендуется: ломает «один `.sav` = одно состояние» и легко рассинхронизируется.

### 3.3 Формат script-fun-секции

Префикс секции:

```
script_fun_section :=
  u32 format_version              // = 1
  u32 payload_length              // байт после этого поля (для skip)
  ...тело...
```

`payload_length` позволяет будущему читателю/скрипту пропустить секцию целиком,
если `format_version` новее поддерживаемого (политика — §3.6).

Тело — в фиксированном порядке, счётчики `u16` (кап `kMaxEntityCount = 10000`,
как в galaxy/models), строки — `add_wide_string_z` (UTF-16LE + `0x0000`,
`byte_buffer.cpp:181-186`), bool — 1 байт, `i32/u32/f32/f64` — LE
(`byte_buffer.cpp:141-174`).

Порядок (каждый список — count + элементы в порядке вектора):

```
globals (скаляры ScriptFunState, §2.1 M-поля)
u16 object_count ;        ScriptObject × N   // авторитет handle'ов
u16 ship_count ;          ShipInfo × N
u16 planet_count ;        PlanetInfo × N
u16 star_count ;          StarInfo × N
u16 script_item_count ;   ScriptItemInfo × N
u16 item_object_count ;   ScriptItemObject × N
u16 place_count ;         ScriptPlaceInfo × N
u16 hole_count ;          HoleInfo × N
u16 constellation_count ; ConstellationInfo × N
u16 storage_count ;       StorageEntry × N
u16 group_ship_count ;    i32 × N            // значения = handle
u16 ether_count ;         EtherEntry × N
u16 galaxy_event_count ;  GalaxyEventEntry × N
u16 planet_news_count ;   u16z × N
u16 dialog_override_count ; DialogOverride × N
u16 tips_count ;          u8 × N             // опционально; можно из UiState
```

`ScriptObject`: `u8 kind`, `u32 id`, `u16z name`, `u16z short_name`.
`ShipInfo`: скаляры в порядке §2.2, затем `u16 program_count + i32[]`,
`u16 ranger_relation_count + i32[]`, `cargo_goods[8]`, `shop_goods[8]`,
`u16 inventory_count + u32[]`, `u16 artefacts_count + u32[]`,
`u16 equipment_shop_count + u32[]`, `u32 equipped_hull`,
`base_skills[6] u8`, `career_status[3] u8`, `stat_bonus[43] i32`.
`PlanetInfo`: скаляры §2.3, `goods[8]`, `invention_levels[20] i32`,
`u16 ranger_relation_count + i32[]`, `u16 surface_item_count + u32[]`,
`u16 equipment_shop_count + u32[]`.
`StarInfo`: §2.4, `u16 items_count + u32[]`,
`u16 moving_items_count + (u32,u32,f32,f32)[]`.
`ScriptItemObject`: §2.6, `u16 extra_special_count + (i32,i32)[]`;
`custom_faction` — length-prefixed UTF-8 (см. §3.8).

`freed`-записи `ScriptItemObject` пишутся как обычные: компактить нельзя, иначе
меняются handle'ы.

### 3.4 Как писать `HoleInfo` / `ConstellationInfo`

Оба списка пишутся целиком, в порядке `state.holes` / `state.constellations`
(это и есть `id = index+1`, `script_fun.cpp:2321-2330,2369-2396`):

```
hole := u32 star1, u32 star2, f32 pos1x, f32 pos1y,
        f32 pos2x, f32 pos2y, i32 created_turn, i32 hole_type,
        u16z arcade_map_name          // id и handle не пишем
constellation := u16z name, bool visible,
        u16 stars_count + u32[] handles,
        u16 adjacent_count + u32[] handles,
        u8 home_distance_tier          // id и handle не пишем
```

Почему так:
- `star1/star2/stars/adjacent` — уже скриптовые handle'ы; после восстановления
  таблицы `objects` они валидны без ремапа.
- `id` восстанавливается как `index+1`; отдельно писать не нужно.
- Взаимность `StarInfo::constellation ↔ ConstellationInfo::stars` восстанавливается
  из обеих сторон; при загрузке нужно валидировать согласованность (или
  пересобрать `stars` из `StarInfo`, что менее надёжно, т.к. `AssignStar`
  добавляет только в одну сторону — `script_fun.cpp:2381-2393`).

### 3.5 Как писать order/skill/stat-поля

- `order` — `i32` (в runtime `std::int32_t`, `script_fun.hpp:395`; значения —
  `simulation::ShipOrder`, `types.hpp:18-27`), не `u8`, чтобы не терять
  «любой байт», который `ShipOrder` умеет писать.
- `order_target` — `u32` handle, `0 = nil`; `order_data` — `u32`.
- `base_skills[6]`, `career_status[3]` — фиксированные `u8`-массивы, без count.
- `stat_bonus[43]` — ровно `config::kEquipmentBonusKindCount = 43`
  (`micro_module.hpp:16`) `i32`-значений, плотно; разреженность не нужна
  (комментарий `script_fun.hpp:485-489`).
- `ranger_relations`, `program_counts` — `u16 count + i32[]`.
- `cargo_goods[8]`/`shop_goods[8]` — фиксированные массивы 8, как в моделях.

### 3.6 Версионирование

Двухуровневое:

1. **Глобальная версия `.sav`** — один bump `167 → 168` (обе константы:
   `save_load.hpp:12` и `galaxy_state.hpp:10`; лучше свести к одной). Это
   включает наличие script-fun-секции.
2. **Версия секции** `format_version` — растёт при добавлении полей внутри
   секции. Новые поля добавляются **в конец** соответствующих записей, гейтятся
   `format_version >= N`; старые читатели секции N-1 смогут либо отвергнуть
   (`format_version` новее — `ScriptFunFormatError`), либо, если
   `payload_length` известен, пропустить секцию и продолжить без script-fun
   (деградация). Рекомендуется **строгий отказ** для game-сейва и
   «пропустить секцию» только для диагностического preview.

Нельзя менять порядок/типы уже выпущенных полей; только append.

### 3.7 Восстановление идентичности handle

1. Читаем `objects` в том же порядке; `handle = index+1`.
2. Читаем per-kind векторы; на загрузке для каждого `objects[i]` проверяем, что
   `kind` совпадает и `id == index_в_своём_векторе + 1`, и что `name` совпадает
   (или перезаписываем имя из записи).
3. `handle`-поля записей **не читаем из файла** — они derived. Это исключает
   рассинхронизацию и уменьшает объём.
4. Проверяем, что `objects.size() == ships+planets+stars+items+item_objects+
   holes+constellations` (учитывая, что `kPhysicalItem` и `kItem` — разные виды,
   поэтому считать по kind).
5. Cross-reference (order_target, partner, enemy_ship, home_planet,
   star.constellation, constellation.stars/adjacent, inventory/artefacts/
   equipment_shop/surface_items/storage.item/location) — все `u32` handle;
   `0` = nil. Политика для «висячих» ссылок: отклонить сейв
   (`ScriptFunFormatError`) — согласуется со строгостью galaxy-reader
   (`galaxy_serialization.cpp:433-436`).

### 3.8 Строки, float/double, счётчики

- `std::u16string` → `add_wide_string_z`; лимит `kMaxWideStringUnits = 4096`,
  запрет встроенного `\0` (как `require_wide_string`,
  `galaxy_serialization.cpp:36-44`).
- `ScriptItemObject::custom_faction` — `std::string` UTF-8
  (`script_fun.hpp:336-339`) — **не** конвертировать в UTF-16 без нужды:
  писать length-prefixed UTF-8 (`u16/u32 len + bytes`), чтобы побайтово
  сохранить сравнения с шаблонными `AllowedCustomHullFactions`.
- `orbit_*`, `damage_factor` — `double`; писать `f64` (`add_f64`,
  `byte_buffer.cpp:164-170`). В оригинале это `Single` — при обмене с реальным
  `.sav` будет расхождение точности; в портовом сейве f64 корректен для
  round-trip.
- Счётчики — `u16` + кап 10000 (как `kMaxEntityCount`), кроме счётчиков
  `next_*_id`, которые `u32`.
- Signed-поля (`star`, `planet`, `landing_target`, `hole_type`, `economy`,
  `ring`-подобные) — `i32`, не `u32`; значения `-1` и `0` различаются.

## 4. Рекомендованный первый срез и что отложить

### Первый срез (минимальный значимый round-trip)

«Значимый» = скрипт после `save → load` видит те же объекты, те же handle'ы и
те же поля, которые D24–D44 читают в игровом цикле.

1. Каркас: bump `.sav` до 168, `u32 script_fun_length` перед `galaxy_bytes`,
   `GameStateBlock::script_fun_bytes`, `format_version`/`payload_length`.
2. Глобалы §2.1 (M), включая `turn`, `random_state`, `current_turn`,
   `player_ship`, `next_ship_id`, `next_planet_id`, `requested_screen`,
   `game_end_reason`, `pending_player_follow_target`, `pirate_*`, Blazer/Keller/
   Terron.
3. `objects`, `ships`, `planets`, `stars` (§2.2–2.4, полные).
4. `holes`, `constellations` (§2.5) — нет в `models::*`, поэтому обязательны.
5. `ScriptItemInfo`, `ScriptPlaceInfo`, `MovingDropItem`.
6. `ScriptItemObject` — ядро D24–D26 (`id/cls/item_type/config_name/script_item/
   owner/subrace/weight/cost/level/quantity/natural/hull_points/hull_type/
   hull_series/micro_module_index/satellite_type/destroy_flag/pirate_built/
   broken/condition_percent/no_drop_flag/equipped_flag/assigned_slot/
   position_x/y/freed`). Матрицу D30 (`armor`,`capacity`,…,`extra_specials`)
   можно отложить в `format_version 2`, **но** тогда нужно явно решить, что
   сейв между «установкой микромодуля» и загрузкой потеряет бонусы — поэтому
   лучше включить D30 в тот же срез, если объём не критичен.

### Отложить

- `ethers`, `galaxy_events`, `planet_news`, `dialog_overrides` — дёшево, но
  отдельный слой (сообщения/UI).
- `storage`, `group_ships`, `tips` — можно во второй срез (ремап `tips` из
  `UiState`).
- `sounds`, `dialog_log`, `dialog_*`, `skip_greeting`, `calls` — не сохранять.
- `micro_module_templates`/`weapon_templates`/`goods_*` — host-seeded (§2.7).

## 5. План тестов и интеграция

### 5.1 Round-trip property-тесты

Новый тест в стиле репозитория (plain `check`, как
`tests/game/save_state/save_state_tests.cpp`), например
`tests/game/script_fun/script_fun_serialization_tests.cpp`:

1. **Полный round-trip:** заполнить `ScriptFunState` всеми полями (включая
   границы: `u32` max, `-1`, пустые и не-ASCII UTF-16 строки, `freed` элемент,
   `extra_specials`, 20 уровней науки, 43 бонуса) → `write_script_fun` →
   `read_script_fun` → сравнение поле-в-поле.
2. **Каноничность:** `write → read → write` даёт те же байты; два прогона
   `write` идемпотентны.
3. **Handle-идентичность:** после round-trip `ObjectAt(h)` даёт тот же
   `kind/id`, `ShipFor(order_target)`, `HoleFor`, `ConstellationFor` резолвятся.
4. **Cross-links:** `constellation.stars` ↔ `star.constellation`,
   `inventory`/`artefacts`/`equipment_shop`/`surface_items` резолвятся в те же
   `item_objects`.
5. **Секция в game-state:** `write_game_state`/`read_game_state` v168
   сохраняют `script_fun_bytes` и `galaxy_bytes`; v167-блок читается без секции.
6. **Runtime:** `GalaxyRuntime::save → load` (после интеграции) сохраняет и
   galaxy, и script-fun; `state_hash` можно расширить script-fun-байтами.

### 5.2 Негативные тесты

- Усечение на каждом смещении → `ScriptFunFormatError`/`SaveFormatError`, без
  падения (цикл по длинам, как `truncated()` в `models_tests.cpp`).
- Count > 10000 → отказ.
- Строка длиннее 4096 / со встроенным `\0` → отказ.
- `format_version` новее поддерживаемого → отказ (или корректный skip).
- Висячий handle (`order_target` вне `objects`) → отказ.
- Рассинхрон `objects` и per-kind векторов (`id`, `kind`, `name`) → отказ.

### 5.3 Интеграционный чеклист

- CMake: новый tарг (или расширить `srhd_game_save_state`) + `add_test`
  (образец — `CMakeLists.txt:299-317,440-446`); не забыть `-Wall -Wextra
  -Wpedantic`.
- `srhd_game_script_fun` (`CMakeLists.txt:209-215`) не линкует `srhd_game_models`;
  если сериализатор живёт в `save_state`, нужна зависимость
  `script_fun → save_state` или наоборот — выбрать направление без цикла
  (рекомендуется `script_fun`-сериализатор в `srhd_game_script_fun`, а
  `save_state` хранит только непрозрачные байты).
- Bump версии: `save_load.hpp:12` **и** `galaxy_state.hpp:10`; обновить
  `check_galaxy_version` (`galaxy_serialization.cpp:14-25`), чтобы 168 не
  отвергался (или передавать фиксированную galaxy-версию 167).
- `read_game_state` в `galaxy_runtime.cpp:219` — передавать версию из заголовка.
- `models::detail::validate_version` (`detail/version.hpp:10-15`) после bump
  начнёт принимать 168 — проверить, что это ок (формат записей не менялся).
- Совместимость: реальный `.sav` v167 грузится по старой ветке; портовый v168
  оригиналом не читается (ожидаемо).
- Обновить `state_hash` (`galaxy_runtime.cpp:258-268`), если script-fun входит в
  критерий детерминизма.
- `git diff --check`; host `ctest`; Vita-сборка.

## 6. Риски

1. **Ломка существующих сейвов.** Главный риск. Обязательны: ветка `version <
   168` без секции; передача фактической версии в `read_game_state`; согласование
   `kCurrentSaveVersion` в двух заголовках; galaxy-check не должен отвергать 168.
2. **Порядок полей / версии.** Только append; нельзя переставлять уже выпущенные
   поля. `format_version` секции локализует будущие изменения, но при ошибке
   версии читатель может «съесть» не те байты — обязательны `payload_length` и
   строгая проверка trailing bytes (как в galaxy).
3. **Wide strings.** UTF-16LE + `0x0000`; запрет встроенного нуля; лимит 4096;
   `custom_faction` — UTF-8, нельзя терять байты конвертацией; возможны
   не-ASCII имена (`Итем` в тестах моделей).
4. **Unordered data.** Порядок `objects` = handle'ы = идентичность. `std::vector`
   order сохраняется как есть; `unordered_map`/сортировки при записи запрещены.
   `extra_specials`, `constellation.stars/adjacent` — сохранять порядок вставки.
5. **Generation-vs-save duplication.** `current_turn`, `random_state`,
   `pirate_win_type/turn`, `coalition_defeated_turn`,
   `pending_player_follow_target`, `next_ship_id`, `next_planet_id`,
   `blazer/keller/terron`, `star/planet/hole/constellation_count` есть и в
   `galaxy::GalaxyState`; `base_skills` — ещё и в `save_manager::PlayerCore`
   (`save_manager.cpp:250-259`). Нужен один источник истины и reconcile при
   загрузке, иначе рассинхрон. Рекомендуется: script-fun-секция авторитетна для
   runtime, galaxy-скаляры сверяются/перезаписываются, конфликт → отказ.
6. **Дублирование сущностей** `ShipInfo` ↔ `models::Ship` ↔ galaxy-конты:
   сегодня в save-путь пишется только script-fun, но при будущей унификации
   легко записать дважды. Держать `models::*` вне save-пути до отдельного решения.
7. **Точность double.** `orbit_*`/`damage_factor` — `double` против `Single` в
   оригинале; портовый сейв корректен, обмен с оригиналом — нет.
8. **`group_ships` семантика.** Код хранит **handle** (`script_fun.cpp:2470`), а
   комментарий заголовка (`:696`) говорит «ship id». Сериализовать как handle и
   исправить комментарий; иначе легко получить сдвиг на единицу.
9. **`freed` items.** Компактизация при загрузке сломает handle'ы; писать и
   читать все записи, `freed` — просто флаг.
10. **Версия-константы.** Две копии `kCurrentSaveVersion` уже расходятся по
    смыслу (save vs galaxy-body); при bump легко забыть одну.

## 7. Открытые вопросы

1. Нужно ли сохранять `requested_screen`, `about_return_to_scores` и
   `game_end_reason` (one-shot UI), или достаточно `game_end_reason`? В задании
   перечислены как важные — по умолчанию сохраняем все.
2. Диалоговая сессия (`current_dialog`, `current_state`, `dialog_index`,
   `skip_greeting`) — transient или сохраняемая? Автосейв в оригинале обычно не
   ловится посреди диалога, но это надо подтвердить по `aSaveLoad.pas`.
3. `tips` — писать отдельно или выводить из `UiState::shown_player_tips`
   (`save_state.hpp:25`)? Сейчас в UI это `u32`-битмаска, а в script-fun —
   `vector<uint8_t>`; маппинг может быть неполным для >32 подсказок.
4. Единый источник истины для дублирующихся galaxy-полей: script-fun пишет и
   сверяет, или galaxy остаётся авторитетным? Рекомендация — script-fun
   авторитетен для runtime, galaxy синхронизируется.
5. Нужна ли обратная загрузка script-fun-секции в «диагностическом» режиме
   (skip неизвестной версии) или всегда строгий отказ?
6. Сводить ли `kCurrentSaveVersion` (save_load) и `kGalaxyStateVersion`
   (galaxy body) в одну константу или разнести намеренно?

## 8. Ссылки

- `port/cpp/include/srhd/game/script_fun/script_fun.hpp:78-353,357-362,367-512,
  517-558,563-667,672-824`
- `port/cpp/include/srhd/game/save_load.hpp:12-13`
- `port/cpp/include/srhd/game/save_state/save_state.hpp:63-69`
- `port/cpp/src/game/save_state/save_state.cpp:182-215`
- `port/cpp/include/srhd/game/galaxy/galaxy_state.hpp:10-11,62-142`
- `port/cpp/src/game/galaxy/galaxy_serialization.cpp:14-25,100-209,330-438`
- `port/cpp/src/game/models/{item,hull,ship,planet}.cpp`
- `port/cpp/src/game/runtime/galaxy_runtime.cpp:195-268`
- `port/cpp/src/game/script_fun/script_fun.cpp:2144-2490`
- `port/cpp/src/game/save_manager/save_manager.cpp:250-282`
- `port/cpp/include/srhd/game/config/micro_module.hpp:16`
- `port/cpp/include/srhd/game/simulation/types.hpp:18-27`
