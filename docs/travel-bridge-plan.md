# Мост приказов: подключение `srhd_game_travel` к порту (план)

Проектный документ (read-only исследование, код порта не менялся). Задача —
пошагово подключить уже готовый и протестированный модуль `srhd_game_travel` к
порту так, чтобы привязки приказов (`Order*`, `ShipIsTakeoff`, `ShipCanJump`)
стали живыми, **не** начиная большой переписью хода. Новый файл — только этот.

Ссылки на Pascal — по `source/`; номера строк порта — по `port/cpp`. Дизайн
модуля и привязок: `docs/travel-simulation-design.md`,
`docs/orders-travel-design.md`; статусы: `docs/d39-orders-status.md`,
`docs/d41-travel-module-status.md`.

## 0. Краткий вывод

- Нужны **два разных слоя**, их нельзя смешивать:
  - **A — ходовой цикл**: раз в ход прогнать `advance_ship_order` для кораблей
    звезды и записать результат назад в `ShipInfo`.
  - **B — script-fun биндинги**: сеттеры/геттеры полей приказа и несколько
    функций, которым нужна геометрия/RNG.
- Слой A не помещается в нынешний `prepare_star_next_day` «как есть»: его
  `turn::StarShip` не хранит ни позиции, ни полей D39, ни относительной
  геометрии (`port/cpp/include/srhd/game/turn/star_turn.hpp:12-29`). Рекомендуется
  отдельный мост над `ScriptFunState` — там уже живут `order`, `x/y`, `star`,
  `planet`, дыры и орбиты планет.
- Первый честный срез layer B: `OrderJumpHole` (поля, дыры уже есть D38),
  оживление уже существующего `ShipIsTakeoff`, плюс координатный `OrderMove`
  (уже есть). `OrderJump`/`OrderTakeOff`/`MakeShipEnterStar` требуют новых
  полей `map_diameter`/`generation_seed`/`seed`/`movement_direction` и идут в
  D-c; `ShipCanJump` — D-d; `ShipFreeFlight` — D-e.
- Главные риски: дрейф двух состояний (`ShipInfo` ↔ `ShipTravelState`), разные
  пространства координат (в системе vs галактика), save/load и по-звёздные
  ростеры, а также расхождение модели `kJump` модуля с оригиналом (топливо/дни
  считаются от `OrderDestination`, а не от галактической дистанции).

## 1. Текущий разрыв

Поля приказа D39 уже есть и читаются/пишутся биндингами
(`port/cpp/include/srhd/game/script_fun/script_fun.hpp:394-402`,
`port/cpp/src/game/script_fun/script_fun.cpp:740-746`), но:

| Что | Состояние | Ссылка |
|---|---|---|
| Вызов `advance_ship_order` | **нет нигде** (grep пуст) | `travel.hpp:61-62` |
| `prepare_star_next_day` | только сбрасывает конфликтующие `kLand`/`kTakeoff`; позиции не меняет | `src/game/turn/star_turn.cpp:5-50` |
| `ShipIsTakeoff` | **есть**, читает `order == kTakeoff`, но без движения «1» никогда не появится само | `script_fun.cpp:3890-3896` |
| `OrderMove` (координаты) | **есть** | `script_fun.cpp:3990-4014` |
| `OrderJump` | **упрощён**: пишет `star`/`planet`/`in_space`, а не `order`/`order_destination`/`order_data` | `script_fun.cpp:4822-4836` |
| `OrderJumpHole` | **отсутствует** | — |
| `OrderTakeOff` | **отсутствует** | — |
| `MakeShipEnterStar` | **отсутствует** | — |
| `ShipCanJump` | **отсутствует** | — |
| `ShipFreeFlight` | **отсутствует** | — |

То есть `ShipIsTakeoff` — не заглушка, а корректный геттер, который «инертен»:
единственный ходовой код не продвигает корабли, поэтому `order` остаётся до
смены скриптом (`docs/d39-orders-status.md:69-77`).

