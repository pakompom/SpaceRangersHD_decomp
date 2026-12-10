# Приказы и перемещение кораблей (`Order*`, `ShipIsTakeoff`, `ShipCanJump`)

Проектный документ (read-only исследование, без изменений кода). Задача —
разложить кластер «приказы/перемещение» на дешёвые полевые биндинги и на то,
что требует симуляции хода, и предложить порядок переноса. Код порта не
менялся; новый файл — только этот.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source`; номера строк в
`script/aScriptFun.pas`, `game/aShip.pas`, `script/aScript.pas`,
`game/aGalaxy.pas`, `game/aGalaxyStruct.pas`. Номера строк порта — по
`port/cpp`.

## Что уже есть в порту

У `ShipInfo` (`port/cpp/include/srhd/game/script_fun/script_fun.hpp`) есть
координаты, звезда/планета и часть «ордерных» полей, но **нет общего поля
приказа и его цели**. Есть только «посадочная» пара D18:

| Оригинал | Поле порта | Ссылка |
|---|---|---|
| `Ship.CurrentStar` | `ShipInfo::star` (`int`, `-1`/`0` = nil) | `script_fun.hpp:357` |
| `Ship.CurrentPlanet` | `ShipInfo::planet` (`-1` = nil) | `script_fun.hpp:358` |
| `Ship.Position` | `ShipInfo::x` / `y` (`int`) | `script_fun.hpp:425-426` |
| `Ship.InHyperspace` | `in_hyperspace` | `script_fun.hpp:405` |
| `Ship.HasScriptBindings` | `in_script` | `script_fun.hpp:406` |
| `Ship.AbsoluteScriptOrder` | `absolute_script_order` | `script_fun.hpp:407` |
| `Ship.EnemyShip` | `enemy_ship` (handle, 0 = nil) | `script_fun.hpp:440` |
| `Ship.Speed` | `speed` (кэш `RefreshDerivedStats`) | `script_fun.hpp:442` |
| `Ship.OrderLanding` | `landing_target` / `landing_absolute` | `script_fun.hpp:374-375` |
| `TGalaxy.CurrentTurn` | `ScriptFunState::current_turn` | `script_fun.hpp:690` |
| `GetPlayer` | `ScriptFunState::player_ship` | `script_fun.hpp:618` |

`StarInfo` хранит галактические `x`/`y` (`script_fun.hpp:527-533`), поэтому
расстояния между звёздами (`ShipCanJump`) считать можно. Орбита планеты есть в
`PlanetInfo::orbit_*` (модуль `srhd_game_space`, D36).

Уже перенесены и трогать не нужно:

- `OrderLock` — читает/пишет `absolute_script_order` (`script_fun.cpp:3592-3605`;
  `aScriptFun.pas:8074-8086`).
- `NoJump` / `NoLanding` — это **не** приказы: флаг игрока
  `Galaxy no_jump` и `TRuins.NoLanding` (`script_fun.cpp:3232,3254`;
  `aScriptFun.pas` — `SF_NoJump`/`SF_NoLanding`).
- `OrderLanding`/`OrderNone` — только пара `landing_target`/`landing_absolute`,
  без общего `Order` (`script_fun.cpp:3006-3029`). При переносе кластера их
  придётся согласовать с новым полем (см. «Риски»).
- `OrderJump` — упрощён: пишет `star`/`planet`/`in_space`, а не `Order`
  (`script_fun.cpp:3607-3621`; `aShip.pas:9911-9926`).

Важно: в порту **уже есть** отдельный модуль симуляции, где enum приказов
совпадает с оригиналом:

```cpp
// port/cpp/include/srhd/game/simulation/types.hpp:18-27
enum class ShipOrder : std::uint8_t {
  kNone = 0, kMove = 1, kLand = 2, kJump = 3,
  kJumpHole = 4, kTakeoff = 5, kFollowShip = 6, kTeleport = 7,
};
```

Он совпадает с `TShipOrder` (`aShip.pas:35-38`) один в один. Там же есть
`estimate_travel_turns` (`ai_orders.hpp:72`) и `turn::StarShip`, где уже
хранится `simulation::ShipOrder order` и сбрасываются `kLand`/`kTakeoff`
конфликты (`port/cpp/include/srhd/game/turn/star_turn.hpp:11-15`,
`src/game/turn/star_turn.cpp:25-52`). Но движения кораблей и завершения
приказов там нет.

## Кластер функций

«Поле» = чтение/запись `Order`/`OrderTarget`/`OrderStateData`/`OrderAbsolute`
(дёшево). «Геометрия/RNG» = нужны позиции/звёзды/seed/place, но не ход.
«Оборудование» = нужен движок/слоты/топливо. «Ход» = нужен `NextDay`/
`PrepareTurnMovement`/подклассы корабля.

| Функция | Живых | Что читает/пишет | Вердикт |
|---|---:|---|---|
| `OrderMove` | 31 | `Order=soMove`, `OrderDestination`, `OrderAbsolute`, `OrderTarget=nil`; координатная и place-форма | поле (только координатная форма); place — геометрия/RNG |
| `ShipIsTakeoff` | 28 | `Order = soTakeoff` (чтение) | поле |
| `OrderTakeOff` | 27 | `OrderTakeoff`: `Order=soTakeoff`, `OrderDestination` (RNG от планеты/дока) | геометрия/RNG, не чистое поле |
| `MakeShipEnterStar` | 27 | `OrderJump(Star,True)`, `OrderStateData` перезапись, `InHyperspace`, `TransitOriginStar`, `MovementDirection`, `CurrentPlanet/DockedTo=nil` | поле + геометрия + новые поля |
| `ShipFreeFlight` | 23 | `NextDayLogic` **или** один из шести подметодов | ход/подклассы |
| `ShipOrderObj` | 19 | `OrderTarget` (чтение/запись) | поле |
| `OrderFollowShip` | 17 | `OrderNone`, затем `Order=soFollowShip`, `OrderTarget=Ship`, `OrderStateData=FollowMode`, `OrderAbsolute` | поле |
| `ShipOrder` | 7 | `Ord(Order)`; запись `Order`; форма `'X'`/`'Y'` — `OrderDestination` | поле |
| `ShipOrderData1` | 7 | младшее слово `OrderStateData` | поле |
| `ShipOrderData2` | — (сиблинг) | старшее слово `OrderStateData` | поле |
| `OrderForsage` | 4 | `AfterburnerActive`; запись требует `GetSlotCount(sskAfterburner)` и `IsEquipmentUsable(GetEngine)` | оборудование |
| `ShipTurnBeforeEndOrder` | 4 | `EstimateOrderTravelTurns`: позиция/цель/`Speed` | поле + геометрия (без хода) |
| `OrderJumpHole` | 2 | `Order=soJumpHole`, `OrderTarget=Hole`, `OrderDestination`, `OrderStateData` | поле после появления модели `THole` |
| `ShipCanJump` | 14 | `GetFuelTanks`/`GetEngine`, `GetJumpRange`, позиции звёзд, топливо | геометрия + оборудование |
| `NoJump`/`NoLanding` | — | сделаны, к приказам не относятся | — |

Счётчики живых вызовов — из брифа и `docs/d29-galaxy-accessors-status.md:165-170`.

## Дешёвый и точный поднабор

Все `SF_Order*`-обёртки временно обнуляют и восстанавливают
`AbsoluteScriptOrder`:

```pascal
SavedOrderLock := Ship.AbsoluteScriptOrder;
Ship.AbsoluteScriptOrder := 0;
Ship.OrderMove(...);            // или OrderTakeoff / OrderFollowShip / ...
Ship.AbsoluteScriptOrder := SavedOrderLock;
```
(`aScriptFun.pas:8140-8195`, `8220-8236`, `8238-8268`, `8270-8298`)

То есть `OrderLock` **не блокирует** эти сеттеры. Порт, реализуя их, должен
либо повторять обёртку, либо просто не проверять `absolute_script_order`.

### Точные семантики

- `ShipIsTakeoff(ship)` = `Ord(ship.Order = soTakeoff)` (`aScriptFun.pas:3898-3904`).
  Никакой проверки nil в оригинале нет.
- `OrderFollowShip(ship, target, mode?, absolute?)`:
  `OrderNone(False)`, затем `Order=soFollowShip`, `OrderTarget=target`,
  `OrderStateData=FollowMode` (байт), `OrderAbsolute=absolute`
  (`aShip.pas:10052-10060`). Проверки `Speed` нет. `OrderNone` при этом
  обнуляет `Order`, `OrderTarget` и `OrderAbsolute`, но **не** трогает
  `OrderDestination`/`OrderStateData` (`aShip.pas:9853-9862`).
- `OrderNone` (SF) обнуляет `Order`, `OrderTarget`, `OrderAbsolute`; результат
  наблюдаем через `ShipOrder`/`ShipOrderObj`.
- `ShipOrder(ship)` = `Ord(Order)`; `ShipOrder(ship, n)` пишет сырое значение
  `TShipOrder(n)` без проверки диапазона. Ключи `'X'`/`'Y'` читают и пишут
  `OrderDestination.X/Y` (`aScriptFun.pas:9264-9292`). Для игрока при
  `PendingPlayerFollowTarget <> nil` чтение даёт `-1` (в порту поля нет).
- `ShipOrderData1`/`ShipOrderData2` читают младшее/старшее слово
  `OrderStateData` и пишут соответствующую половину, сохраняя вторую
  (`aScriptFun.pas:9294-9322`). Нужно 32-битное поле и аккуратная
  `uint32 → int32` арифметика (в оригинале `HighWord`, `Word`).
- `ShipOrderObj(ship)` читает `OrderTarget`; второй аргумент пишет его.
  Для игрока — тот же `PendingPlayerFollowTarget` (`aScriptFun.pas:9324-9340`).
- `OrderMove` координатная форма (`High(av) > 2`, т.е. есть `x`,`y`):
  `if not HasPositiveSpeed then OrderNone(False)`, иначе `Order=soMove`,
  `OrderDestination=(x,y)`, `OrderAbsolute`, `OrderTarget=nil`
  (`aShip.pas:9864-9878`). `AbsoluteScriptOrder` уже обнулён обёрткой.
  place-форма (`High(av) = 2`) требует `TScriptPlace.GetRandomPoint`
  (`aScriptFun.pas:8165-8175`), а он зависит от `PlaceKind`, `MapDiameter`,
  `SafeRadius`, `Ship.Seed`, `CurrentStar.GenerationSeed`
  (`aScript.pas:1692-1787`); в `ScriptPlaceInfo` есть только `star`/`radius`
  (`script_fun.hpp:341-346`), поэтому **честно перенести нельзя**.
- `ShipTurnBeforeEndOrder(ship)` = `EstimateOrderTravelTurns`
  (`aScriptFun.pas:9253-9260`; `aShip.pas:3362-3376`):
  `Round(PointDistance(OrderDestination|targetPos, Position) / (Speed+1)) + 1`
  для `soMove/soJump/soJumpHole` (по `OrderDestination`),
  `soLand/soFollowShip` (по позиции цели); иначе `0`. `Round` — делфийский
  (половина к чётному), в порту уже есть `delphi_round`.
- `ShipCanJump(ship, star2, star3, ..., checkFuel?)` (`aScriptFun.pas:1842-1877`):
  без `GetFuelTanks`/`GetEngine` — `0`. `JumpRange := GetJumpRange`; расстояния
  между соседними звёздами — `Round(PointDistance(To.Position, From.Position))`
  по галактическим координатам. Если последний аргумент — `int 1`, то
  `CheckFuel=true`, `Fuel := GetFuelTanks.Fuel`; на каждом шаге
  `JumpRange := Min(JumpRange, Fuel); Dec(Fuel, Distance)`; выход `0`, если
  `Distance > JumpRange`. Иначе `1`. То есть нужны связь с движком/топливом,
  а не ход.

Итог дешёвого среза: `ShipIsTakeoff`, `OrderFollowShip`, `ShipOrder`,
`ShipOrderData1/2`, `ShipOrderObj`, координатная `OrderMove`,
`ShipTurnBeforeEndOrder`. `ShipCanJump` — только если у корабля появятся
производные `has_engine`/`jump_range`/`fuel` (сейчас у `ShipInfo` их нет; есть
только `fuel`/`fuel_capacity`, `script_fun.hpp:370-371`).

## Что требует NextDay/движения

Сеттеры приказов сами по себе дешёвые, но в оригинале приказ **исполняется**
ходовым движком. Порт исполнения не имеет: единственный ходовой код —
`turn::prepare_star_next_day`, который лишь сбрасывает конфликтующие
`kLand`/`kTakeoff` (`src/game/turn/star_turn.cpp:25-52`) и не двигает корабли.

- `ShipFreeFlight` (`aScriptFun.pas:12744-12767`) дергает
  `NextDayLogic` (в базовом `TShip` пусто, `aShip.pas:2179-2183`, но
  переопределён у `TKling`/`TPirate`/`TWarrior`/`TTransport`/`TRanger`/…)
  или один из шести методов:
  `AssignWeaponTargetsInStar` (`aShip.pas:2186`), `SelectEnemyShipInStar`
  (абстрактный, `aShip.pas:240`), `EngageEnemyShip` (абстрактный, `aShip.pas:241`),
  `DropCargoUntilNotOverloaded` (`aShip.pas:7855`),
  `AutoApplyMicroModules` (`aShip.pas:7701`),
  `QueueItemsWithinPickupRange` (`aShip.pas:9512`).
  Подклассов кораблей и их `NextDay` в порту нет, оружия/целей/боеприпасов
  тоже — это **не** переносимо без симуляции.
- Завершение приказов живёт в `TShip.NextDay` (`aShip.pas:2021-2177`),
  `CancelInvalidTravelOrder` (`aShip.pas:3068-3088`),
  `PrepareTurnMovement` (`aShip.pas:10118+`) и `TransferToStar`
  (`aShip.pas:2874-2902`). Без них `Order=soJump` остаётся навсегда,
  `ShipIsTakeoff`/`ShipInStar`/`ShipOrder` никогда не меняются сами.
- Минимальная симуляция для честного поведения приказов должна быть
  отдельным модулем (расширение `simulation`/`turn`, не `script_fun`):
  на ход хранить позицию, скорость, `order`, `order_destination`,
  `order_target`, `order_state_data`; для `soMove` двигать к цели; для
  `soJump`/`soJumpHole` уменьшать `OrderStateData` и по нулю делать
  `TransferToStar`; `soLand` — стыковка; `soTakeoff` — завершение; `soFollowShip`
  — следование за целью. Точные формулы — в `PrepareTurnMovement`
  (пока не портирован), поэтому это отдельная задача, а не часть дешёвого
  среза.

## Предлагаемый дизайн порта

1. Переиспользовать `simulation::ShipOrder` вместо нового enum (значения
   совпадают). Для этого `srhd_game_script_fun` должен линковаться с
   `srhd_game_simulation` (сейчас CMake линкует только `srhd_game_config` и
   `srhd_game_space`, `port/cpp/CMakeLists.txt:201-207`; `srhd_game_simulation`
   зависит только от `srhd_core`, `:80-90`, так что слой не ломается).
2. Добавить в `ShipInfo` общие поля:

   | Поле | Тип | Оригинал |
   |---|---|---|
   | `order` | `simulation::ShipOrder` (или `uint8_t` + cast) | `Order` |
   | `order_target` | `uint32_t` handle, 0 = nil | `OrderTarget` |
   | `order_data` | `int32_t` | `OrderStateData` |
   | `order_destination_x/y` | `float` (`Single`) | `OrderDestination` |
   | `order_absolute` | `bool` | `OrderAbsolute` |

   Позже (для `MakeShipEnterStar`): `transit_origin` (handle),
   `movement_direction` (`double`), `seed` (`uint32_t`); для `OrderForsage`:
   `afterburner_active` (`bool`). Для `ShipCanJump` — `has_engine`/`jump_range`
   или настоящая связь с оборудованием.
3. Согласовать D18: `landing_target`/`landing_absolute` сделать зеркалом
   `order_target`/`order_absolute` при `order == kLand` (чтобы старые тесты и
   `OrderLanding` не разъехались), либо мигрировать и обновить тесты. Решение —
   в «Рисках».
4. Ввести маленькие помощники (`order_none`, `order_move_to_point`,
   `order_follow`) в `script_fun.cpp`, повторяющие проверки `HasPositiveSpeed`
   и порядок `OrderNone → присвоение`.

### Рекомендуемый первый D-срез (D38)

Порядок внутри одной серии (всё правит `script_fun.cpp/.hpp`):

1. Поля и enum; обобщить `OrderNone` (и, при решении, `OrderLanding`).
2. `ShipIsTakeoff` (28) — самый дешёвый и сразу проверяет модель.
3. `OrderFollowShip` (17) — показывает `OrderNone` + target/data/absolute.
4. `ShipOrder` (7) + `ShipOrderData1` (7) + `ShipOrderData2` +
   `ShipOrderObj` (19) — полный доступ к полям.
5. `OrderMove` **только координатная** форма (31; place-форма —
   задокументированное расхождение/ошибка).
6. `ShipTurnBeforeEndOrder` (4) — детерминированная формула на уже
   добавленных полях.

Отложить: `OrderTakeOff` (27, геометрия/RNG), `MakeShipEnterStar` (27, новые
поля + RNG), `OrderJumpHole` (2, нужен `THole`), `OrderForsage` (4,
оборудование), `ShipCanJump` (14, движок/топливо), place-форма `OrderMove`,
`ShipFreeFlight` (23, симуляция).

## План тестов (детерминированный)

В стиле `tests/game/script_fun/script_fun_tests.cpp` (состояние из
`make_state`, прямой доступ к `state.ships[...]`):

- `ShipIsTakeoff`: по умолчанию `0`; `order = kTakeoff` → `1`;
  `kMove` → `0`.
- `OrderFollowShip(1, 2, 3, 1)`: `order=kFollowShip`, `order_target=2`,
  `order_data=3`, `order_absolute=true`; без `absolute` → `false`.
- `OrderNone(1)` после follow: `order=kNone`, `order_target=0`,
  `order_absolute=false`, а `order_destination`/`order_data` не изменились.
- `ShipOrder`: чтение `Ord`; запись сырого `3` → `kJump`; `'X'`/`'Y'`
  читают/пишут `order_destination_*`; `OrderLock` не влияет на сеттеры
  обёрток.
- `ShipOrderData1/2`: `order_data=0x12345678` → Data1 `0x5678`, Data2 `0x1234`;
  запись Data1 сохраняет старшее слово; `Data2(0xFFFF)` даёт отрицательное
  `int32`.
- `ShipOrderObj`: чтение/запись handle; `0` = nil; nil-корабль — как в
  оригинале (решить: ошибка или no-op).
- `OrderMove` координаты: `speed=0` → `order=kNone` и `order_target=0`;
  `speed>0` → `order=kMove`, точные `order_destination_x/y`, `order_absolute`,
  `order_target=0`; `absolute_script_order>0` не блокирует (обёртка).
- `ShipTurnBeforeEndOrder`: `speed=5`, `position=(0,0)`, `order_destination=(60,0)`
  → `Round(60/6)+1 = 11`; дистанция `0` → `1`; неподдерживаемый приказ → `0`;
  `soLand`/`soFollowShip` берут позицию цели (`object_position`).
- `OrderMove` place-форма: зафиксировать явное поведение (ошибка/0) как
  известное расхождение, пока нет модели place.
- `ShipCanJump` (если делается): звёзды `(0,0)`/`(30,40)`, дальность `100`
  → `1`; `40` → `0`; топливная ветка: дальность/топливо `60`, дистанция `50`,
  затем `20` → `0` (после `Dec` остаётся `10`).

Запуск: `ctest` (Release и ASan/Debug), затем `script_fun_tests`.

## Порядок интеграции

- [ ] Добавить поля/enum в `script_fun.hpp`, согласовать с `landing_target`.
- [ ] Обобщить `OrderNone`; при необходимости — `OrderLanding`.
- [ ] Зарегистрировать первый срез (пункты 2-6 выше), с nil-политикой как в
      оригинале или задокументированной.
- [ ] Тесты первого среза; `ctest` Release + ASan.
- [ ] Прогон корпуса: счётчик неизвестных должен упасть на число перенесённых
      функций; миссионная строка (`MS_*`) проверить отдельно — D29 показал,
      что `MS_*` не вызывает `Order*`, но это нужно подтвердить на текущем
      наборе.
- [ ] Известные расхождения зафиксировать: place-форма `OrderMove`,
      `PendingPlayerFollowTarget`, `OrderForsage`, `ShipCanJump`.
- [ ] Движение (`NextDay`/`PrepareTurnMovement`/`TransferToStar`) — отдельный
      standalone-модуль (расширение `simulation`/`turn`) **до** привязки к
      script-fun; без него приказы не завершаются.

Все дешёвые биндинги правят один и тот же `script_fun.cpp/.hpp`, поэтому это
**одна последовательная серия**, а не параллельные правки. Модель движения,
наоборот, делается отдельным модулем и не блокирует дешёвый срез.

## Риски и открытые вопросы

- `OrderTarget` в оригинале — `TObject` (корабль/планета/звезда/дыра). В порту
  это `ScriptFunState::objects` handle, но `THole` как объект не смоделирован
  (`game/aGalaxy.pas:576-586`), поэтому `OrderJumpHole`/`MakeShipEnterStar`
  ждут модель дыр.
- `landing_target` (D18) и новый `order_target` пересекаются. Оставить зеркало
  (проще для тестов) или мигрировать на общее поле и переписать ожидания?
  Нужно решение.
- `Order` — байт, оригинал принимает любое значение из скрипта. Хранить как
  `uint8_t` и кастовать при чтении, чтобы не получить UB на `n > 7`?
- `PendingPlayerFollowTarget` в порту отсутствует; `ShipOrder(-1)` и
  `ShipOrderObj` для игрока нельзя сделать точными, пока поле не добавлено
  (вероятно, вместе с UI/движением).
- `OrderMove` place-форма требует `PlaceKind`/`MapDiameter`/`SafeRadius` и
  seed корабля/звезды; `ScriptPlaceInfo` этого не хранит. Расширять модель
  place или оставить расхождение?
- `OrderForsage` и `ShipCanJump` требуют связи корабля с движком/топливом
  (`GetEngine`, `GetFuelTanks`, `GetSlotCount(sskAfterburner)`,
  `IsEquipmentUsable`). В `ShipInfo` такого нет — иначе это «изобретение»
  состояния.
- Некоторые SF не проверяют nil (`ShipIsTakeoff`, `ShipOrder`,
  `ShipOrderData1/2`, `ShipTurnBeforeEndOrder`, `MakeShipEnterStar`,
  `ShipCanJump`, `ShipFreeFlight`). Порт должен либо падать, либо честно
  документировать nil-safe замену.
- `ShipFreeFlight` опирается на подклассы `TShip` и их виртуальные
  `NextDayLogic`/`EngageEnemyShip`/`SelectEnemyShipInStar`; при отсутствии
  подклассов перенос будет фиктивным.
- Текущий `OrderJump` пишет `star/planet` вместо `Order`. Апгрейдить его до
  общей модели `kJump` или оставить упрощение и зафиксировать расхождение?
- Координаты `ShipInfo::x/y`/`StarInfo::x/y` — `int`, дробные теряются
  (уже отмечено в D36); `EstimateOrderTravelTurns`/`ShipCanJump` на этом
  округлении будут немного отличаться от оригинала.