> Важно: в порту сегодня два непересекающихся мира. `GalaxyRuntime`/`StarTurnState`
> хранит только счётчики и урезанный `StarShip` (`galaxy_runtime.cpp:63-112`), а
> `ScriptFunState` хранит корабли/планеты/звёзды/дыры и D39
> (`script_fun.hpp:686-705`). Биндинги приказов работают с `ScriptFunState`.
> Мост должен выбрать именно его как источник истины для движения; см. §3.1.

## 2. Два слоя интеграции

### Слой A — ходовой цикл

Раз в ход для каждой звезды:

1. `prepare_star_next_day` — обслуживание/счётчики и сброс конфликтов
   (`star_turn.cpp:5-50`).
2. Для каждого корабля этой звезды собрать `ShipTravelState` из `ShipInfo`,
   резолвить `TravelTarget`, вызвать `advance_ship_order` (`travel.hpp:61-62`),
   записать результат назад.

### Слой B — script-fun биндинги

Пишут/читают D39-поля (уже есть), плюс функции, которым нужна геометрия/RNG:
`OrderTakeOff`, `MakeShipEnterStar`, `OrderJumpHole`, `OrderJump`,
`ShipCanJump`, `ShipFreeFlight`. Слой B не двигает корабли; он готовит поля,
которые слой A затем исполняет.

## 3. Слой A — ходовое продвижение

### 3.1 Куда ставить вызов

Рекомендация: **новая библиотека `srhd_game_travel_bridge`** (зависит от
`srhd_game_script_fun` + `srhd_game_travel` + `srhd_game_space`) с функцией
вида:

```cpp
// include/srhd/game/travel_bridge/travel_bridge.hpp
void advance_star_ships(ScriptFunState& state,
                        std::uint32_t star_handle,
                        const travel::TravelStepContext& context);
```

Почему не внутрь `prepare_star_next_day`:

- `prepare_star_next_day` принимает `turn::StarTurnState`
  (`star_turn.hpp:31`), где нет ни позиции, ни `order_target`, ни `order_data`,
  ни `order_destination`, ни `x/y`; чтобы положить туда `advance_ship_order`,
  пришлось бы продублировать почти весь `ShipInfo` и синхронизировать его.
- `srhd_game_travel` должен остаться чистым (без script-fun). Мост —
  единственный адаптер; `travel::advance_ship_order` не должен знать про
  `ShipInfo`.
- `StarTurnState` и `ScriptFunState` сейчас в разных хостах (см. §1); мост над
  `ScriptFunState` подключается туда, где живут биндинги.

Альтернатива (если ход должен владеть движением): расширить `turn::StarShip`
полями D39 + геометрии и вызывать `advance_ship_order` прямо в
`prepare_star_next_day`. Это больше по объёму (правки `star_turn.*`,
`galaxy_runtime.cpp:63-112`, save/load) и дублирует `ShipInfo`; ниже не
рассматривается как первый шаг.

Вызов в хост-цикле — сразу после `prepare_star_next_day` и **до** остальных
ходовых шагов (`galaxy_runtime.cpp:168-179`):

```
for each star s:
    prepare_star_next_day(...)      // сброс конфликтов
    advance_star_ships(fun, s.handle, ctx)   // движение/завершение
```

Начало/конец хода:

- **Начало**: `prepare_star_next_day` (как в оригинале `TShip.NextDay` перед
  движением, `docs/travel-simulation-design.md:84-101`).
- **Движение**: один вызов `advance_ship_order` на корабль.
- **Конец**: модуль уже сам завершает `kMove`/`kTakeoff`/`kLand`/`kJump`.
  Отдельный `ClearCompletedTakeoffOrHoleOrder` пока не нужен: взлёт снимается
  за один ход внутри модуля (`travel.cpp:80-83`). Для честного транзита `kJump`
  (перенос в конце хода + отсчёт в целевой звезде) позже понадобится отдельный
  end-of-turn шаг; сейчас модуль считает отсчёт в исходной звезде (§7).

### 3.2 Построение `ShipTravelState` из `ShipInfo`

Собирать заново каждый ход (никакого долгоживущего второго состояния):

| `ShipTravelState` | `ShipInfo` | Примечание |
|---|---|---|
| `position` | `{x, y}` | `int32` → `PointF`; терять дробь при чтении |
| `speed` | `speed` | `script_fun.hpp:488` |
| `order` | `order` (int32) | `static_cast<ShipOrder>`; значения 0..7 (`script_fun.hpp:247-255`) |
| `order_data` | `order_data` | `script_fun.hpp:399` |
| `order_destination` | `{order_destination_x, order_destination_y}` | `script_fun.hpp:400-401` |
| `in_hyperspace` | `in_hyperspace` | `script_fun.hpp:432` |
| `docked` | `docked_to != 0` | `script_fun.hpp:416` |
| `on_planet` | `planet != -1` | `script_fun.hpp:376` |
| `jump_committed` | вывести: `order == kJump && in_hyperspace` | у `ShipInfo` отдельного поля нет |
| `jump_days_remaining` | `order_data` при `order == kJump && in_hyperspace` | модуль пересчитывает только при первом коммите; после — декрементит переданное значение, поэтому его надо **писать назад** в `order_data` |
| `current_star` | `star` (handle) | `script_fun.hpp:375`; см. §3.3 |
| `jump_range` | новое `ShipInfo::jump_range` | иначе `kJump` будет отменяться (§6) |
| `fuel` | `fuel` | `script_fun.hpp:388` |

`order`, выходящий за 0..7, и `kTeleport` не трогать: `advance_ship_order`
возвращается в `default` (`travel.cpp:132-133`), запись назад должна сохранить
сырое значение.

### 3.3 Построение `TravelTarget`

`TravelTarget` уже разрешённая цель (`travel.hpp:34-37`): точка в системе и
индекс/handle звезды для прыжка. Резолв — через `ScriptFunState::ObjectAt` и
`ShipFor`/`PlanetFor`/`StarFor`/`HoleFor` (`script_fun.hpp:875-902`).

| Приказ | `target.point` | `target.star_index` | Нужные данные |
|---|---|---|---|
| `kMove` | `order_destination` | `-1` | уже есть |
| `kFollowShip` | позиция цели-корабля `{x,y}` | `-1` | `object_position` (`script_fun.cpp:683-738`) |
| `kLand` (планета) | `planet_orbit_position(orbit_radius, orbit_angle_degrees)` | `-1` | орбита D36 (`script_fun.hpp:548-553`) |
| `kLand` (корабль) | `{x,y}` цели | `-1` | — |
| `kJump` | точка прибытия на кольце целевой звезды | handle целевой звезды | `map_diameter`, `generation_seed`, `seed` |
| `kJumpHole` | Position1/Position2 дыры | — | `HoleInfo` (`script_fun.hpp:616-628`) |
| `kTeleport` | не моделируется | — | — |

Критично: **не смешивать пространства**. `x/y` корабля и
`planet_orbit_position` — локальные координаты системы (звезда в `(0,0)`);
`StarInfo::x/y` (`script_fun.hpp:581-582`) — галактические. Для `kMove`/`kLand`/
`kJumpHole` нужны локальные точки; для дистанции прыжка — галактические
координаты звёзд.

Для `kJump` модулю нужна:
- `target.point` — точка появления **в системе назначения** (`GetArrivalPosition`,
  `aShip.pas:9922-9931`): радиус `dest.ComputeMapDiameter/2`, пеленг
  `dest→origin`;
- `jump_distance` — `Round(PointDistance(origin.Position, dest.Position))` по
  галактическим координатам (для топлива/дней, §3.4).

Для `kLand` модуль различает только `docked`/`on_planet`; тип цели
(планета или корабль) мост должен запомнить до вызова и использовать при
записи назад: планета → `planet = handle`, корабль → `docked_to = handle`.
`TravelTarget` типа цели не несёт — это ограничение модуля, обходится на мосте
(или добавлением `TargetKind` в `TravelTarget`).

### 3.4 Запись результата назад в `ShipInfo`

После `advance_ship_order`:

- `x = delphi_round(position.x)`, `y = delphi_round(position.y)`
  (`delphi_round` — банковское округление, `script_fun.cpp:557`; не `std::lround`).
- `order = static_cast<int32_t>(state.order)`, `in_hyperspace = state.in_hyperspace`.
- `order_data`: для `kJump` писать `state.jump_days_remaining`, иначе —
  `state.order_data`. Модуль декрементит только `jump_days_remaining`
  (`travel.cpp:112-115`) и не трогает `order_data`, поэтому без записи назад
  отсчёт каждого хода начинался бы заново.
- `in_space` пересчитать как `InNormalSpace` (`aShip.pas:3023-3029`):
  `star != nil && planet == -1 && docked_to == 0 && !in_hyperspace`.
  Текущий упрощённый `OrderJump` ставит `in_space = false`
  (`script_fun.cpp:4835`), что расходится с формулой; при апгрейде это убрать.
- Завершение (`state.order == kNone`, а был не `kNone`): очистить
  `order_target = 0`, `order_absolute = false`, но **не** трогать
  `order_destination`/`order_data` — как `TShip.OrderNone(False)`
  (`aShip.pas:9884-9894`, порт `script_fun.cpp:740-746`).
- `kLand` завершён: выставить `planet`/`docked_to` по типу цели; для планеты
  синхронизировать D18-зеркало `landing_target` (и сбросить при завершении).
- `kTakeoff` завершён: `planet = -1`, `docked_to = 0`, пересчитать `in_space`.
- `kJump` прибыл: `star = target handle` (handle, не id), `planet = -1`,
  `docked_to = 0`, `in_space` пересчитать.

Точки `kJump`/`kTakeoff` модуль не двигает по шагам (см. §7) — это
задокументированное приближение первого этапа.

### 3.5 Ростер и `TransferToStar`

Оригинал держит `Star.Ships` и `TransferToStar` рекурсивно переносит
`DockedTo` (`aShip.pas:2874-2902`). В порту `ShipInfo::star` — плоское поле-handle
(`script_fun.hpp:375`) и `docked_to` (`:416`). Поэтому:

- итерировать `state.ships` в порядке индексов, фильтруя `ship.star == star_handle`;
- при смене звезды (`kJump`/`MakeShipEnterStar`) менять `ship.star` и рекурсивно
  `docked_to` (обход после основного цикла, чтобы не менять состав во время
  итерации);
- транзитного списка `ShipsInTransit` нет; на первом этапе он не нужен, потому
  что модуль «прыгает» внутри одной звезды (§7).

### 3.6 Что придётся доправить в модуле (минимум)

Модуль `kJump` считает топливо и дни по расстоянию `position →
order_destination` (`travel.cpp:97-111`), а оригинал — по галактической
дистанции `CalculateJumpTravelDays(CurrentStar.Position, Star.Position)` и
`Round(PointDistance(target.Position, CurrentStar.Position))`
(`aShip.pas:9942-9954`, `10835`;
`docs/travel-simulation-design.md:199-216`). Если мост передаст в
`order_destination` точку выхода на кольцо, дни/топливо будут считаться от
радиуса кольца — расхождение.

Минимальная правка чистого модуля (без script-fun): добавить
`int jump_distance = 0;` в `ShipTravelState` (или `TravelTarget`) и использовать
его для топлива/дней, а `target.point` — только для позиции прибытия. Тест
обновить в `travel_simulation_tests`. Это единственная правка модуля на D-a;
`kJumpHole`/`kTeleport` по-прежнему не моделируются (`travel.cpp:132-133`).

## 4. Слой B — script-fun биндинги

### 4.1 Что уже есть

Уже реализованы и не требуют новой логики: `ShipIsTakeoff`
(`script_fun.cpp:3890-3896`), `OrderFollowShip` (`:3898-3916`), `ShipOrder`
(`:3918-3946`), `ShipOrderData1/2` (`:3948-3973`), `ShipOrderObj`
(`:3975-3988`), координатный `OrderMove` (`:3990-4014`), `OrderLanding`/
`OrderNone` (`:3237-3264`). Слой A оживит их наблюдаемые последствия, кода в
биндингах не добавляя.

### 4.2 Рекомендуемый первый срез (честно на текущих полях)

1. **`ShipIsTakeoff`** — оставить как есть; после D-a проверить сквозным тестом,
   что взлёт обнуляет `order` и геттер возвращает `0`, а во время взлёта — `1`.
2. **`OrderJumpHole`** — новый биндинг, только поля (дыры D38 уже есть:
   `HoleInfo` `script_fun.hpp:616-628`; создание `HoleCreate2`
   `script_fun.cpp:3747-3773`). Семантика `aShip.pas:9959-9982`:
   ```
   if Speed <= 0 then OrderNone(False)
   else {
     order = kJumpHole; order_target = hole handle; order_absolute = abs;
     if (ship.star == hole.star1) { order_destination = Position1; order_data = 2; }
     else                         { order_destination = Position2; order_data = 0x10002; }
   }
   ```
   Плюс для игрока `pending_player_follow_target = 0`
   (`aScriptFun.pas:8211-8237`). Новых полей не нужно.
3. **Координатный `OrderMove`** — уже есть; ничего не добавлять.
4. **`OrderJump`** — упрощённую версию (`script_fun.cpp:4822-4836`) заменить на
   честный сеттер из `aShip.pas:9942-9955` (`order`, `order_target`,
   `order_destination = GetJumpDeparturePoint`, `order_data = days`,
   `order_absolute`), но это требует `map_diameter`/`generation_seed`/`seed`,
   поэтому идёт в D-c вместе с `OrderTakeOff`/`MakeShipEnterStar`.

### 4.3 D-c: геометрия (`OrderTakeOff`, `MakeShipEnterStar`, `OrderJump`)

Нужны новые поля (таблица §4.4). После их появления:

- **`OrderTakeOff`** (`aShip.pas:10016-10081`, `aScriptFun.pas:8162-8188`):
  - `OrderNone(False)`; если `planet != nil`: `order = kTakeoff`,
    `position = planet_orbit_position(...)`, точка вылета на 400 в случайном
    направлении `SeededRandomIntRange(0, 360, planet.GenerationSeed * ship.Seed *
    current_turn * (attempt+1))`, `movement_direction` с разбросом `±5°` и
    проверкой конфликта с другими взлетающими с той же планеты;
  - иначе если `docked_to != nil`: позиция дока/его планеты, точка на 400 по
    seed `(dock.Seed + ship.Seed)`.
- **`MakeShipEnterStar`** (`aScriptFun.pas:10016-10049`): перенос в `Origin`,
  `OrderJump(Star, True)` (нужен `origin.map_diameter` + seed),
  затем `star = Star`, `order_data = State`, `in_hyperspace = true`,
  `transit_origin = Origin`, `movement_direction =
  PointBearingDegrees(Origin.Position, Star.Position)`, очистить
  `planet`/`docked_to`; `order` остаётся `kJump`.
- **`OrderJump`**: как выше; `GetJumpDeparturePoint` использует
  `origin.map_diameter/2` и RNG `(origin.GenerationSeed + ship.Seed) *
  dest.GenerationSeed` (`aShip.pas:9911-9919`), дни — по галактическим
  координатам (`aShip.pas:9934-9938`).

### 4.4 Новые поля

| Поле | Где | Зачем |
|---|---|---|
| `map_diameter` (`int32`) | `StarInfo` | кольцо выхода/прибытия, `MakeShipEnterStar`, `ComputeMapDiameter` |
| `generation_seed` (`uint32`) | `StarInfo` | RNG выхода прыжка, seed'ы взлёта |
| `seed` (`uint32`) | `ShipInfo` | RNG прыжка/взлёта |
| `movement_direction` (`double`) | `ShipInfo` | сеттер взлёта, конфликт взлётов, `MakeShipEnterStar` |
| `transit_origin` (star handle) | `ShipInfo` | `MakeShipEnterStar` |
| `jump_range` (`int32`) | `ShipInfo` | модульный `kJump` (сейчас `kJump` иначе отменяется) |
| `has_engine`/`has_fuel_tank` (`bool`) | `ShipInfo` | `ShipCanJump` (D-d) |
| `generation_seed` (`uint32`) | `PlanetInfo` | `OrderTakeOff` RNG |
| `graphic_radius`/`radius` (`double`) | `PlanetInfo` | `ComputeMapDiameter` и радиус стыковки `kLand` |
| орбита (`orbit_radius`, `orbit_angle_degrees`) | `PlanetInfo` | **уже есть** D36 (`script_fun.hpp:548-553`) |

`ComputeMapDiameter` (`aGalaxy.pas:10593-10602`) требует радиус последней
планеты; без `PlanetInfo::radius` его не посчитать, поэтому `map_diameter`
лучше хранить готовым (заполнять генерацией/загрузкой), а не выводить на лету.

## 5. Фазированный чеклист

### D-a — ходовой цикл двигает корабли

- [ ] Новая библиотека `srhd_game_travel_bridge` (`script_fun` + `travel` +
      `space`), CMake по образцу `srhd_game_travel` (`CMakeLists.txt:201-207`).
- [ ] `advance_star_ships(state, star_handle, ctx)`: сбор `ShipTravelState`,
      резолв `TravelTarget`, `advance_ship_order`, запись назад (§3.2-3.4).
- [ ] Минимальное `ShipInfo::jump_range` или отложить `kJump` до D-c.
- [ ] Патч модуля `jump_distance` (§3.6) + тест в `travel_simulation_tests`.
- [ ] Включить `kMove`/`kTakeoff`/`kLand`/`kFollowShip`; `kJump` — после
      `jump_distance` и `jump_range`.
- [ ] Вызов моста в хост-цикле сразу после `prepare_star_next_day`.
- [ ] Не трогать `kJumpHole`/`kTeleport` (модуль их не моделирует).

### D-b — скрипты наблюдают завершение

- [ ] Проверить `ShipIsTakeoff` сквозь цикл (кода не менять).
- [ ] Завершение: очистка `order_target`/`order_absolute`, сохранение
      `order_destination`/`order_data`; `planet`/`docked_to`/`star`/`in_space`.
- [ ] Пересчёт `in_space` по `InNormalSpace`; убрать ложный `in_space = false`
      из упрощённого `OrderJump`.
- [ ] Добавить `OrderJumpHole` (только поля, §4.2).
- [ ] Тесты в `script_fun_tests` (стиль `test_ship_orders`,
      `script_fun_tests.cpp:3900-3945`).

### D-c — геометрия

- [ ] Поля `StarInfo::map_diameter`/`generation_seed`, `ShipInfo::seed`/
      `movement_direction`/`transit_origin`, `PlanetInfo::generation_seed`/
      `radius`; заполнение генерацией/загрузкой.
- [ ] `OrderTakeOff` (RNG-точка 400, конфликт взлётов).
- [ ] `MakeShipEnterStar` (`in_hyperspace`, `transit_origin`,
      `movement_direction`, перенос звезды).
- [ ] Честный `OrderJump` (departure point, дни, флаг).
- [ ] Тесты `script_fun_tests` + сквозной тест моста.

### D-d — `ShipCanJump`/оборудование

- [ ] `has_engine`/`jump_range`/топливный бак (или связь с оборудованием).
- [ ] `ShipCanJump` по цепочке звёзд + опция топлива (`aScriptFun.pas:1827-1877`).
- [ ] Тесты: дальность/топливо/цепочка.

### D-e — `ShipFreeFlight`/AI

- [ ] Только после подклассов/AI: `NextDayLogic`/`SelectEnemyShipInStar`/
      `EngageEnemyShip` (`aScriptFun.pas:12754-12772`). До этого — не
      регистрировать (или задокументированный no-op).

## 6. План тестов

Модуль уже покрыт `travel_simulation_tests` (движение/прыжок/посадка/взлёт/
follow, `tests/game/travel/travel_simulation_tests.cpp:54-146`). Мост тестируется
отдельно и детерминированно.

**`travel_bridge_tests`** (новый, по стилю `script_fun_tests`: `make_state`,
прямой доступ к `state.ships[...]`):

- **move**: `speed=10`, `order=kMove`, `destination=(30,0)`, `x=0` → за ход
  `x=10`, затем `20`, затем `30`; `order=kNone`, `order_target=0`,
  `order_absolute=false`, `order_destination` не изменился.
- **takeoff**: `planet=handle`, `order=kTakeoff` → за один ход `order=kNone`,
  `planet=-1`, `in_space=true`.
- **land planet**: планета с `orbit_radius=100`, `orbit_angle=0`
  (`planet_orbit_position` → `(0,-100)`), `speed=10`, `landing_radius=5`,
  `order=kLand`, `order_target=planet handle` → через ~10 ходов `order=kNone`,
  `planet=handle`, `in_space=false`.
- **follow**: цель `(100,0)`, `speed=5` → `x=5`, `order=kFollowShip` не
  завершается.
- **jump**: origin `(0,0)`, dest `(300,0)` по галактике,
  `map_diameter=1000`, `seed` фиксирован; `jump_distance=300` →
  `calculate_jump_travel_days(300)=31` (есть в
  `travel_simulation_tests.cpp:41`), топливо `−300`; после 31 шага
  `star=dest handle`, `in_hyperspace=false`, позиция — точка кольца.
- **jumphole**: биндинг выставляет `order/target/destination/order_data`
  (2 или `0x10002`); мост приказ **не** двигает (задокументировано).
- **determinism**: два одинаковых прогона дают одинаковые поля; RNG только
  `core::seeded_random_int_range`, без `std::random`.

**`script_fun_tests`** (поля, без движения): `OrderJumpHole` — обе стороны дыры,
`Speed=0` → `OrderNone`; `OrderJump` — флаг, target, точка на кольце, дни;
`OrderTakeOff` — позиция на орбите, цель на 400, `movement_direction`,
`order=kTakeoff`; `MakeShipEnterStar` — `order=kJump`, `in_hyperspace`,
`transit_origin`, перенос `star`, очистка планеты/дока; `ShipCanJump` — дальность/
топливо.

**`galaxy_runtime_tests`** (`tests/game/runtime/galaxy_runtime_tests.cpp:50-118`):
если мост подключается к `StarTurnState`, расширить `append_star`/`read_star`
(`galaxy_runtime.cpp:63-112`) полями D39/позиции и проверить, что
`state_hash()` и save→load→run сходятся с непрерывным прогоном.

**Корпус/Vita**: после регистрации `OrderTakeOff`/`MakeShipEnterStar`/
`OrderJumpHole`/`ShipCanJump` счётчик неизвестных должен упасть; прогнать
`script_fun_tests`, `ctest` (Release/ASan) и `verify_vita_run.py`.

## 7. Риски

- **Два состояния.** `ShipInfo` и `ShipTravelState` разъедутся, если хранить
  второе между ходами. Правило: собирать/писать каждый ход, единственный
  источник истины — `ShipInfo`; неизвестные `order` и `kTeleport`
  round-trip'ить без изменений.
- **Пространства координат.** `x/y`, орбиты, дыры — локальные; `StarInfo::x/y` —
  галактические. Дистанция прыжка и топливо — только по галактике; иначе
  `kJump` будет «прыгать» на радиус кольца (§3.6).
- **Модель `kJump`.** Модуль считает дни в исходной звезде, ставит
  `position=target.point`, `order=kNone`; оригинал переносит в конце хода и
  считает отсчёт в целевой звезде, затем `soMove`
  (`docs/travel-simulation-design.md:242-286`). Скрипты увидят `ShipInStar`
  позже и не увидят промежуточный `soMove` — зафиксировать как расхождение
  первого этапа.
- **Save/load.** `StarTurnState` сейчас хранит только `order` и индексы
  (`galaxy_runtime.cpp:75-81`); при подключении к нему нужны все новые поля в
  сохранении. `GalaxyState::ships_in_transit_count` есть
  (`galaxy_state.hpp:110`), но списка транзита нет.
- **По-звёздные ростеры.** Плоский `ShipInfo::star` + `docked_to`; нет
  `CurrentStar.Ships` и `ShipsInTransit`. Итерировать стабильно, переносы и
  рекурсию по `docked_to` применять после цикла.
- **`kLand` и радиус.** У `PlanetInfo` нет радиуса; `landing_radius` в
  `TravelStepContext` (`travel.hpp:39-41`) без него не выставить честно. Нужен
  `PlanetInfo::radius` (или явно задокументировать константу).
- **Тип цели посадки.** `TravelTarget` не различает планету и корабль
  (`travel.hpp:34-37`); мост должен помнить `TargetKind`, иначе `docked_to` и
  `planet` перепутаются.
- **`ShipInfo::star` — handle, не id.** `OrderJump`/`TransferShip` пишут
  `arg_dword` напрямую (`script_fun.cpp:2817-2823`, `4832-4833`), `ShipInStar`
  сравнивает с handle (`:2795-2803`); резолв — `StarFor(handle)`, не
  `FindStar(handle)`.
- **D18-зеркало.** `landing_target`/`landing_absolute` (`script_fun.hpp:392-393`)
  и `order_target`/`order_absolute` могут разъехаться; синхронизировать при
  `kLand` и при завершении.
- **Детерминизм/chaotic.** RNG взлёта/прыжка — только `seeded_random_int_range`
  (`script_fun.cpp:578`, `core/rng.hpp:9`); глобальный chaotic `Random` не
  моделируется (`docs/travel-simulation-design.md:764-769`).
- **Взлёт за один ход.** Модуль снимает `kTakeoff` сразу (`travel.cpp:80-83`),
  оригинал двигает путь и снимает в конце прохода; позиция после взлёта будет
  отличаться — приближение.
- **Сырой `order`.** `ShipOrder` пишет любое значение (`script_fun.cpp:3944`);
  каст в enum с фиксированным `uint8` безопасен для 0..255, но мост не должен
  падать на `>7`.

## 8. Открытые вопросы

1. **Где живёт мост.** `ScriptFunState` (рекомендуется) или `StarTurnState`/
   `GalaxyRuntime`? Если второе — как `run_turn` получает `ScriptFunState`?
2. **`jump_range`/`has_engine`.** Вводить минимальные поля в D-a или отложить
   исполнение `kJump` до D-d и в D-a ограничиться четырьмя приказами?
3. **Патч модуля `jump_distance`.** Согласны ли на единственную правку чистого
   модуля ради честных топлива/дней, или фиксируем расхождение?
4. **Кто заполняет новые поля.** `map_diameter`, `generation_seed`, `seed`
   должны приходить из генерации/сохранения; нужен ли отдельный шаг их
   заполнения и как это влияет на save-формат?
5. **Радиус планеты.** Добавлять `PlanetInfo::radius`/`graphic_radius` или
   считать `ComputeMapDiameter` из орбиты и константы?
6. **Ростер и транзит.** Вводить явный по-звёздный ростер/`ShipsInTransit` или
   пока фильтровать по `star`?
7. **`kLand` на корабль.** Нужен ли `TargetKind` в `TravelTarget` (правка
   модуля) или достаточно локального разрешения на мосте?
8. **Честный `kJump`.** Воспроизводить ли «перенос в конце хода + отсчёт в
   целевой звезде» сейчас или принять модульную модель первого этапа?
9. **`ShipFreeFlight`.** Регистрировать ли no-op-диспетчер (6 методов) или
   оставить функцию неизвестной до появления AI?
10. **`in_space`.** Подтвердить, что после завершения приказов пересчёт по
    `InNormalSpace` (`aShip.pas:3023-3029`) — ожидаемое поведение для скриптов.

## 9. Итог

Слой A — отдельный `advance_star_ships` над `ScriptFunState`, вызываемый сразу
после `prepare_star_next_day`; он собирает `ShipTravelState` из D39-полей,
резолвит `TravelTarget` и пишет результат назад. Слой B — сначала
`OrderJumpHole` и оживление `ShipIsTakeoff`; затем D-c с `map_diameter`/
seed'ами для `OrderTakeOff`/`MakeShipEnterStar`/`OrderJump`, D-d для
`ShipCanJump`, D-e для `ShipFreeFlight`. Модуль остаётся чистым; единственная
необходимая правка — `jump_distance` для честных топлива/дней. Кривые пути,
обход звёзд, транзит прыжка и AI — по-прежнему задокументированные приближения.
