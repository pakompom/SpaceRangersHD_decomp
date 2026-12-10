# Автономная симуляция хода: исполнение приказов и перемещение кораблей

Проектный документ (read-only исследование, без изменений кода). Задача —
спроектировать **отдельный** ходовой модуль, который честно исполняет приказы
корабля по ходам, чтобы разблокировать завершение приказов и привязку
`OrderTakeOff`, `MakeShipEnterStar`, `ShipFreeFlight`, `ShipCanJump`. Код порта
не менялся; новый файл — только этот.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source`; номера строк в
`game/aShip.pas`, `game/aGalaxy.pas`, `game/ThreadCalc.pas`,
`script/aScriptFun.pas`, `core/aMyFunction.pas`, `core/EC_Struct.pas`. Номера
строк порта — по `port/cpp`. Все формулы ниже процитированы, а не выведены
заново.

## 1. Что уже есть в порту

### 1.1 Данные приказа (D39)

`ShipInfo` (`port/cpp/include/srhd/game/script_fun/script_fun.hpp`) уже хранит
полное «зеркало» ордерных полей `TShip`:

| Оригинал | Поле порта | Ссылка |
|---|---|---|
| `TShip.Order` | `order` (`int32`, сырое значение) | `script_fun.hpp:390` |
| `TShip.OrderTarget` | `order_target` (handle, 0 = nil) | `script_fun.hpp:391` |
| `TShip.OrderStateData` | `order_data` (два слова) | `script_fun.hpp:392` |
| `TShip.OrderDestination` | `order_destination_x/y` (`float`) | `script_fun.hpp:393-394` |
| `TShip.OrderAbsolute` | `order_absolute` (`bool`) | `script_fun.hpp:395` |
| `TShip.CurrentStar` | `star` (`int32`) | `script_fun.hpp:368` |
| `TShip.CurrentPlanet` | `planet` (`int32`) | `script_fun.hpp:369` |
| `TShip.Position` | `x`/`y` (`int32`, округление) | `script_fun.hpp:445-446` |
| `TShip.InHyperspace` | `in_hyperspace` (`bool`) | `script_fun.hpp:425` |
| `TShip.AbsoluteScriptOrder` | `absolute_script_order` | `script_fun.hpp:427` |
| `TShip.Speed` | `speed` (кэш) | `script_fun.hpp:462` |
| `TShip.OrderLanding` (D18) | `landing_target`/`landing_absolute` | `script_fun.hpp:385-386` |
| галактические координаты звезды | `StarInfo::x`/`y` (`int32`) | `script_fun.hpp:551-552` |

Координаты корабля — `int32`, потому что их вводили под `CoordX`/`CoordY`
(`SF_CoordX` = `Round(Position.X)`, `aScriptFun.pas:7684`). Оригинальный
`TShip.Position` — `TPointF`, то есть `Single` (`aShip.pas:93`); дробная часть
при мосте в script-fun теряется.

### 1.2 Готовая геометрия и модель приказа

- `simulation::ShipOrder` (`port/cpp/include/srhd/game/simulation/types.hpp:18-27`)
  совпадает с `TShipOrder` (`aShip.pas:35-38`) один в один:
  `kNone=0, kMove=1, kLand=2, kJump=3, kJumpHole=4, kTakeoff=5,
  kFollowShip=6, kTeleport=7`.
- `simulation::Point`/`point_distance`/`point_distance_squared`/`polar_to_point`
  (`types.hpp:9-33`, `src/game/simulation/types.cpp:13-31`).
- `space::PointF` и точная копия `TPointF`-математики
  (`port/cpp/include/srhd/game/space/position.hpp`): `point_distance`,
  `polar_to_point`, `point_bearing_degrees`, `wrap_heading_degrees`,
  `planet_orbit_position`.
- `simulation::estimate_travel_turns` (`ai_orders.hpp:64-75`) — уже перенесённая
  `TShip.EstimateOrderTravelTurns`.
- `turn::StarShip`/`StarTurnState`/`prepare_star_next_day`
  (`include/srhd/game/turn/star_turn.hpp:12-31`,
  `src/game/turn/star_turn.cpp:8-56`): есть `order`, `land_target_index`,
  `docked_to_index` и сброс конфликтующих `kLand`/`kTakeoff`.
- `simulation::detail::random` (`src/game/simulation/detail/random.cpp`)
  повторяет `NextRandomIntRange`/`NextRandomUnitFloat`/`NextRandomFloatRange`
  (`aMyFunction.pas:201-260`), а `core::seeded_random_int_range` — чистую
  `SeededRandomIntRange` (`aMyFunction.pas:141-151`).

### 1.3 Чего нет

- Нет ходового продвижения: `prepare_star_next_day` только чистит конфликты
  приказов, позиции не меняет.
- Нет `BuildOrderMovementPath`/`ProcessMovementStep` (построение пути и
  пошаговое движение).
- Нет счётчика прыжка (`OrderStateData` для `soJump`/`soJumpHole`),
  `InHyperspace`, `TransferToStar`, `ShipsInTransit`.
- Нет прибытия (`arrival`), стыковки (`CurrentPlanet`/`DockedTo`) и завершения
  `soTakeoff`.
- Нет `MovementDirection`, `TransitOriginStar`, `CanLand`, `MovementSpeed`,
  `MovementTurnRate` в `ShipInfo`; `simulation::ShipOrder` в `ShipInfo` хранится
  как `int32`, а не как enum (это осознанно, чтобы писать любое значение).

## 2. Модель оригинала: где что происходит

Важно для дизайна: `TShip.NextDay` (`aShip.pas:2021-2177`) **не двигает**
корабль. Он делает суточное обслуживание и отмену невалидных приказов.
Движение выполняет `TStar.NextDay` (`aGalaxy.pas:11247`):

1. `TShip.NextDay` для каждого корабля (`aGalaxy.pas:11521`;
   `aShip.pas:2021`) — обслуживание, отмена.
2. `BuildOrderMovementPath(Self.MovementStepCount)` для кораблей не в
   гиперпространстве (`aGalaxy.pas:11733`; `aShip.pas:11032`) — строит путь
   на текущий ход.
3. Пошагово `ProcessMovementStep` в цикле шагов (`aGalaxy.pas:13438`;
   `aShip.pas:10626`) — двигает `Position` по узлам пути.
4. `PrepareTurnMovement(StepIndex, RecordFilm)` для каждого корабля
   (`aGalaxy.pas:12085`; `aShip.pas:10071`) — переходы состояний
   (посадка/прыжок/телепорт/взлёт), счётчики, кино.
5. `ClearCompletedTakeoffOrHoleOrder` (`aGalaxy.pas:13613`;
   `aShip.pas:10870`) — завершает `soTakeoff`/`soJumpHole`.
6. В конце хода `TGalaxy.TransferShipsInTransit`
   (`aGalaxy.pas:2609-2629`) — переносит транзитные корабли в целевую звезду.
   Вызывается из `ThreadCalc.ProcessPlayerStarTurn` (`ThreadCalc.pas:95`) и
   `TThreadCalc.Execute` (`ThreadCalc.pas:142`).

Ход игрока: `ThreadCalc.ProcessPlayerStarTurn` (`ThreadCalc.pas:80-97`) вызывает
`PlayerStar.NextDay(RecordFilm)`, затем `Galaxy.CompleteDay`,
затем `Galaxy.TransferShipsInTransit`. Остальные звёзды симулируются в
`TGalaxy.NextDay` (`aGalaxy.pas:2339`).

### 2.1 Общие величины: позиция, скорость, шаг, поворот

```
TShip.Position: TPointF;      // aShip.pas:93, Single X/Y
TShip.MovementSpeed: Double;  // aShip.pas:162
TShip.MovementTurnRate: Double; // aShip.pas:163
```

`RefreshDerivedStats` (`aShip.pas:6350-6356`):

```
MovementTurnRate := RemapClamped(Speed, EngineLevelStats[1].Speed / 2,
                                 EngineLevelStats[8].Speed, 1, 5) * 200 * 0.005;
MovementSpeed    := Speed * 0.005;
```

`TStar.RefreshMovementStepParameters` (`aGalaxy.pas:10600-10612`): в звезде
игрока `MovementStepCount := 200`, `MovementStepScale := 1/200`; в остальных —
`50` и `1/50`.

Длина одного узла пути (`aShip.pas:11210`, `11226`, `11401`):

```
Step := MovementSpeed * 200 * CurrentStar.MovementStepScale;
```

Узлов на ход не больше `MaximumNodes = MovementStepCount`
(`aGalaxy.pas:11733`). Отсюда **суммарное перемещение за ход на прямой без
поворотов и обхода звезды**:

```
MovementSpeed * 200 * MovementStepScale * MovementStepCount
  = (Speed * 0.005) * 200 * (1/MovementStepCount) * MovementStepCount
  = Speed
```

То есть за ход корабль проходит примерно `Speed` единиц системы (это же
неявно предполагает `EstimateOrderTravelTurns`). Но `AppendTurningPath`
тратит узлы на поворот (`TurnStep := MovementTurnRate * 200 *
MovementStepScale`, `aShip.pas:11315`), `AppendStarAvoidingPath` — на обход
звезды, а `soTakeoff`/`soJumpHole`-прибытие делят шаг:
`if (Order = soTakeoff) or (...) then Step := Min(2, Step / 2)`
(`aShip.pas:11402`). Поэтому **реальное перемещение за ход ≤ `Speed`**; для
прямого свободного полёта оно равно `Speed`, для кривого/обходящего — меньше.
Это единственное место, где автономный модуль будет приближением, а не точной
копией (см. §4.4).

### 2.2 `soMove`

Сеттер (`aShip.pas:9864-9878`):

```
if AbsoluteScriptOrder > 0 then Exit;
if not HasPositiveSpeed then begin OrderNone(False); Exit; end;
Order := soMove; OrderDestination := Destination;
OrderAbsolute := Absolute; OrderTarget := nil;
```

Путь: `BuildOrderMovementPath` — ветка `soMove` уходит в
`AppendStarAvoidingPathWithTurnPadding(OrderDestination, MaximumNodes)`
(`aShip.pas:11196-11197`). Пошагово `ProcessMovementStep`
(`aShip.pas:10694-10702`): `AdvancePath`; когда
`Position = OrderDestination`, вызывается `OrderNone(False)`; если путь пуст —
тоже `OrderNone(False)`.

Итог для модуля: каждый ход двигать к `OrderDestination` на
`min(Speed, distance)`, при достижении — `order := kNone`, `order_target := 0`,
`order_absolute := false`.

### 2.3 `soJump`

Сеттер (`aShip.pas:9911-9926`):

```
if (AbsoluteScriptOrder > 0) or (CurrentStar = Star) then Exit;
if not HasPositiveSpeed then begin OrderNone(False); Exit; end;
Order := soJump; OrderTarget := Star; OrderAbsolute := Absolute;
OrderDestination := GetJumpDeparturePoint(Star);
OrderStateData := CalculateJumpTravelDays(CurrentStar, Star);
```

Формулы:

```
// GetJumpDeparturePoint, aShip.pas:9880-9890
Angle  := HeadingDegreesToRadians(
            PointBearingDegrees(CurrentStar.Position, Destination.Position) +
            SeededRandomIntRange(-4, 4,
              (CurrentStar.GenerationSeed + Seed) * Destination.GenerationSeed));
Radius := CurrentStar.ComputeMapDiameter / 2;
Result := (Trunc(Sin(Angle)*Radius), Trunc(-Cos(Angle)*Radius));

// CalculateJumpTravelDays, aShip.pas:9904-9909
Result := Max(2, Round(PointDistance(Origin.Position, Destination.Position) * 0.1) + 1);

// ComputeMapDiameter, aGalaxy.pas:10617-...
// если есть планеты: Round(lastPlanet.Orbit.Radius + lastPlanet.Radius + 800) * 2
// иначе:            (SystemRadius + 800) * 2
```

`Round` — делфийский (половина к чётному); в порту есть `delphi_round`.

Фаза 1 — выход к точке прыжка. `BuildOrderMovementPath` (`aShip.pas:11161-11195`)
сравнивает `Position.X²+Y²` с `(ComputeMapDiameter/2 - 400)²` и требует, чтобы
пеленг на цель отличался от направления от центра не более чем на `5°`
(`aShip.pas:11167-11174`). Если да и корабль уже развёрнут — вызывается
`AppendHyperspaceTransitionPath(1)` и ставится `JumpDeparturePathCommitted := True`
(`aShip.pas:11179-11181`); иначе — обычное движение к `OrderDestination`.
`PrepareTurnMovement` при `JumpDeparturePathCommitted` переписывает
`OrderDestination := MakePointF(0, 0)` (`aShip.pas:10296-10298`).

Фаза 2 — вход в гиперпространство (`ProcessMovementStep`, `aShip.pas:10783-10815`):

```
if not InHyperspace and (MovementPath.ActiveHead <> nil) then
begin
  AdvancePath;
  if (OrderDestination.X = 0) and (OrderDestination.Y = 0)
     and (MovementPath.ActiveHead = nil) then
  begin
    InHyperspace := True;                 // aShip.pas:10791
    ...
    Fuel := GetFuelTanks.Fuel -
            Integer(Round(PointDistance((OrderTarget as TStar).Position,
                                        CurrentStar.Position)));
    GetFuelTanks.Fuel := Fuel;            // aShip.pas:10802-10803
    if GetFuelTanks.Fuel < 0 then GetFuelTanks.Fuel := 0;
    RefreshDerivedStats(True);
    Galaxy.ShipsInTransit.Add(Self);      // aShip.pas:10811
    CurrentStar.HandleObjectLeavingStar(Self); // aShip.pas:10812
  end;
end;
```

Фаза 3 — перенос в целевую звезду в конце хода
(`TGalaxy.TransferShipsInTransit`, `aGalaxy.pas:2609-2629`):

```
if Ship.OrderTarget is TStar then Ship.TransferToStar(Ship.OrderTarget as TStar)
else ... // дыра, направление по OrderStateData shr 16
```

`TransferToStar` (`aShip.pas:2874-2902`) удаляет корабль из старого
`Star.Ships`, добавляет в новый, ставит `CurrentStar := Star`; при смене звезды
`TransitOriginStar := CurrentStar` (старая). Рекурсивно переносит все
`Ship.DockedTo = Self`. `InHyperspace` не трогает.

Фаза 4 — обратный отсчёт в целевой звезде
(`PrepareTurnMovement`, `aShip.pas:10355-10412`). Корабль уже в `Star.Ships`
целевой звезды и `InHyperspace = True`, поэтому каждый ход:

```
Dec(OrderStateData);                                  // aShip.pas:10367
if (Cardinal(OrderStateData) > 1) and not AbductedByPirateClan then
begin
  Dec(OrderStateData, Min(CountActiveArtefacts(Ord(t_ArtGiperJump)) *
      (Integer(CanBoostArtefact(Ord(t_ArtGiperJump), nil, False)) + 1),
      Cardinal(OrderStateData)));
  OrderStateData := Max(1, Int64(Cardinal(OrderStateData)));
end;
if OrderStateData <= 0 then                           // aShip.pas:10375
begin
  InHyperspace := False;
  Distance := -(CurrentStar.ComputeMapDiameter / 2 + 0);
  Angle := HeadingDegreesToRadians(WrapHeadingDegrees(
             MovementDirection + Abs(CurrentStar.GenerationSeed + Seed) mod 10 - 5));
  Position.X := Sin(Angle) * Distance;                // aShip.pas:10394-10395
  Position.Y := -Cos(Angle) * Distance;
  OrderNone(True);                                    // aShip.pas:10405
  Order := soMove;                                    // aShip.pas:10406
  AppendHyperspaceTransitionPath(-1);                 // aShip.pas:10408
  ...
end;
```

То есть прыжок — это: выход к кольцу → `InHyperspace` + списание топлива +
`ShipsInTransit` → мгновенный `TransferToStar` в конце хода → `OrderStateData`
ходов «невидимости» в целевой звезде → появление на кольце и переход в
`soMove`. `OrderStateData` для прыжка — целое число дней, а не два слова.

Проверки перед прыжком (только у игрока/сломанного движка):

- `TShip.NextDay` (`aShip.pas:2110-2117`): если движок сломан
  (`BrokenFlag <> 0`) и `Order = soJump`, и
  `GetFuelLimitedJumpRange < Round(PointDistance(target, current))`, то
  уведомление и `OrderMove(OrderDestination, False)`.
- `PrepareTurnMovement` (`aShip.pas:10129-10137`): если игрок, `soJump`,
  `InNormalSpace`, и `GetFuelTanks.Fuel < Round(distance)`, то уведомление и
  `OrderMove(OrderDestination, False)`.
- `GetFuelLimitedJumpRange` (`aShip.pas:6079-6086`):
  `Min(GetFuelTanks.Fuel + GetOwnStatBonus(bonFuel), GetJumpRange)`;
  `GetJumpRange` (`aShip.pas:6088-6096`) = `CalculateEngineJumpRange(engine)`,
  а при `BrokenFlag <> 0` — `* 0.6`.

### 2.4 `soJumpHole`

Сеттер (`aShip.pas:9928-9947`):

```
Order := soJumpHole; OrderTarget := Hole; OrderAbsolute := Absolute;
if CurrentStar = Hole.Star1 then begin
  OrderDestination := Hole.Position1; OrderStateData := 2;
end else begin
  OrderDestination := Hole.Position2; OrderStateData := $10002;
end;
```

`OrderStateData` — два слова: младшее — счётчик дней, старшее — направление
(`0` = вылет из `Star1` в `Star2`, `<>0` = из `Star2` в `Star1`).
`TransferShipsInTransit` выбирает звезду по `OrderStateData shr 16`
(`aGalaxy.pas:2623-2624`).

Вход в гиперпространство — `ProcessMovementStep` (`aShip.pas:10817-10841`): когда
`Position = OrderDestination`, ставит `InHyperspace := True`,
`ShipsInTransit.Add`, `HandleObjectLeavingStar` (топливо не тратится).

Обратный отсчёт (`PrepareTurnMovement`, `aShip.pas:10493-10520`) трогает только
младшее слово:

```
Countdown := OrderStateData and $FFFF;
Dec(Countdown);
OrderStateData := ((OrderStateData shr 16) shl 16) or Countdown;
if Countdown <= 0 then
begin
  InHyperspace := False;
  if (OrderStateData shr 16 = 0) and (Hole.Star1 <> Hole.Star2)
    then Point := Hole.Position2 else Point := Hole.Position1;
  Position := Point;
  ... // случайное направление и точка на 400 от дыры
  OrderStateData := -65536;
  OrderTarget := nil;
  BuildOrderMovementPath(1000);        // aShip.pas:10511
  ...
end;
```

После этого `ClearCompletedTakeoffOrHoleOrder` (`aShip.pas:10874-10875`) при
`OrderStateData = -65536` делает `OrderNone(True)`. Завершение —
`IsTravelCompletionPathReady` (`aShip.pas:10887-10895`) проверяет
`not InNormalSpace`/`OrderStateData = -65536`.

### 2.5 `soLand`

Сеттер (`aShip.pas:9964-9983`): `Order := soLand`, `OrderTarget := Location`,
`OrderDestination := (0, 0)`, проверка `HasPositiveSpeed`.

Путь (`BuildOrderMovementPath`, `aShip.pas:11075-11120`): для планеты цель —
`Planet.PredictPosition(Steps)` плюс внутренний/внешний радиус
(`OuterRadius := GraphicRadius + 150`, `InnerRadius := GraphicRadius + 50`);
для корабля — позиция цели (`Ship.Position`) или точка за 200 от неё.

`PrepareTurnMovement` (`aShip.pas:10165-10205`) вычисляет `CanLand`:

```
if OrderTarget is TShip then
  CanLand := PointDistanceSquared(MovementPath.ActiveTail.Position,
              AddPointsF(Target.Position, OrderDestination)) <= 0
else
  CanLand := PointDistanceSquared(MovementPath.ActiveTail.Position,
              Planet.PredictPosition(CurrentStar.MovementStepCount)) <=
            Sqr(Planet.GraphicRadius) + 1;
OrderStateData := 0;
if CanLand then OrderStateData := 1;   // aShip.pas:10184, 10197
```

Завершение — `ProcessMovementStep` (`aShip.pas:10703-10748`): когда путь у
конца и `OrderStateData = 1`:

```
if OrderTarget is TShip then DockedTo := OrderTarget as TShip
else begin CurrentPlanet := OrderTarget as TPlanet; ... end;
OrderNone(True);                        // aShip.pas:10733
```

### 2.6 `soTakeoff`

Сеттер (`aShip.pas:9985-10050`): `OrderNone(False)`; если
`CurrentPlanet <> nil` — `Position := CurrentPlanet.GetPosition`, затем
случайная точка на 400 от планеты по `SeededRandomIntRange(0,360,
CurrentPlanet.GenerationSeed * Seed * Galaxy.CurrentTurn * (Attempt+1))`,
`MovementDirection` с разбросом `±5°`. Иначе, если `DockedTo <> nil` —
позиция дока (или его планеты), точка на 400 по seed `(DockedTo.Seed + Seed)`.
`Order := soTakeoff`.

`PrepareTurnMovement` (`aShip.pas:10528-10531`) каждый ход обнуляет
`DockedTo`/`CurrentPlanet`. `ProcessMovementStep` (`aShip.pas:10843-10846`)
двигает путь. Завершение — `ClearCompletedTakeoffOrHoleOrder`
(`aShip.pas:10874`) в конце ходового прохода (`aGalaxy.pas:13613`): при
`Order = soTakeoff` вызывается `OrderNone(True)`. Фактически взлёт длится один
ход; при `QueuedTravelTarget` у игрока внутри `PrepareTurnMovement`
(`aShip.pas:10538-10560`) он сразу превращается в `soJump`.

### 2.7 `soFollowShip`

Сеттер (`aShip.pas:10052-10060`): `OrderNone(False)`; `Order := soFollowShip`;
`OrderTarget := Ship`; `OrderStateData := FollowMode` (байт);
`OrderAbsolute := Absolute`.

Движение следования — в `TStar.NextDay`, а не в обычном пути: `soFollowShip`
строит путь в Stage 10-14 (`aGalaxy.pas:11725-11937`): точка позади цели
(`PointBehindHeading`, `CalculateFollowRadius`), репульсия (Stage 13,
`aGalaxy.pas:11859-11907`), удержание в `SafeRadius` (Stage 14,
`aGalaxy.pas:11909-11934`). `ProcessMovementStep` только двигает готовый путь
(`aShip.pas:10847-10856`). Приказ **не** завершается сам по себе; он
снимается отменой/новым приказом. `GetEffectiveFollowMode` и
`CalculateFollowRadius` уже перенесены в `simulation::ai_orders`
(`ai_orders.cpp:63-126`).

### 2.8 Отмена и невалидность

`TShip.NextDay` (`aShip.pas:2033-2035`): для `soFollowShip`, если цель враждебна
(`GetRelationLevelToShip > rlHostile`) и не партнёр/не игрок/нет
script-control — `OrderNone(False)`.

`CancelInvalidTravelOrder` (`aShip.pas:3068-3088`):

```
if IsOutsideStarSpace then Exit;
if (OrderTarget is TShip) and ((OrderTarget as TShip).CurrentStar <> CurrentStar) then Cancel;
if (GetEngine = nil) or (GetFuelTanks = nil) then Cancel;
if (CalculateSpeed <= 0) and (Order <> soTeleport) then Cancel;
// Cancel: if GetPlayer = Self then PendingPlayerFollowTarget := nil; OrderNone(False);
```

Дополнительно `TShip.NextDay` (`aShip.pas:2110-2117`) и
`PrepareTurnMovement` (`aShip.pas:10129-10137`) переводят невыполнимый `soJump`
в `soMove` (сломанный движок / не хватает топлива у игрока). Это нужно
воспроизвести в модуле, иначе `soJump` зависнет.

### 2.9 Оценка ходов

`TShip.EstimateOrderTravelTurns` (`aShip.pas:3362-3376`):

```
soMove / soJump / soJumpHole:
  Round(PointDistance(OrderDestination, Position) / (Speed + 1)) + 1
soLand / soFollowShip:
  Round(PointDistance(targetPos, Position) / (Speed + 1)) + 1
иначе 0
```

Уже перенесено как `estimate_travel_turns` (`ai_orders.cpp:113-141`) и
используется в script-fun (`script_fun.cpp:722-748`).

## 3. Сводная таблица переходов

| Приказ | Условие завершения | Действие | Ссылка |
|---|---|---|---|
| `kMove` | `Position = OrderDestination` или путь пуст | `OrderNone(False)` | `aShip.pas:10694-10702` |
| `kJump` (выход) | `OrderDestination=(0,0)` и путь пуст | `InHyperspace=True`; топливо `−Round(dist)`; `ShipsInTransit`; `LeaveStar` | `aShip.pas:10783-10815` |
| `kJump` (транзит) | конец хода | `TransferToStar(OrderTarget)`; очистка списка | `aGalaxy.pas:2609-2629` |
| `kJump` (отсчёт) | `Dec(OrderStateData)`, при `<= 0` | `InHyperspace=False`; позиция на кольце; `OrderNone`; `Order=soMove` | `aShip.pas:10355-10412` |
| `kJumpHole` (выход) | `Position = OrderDestination` | `InHyperspace=True`; `ShipsInTransit` | `aShip.pas:10817-10841` |
| `kJumpHole` (транзит) | конец хода | `TransferToStar` по старшему слову | `aGalaxy.pas:2623-2624` |
| `kJumpHole` (отсчёт) | `Dec` младшего слова, при `<= 0` | позиция у дыры; `OrderStateData=-65536`; `BuildOrderMovementPath` | `aShip.pas:10493-10520` |
| `kJumpHole` (финал) | `OrderStateData=-65536` | `OrderNone(True)` | `aShip.pas:10874-10875` |
| `kLand` | путь у конца и `CanLand` | `DockedTo` или `CurrentPlanet`; `OrderNone(True)` | `aShip.pas:10703-10748` |
| `kTakeoff` | конец ходового прохода | `OrderNone(True)`; сброс `DockedTo/CurrentPlanet` | `aShip.pas:10528-10531`, `10874` |
| `kFollowShip` | нет автозавершения | снимается отменой/новым приказом | `aShip.pas:10847-10856` |
| `kTeleport` | `OrderStateData<=0` и цель = текущая звезда | `Position=OrderDestination`; `OrderNone` | `aShip.pas:10250-10262`, `10749-10782` |

## 4. Предлагаемый автономный модуль

### 4.1 Файлы и библиотека

Новая библиотека `srhd_game_travel` (не трогая `srhd_game_turn` и
`srhd_game_script_fun`):

```
include/srhd/game/travel/travel_types.hpp      // ShipTravelState, TravelTarget, TravelWorld
include/srhd/game/travel/travel_step.hpp       // advance_ship_order, хелперы
src/game/travel/travel_types.cpp
src/game/travel/travel_step.cpp
tests/game/travel/travel_simulation_tests.cpp
```

Зависимости: `srhd_game_space` (точный `TPointF` и углы),
`srhd_game_simulation` (`ShipOrder`, `Point`, `estimate_travel_turns`),
`srhd_core` (`seeded_random_int_range`). Это чистая библиотека без script-fun,
без рендера, без глобального состояния. Добавляется в `CMakeLists.txt` как
`srhd_game_travel` и `travel_simulation_tests` по образцу `srhd_game_turn`
(`CMakeLists.txt:152-159`) и `turn_core_tests` (`:315-318`).

### 4.2 Минимальное состояние корабля

`ShipTravelState` — POD, зеркалит D39-поля плюс то, что нужно движению:

```
struct ShipTravelState {
  // геометрия/скорость
  space::PointF position;                 // TShip.Position (Single)
  double movement_direction_deg = 0.0;    // TShip.MovementDirection
  double movement_speed = 0.0;            // Speed * 0.005
  double movement_turn_rate = 0.0;        // MovementTurnRate (для кривых путей)
  int speed = 0;                          // TShip.Speed

  // приказ (D39)
  simulation::ShipOrder order = simulation::ShipOrder::kNone;
  std::uint32_t order_target = 0;         // handle цели (0 = nil)
  std::uint32_t order_data = 0;           // OrderStateData (два слова для hole)
  space::PointF order_destination;        // OrderDestination
  bool order_absolute = false;
  bool jump_departure_committed = false;

  // состояние перемещения/перехода
  bool in_hyperspace = false;
  bool docked = false;                    // DockedTo <> nil
  bool on_planet = false;                 // CurrentPlanet <> nil
  bool afterburner = false;               // влияет на MovementSpeed (см. §8)
  int current_star = -1;                  // CurrentStar
  int transit_origin_star = -1;           // TransitOriginStar
  int landing_target = -1;                // текущая цель посадки (планета/корабль)
  std::uint32_t seed = 0;                 // TShip.Seed
  bool is_player = false;

  // топливо/движок (минимально)
  bool has_engine = false;
  bool engine_broken = false;
  int engine_jump_range = 0;              // GetJumpRange
  int fuel = 0;
  int fuel_capacity = 0;
  bool has_fuel_tank = false;
};
```

`TravelTarget` — типизированная резолвация `OrderTarget`, потому что в
оригинале это полиморфный `TObject`:

```
enum class TargetKind { kNone, kPoint, kStar, kPlanet, kShip, kHole };
struct TravelTarget {
  TargetKind kind = TargetKind::kNone;
  std::size_t index = 0;     // индекс в соответствующем ростере
  space::PointF point;       // для kPoint и для денормализованной позиции
};
```

`TravelWorld` — read-only доступ к тому, чего у корабля нет:

```
struct TravelWorld {
  struct Star {
    space::PointF galaxy_position;   // TStar.Position (галактическая)
    int map_diameter = 0;            // ComputeMapDiameter
    std::uint32_t generation_seed = 0;
    bool is_player_star = false;     // для MovementStepCount/Scale
  };
  std::vector<Star> stars;
  // резолв цели: position/predict, radius/seed для планеты, скорость/позиция
  // для корабля, Position1/2 и Star1/2 для дыры.
  std::function<space::PointF(std::size_t, int steps)> planet_position;
  std::function<space::PointF(std::size_t)> ship_position;
  std::function<int(std::size_t)> planet_graphic_radius;
  std::uint32_t galaxy_generation_seed = 0;
  std::int32_t current_turn = 0;
  bool chaotic_random = false;       // см. §8
  // для chaotic: указатель на глобальный RNG Delphi Random
  std::function<int(int,int)> chaotic_int_range;
};
```

### 4.3 API

Ядро — чистая функция, один вызов на корабль на ход:

```
struct TravelStepContext {
  bool is_player_star = false;   // MovementStepCount 200/50
  bool is_player = false;
  bool can_predict_planet = true;
};

struct TravelStepResult {
  bool entered_hyperspace = false;
  bool transferred = false;      // нужен TransferToStar
  int transfer_star = -1;        // OrderTarget / Star2 / Star1
  bool arrived = false;
  bool docked = false;
  int docked_to = -1;
  bool landed = false;
  int landed_planet = -1;
  bool order_completed = false;
  bool order_cancelled = false;
  bool converted_jump_to_move = false;
  std::int64_t fuel_spent = 0;
};

TravelStepResult advance_ship_order(ShipTravelState& ship,
                                    const TravelTarget& target,
                                    const TravelWorld& world,
                                    const TravelStepContext& ctx) noexcept;
```

Внутри — `switch (ship.order)` с функциями `advance_move`, `advance_jump`,
`advance_jump_hole`, `advance_land`, `advance_takeoff`, `advance_follow`,
`apply_travel_cancellation`. Все они работают только с переданным состоянием и
не знают о script-fun.

Дополнительно (чистые хелперы, тестируемые отдельно):

```
space::PointF jump_departure_point(const TravelWorld::Star& origin,
                                   const TravelWorld::Star& dest,
                                   std::uint32_t ship_seed) noexcept;
int calculate_jump_travel_days(space::PointF origin, space::PointF dest) noexcept;
int jump_ring_radius(int map_diameter) noexcept; // map_diameter/2 - 400
int fuel_limited_jump_range(int fuel, int bonus, int jump_range) noexcept;
```

### 4.4 Честное приближение движения

Оригинал двигает по узлам `MovementPath`, поэтому на кривом/обходящем пути
точное перемещение за ход не сводится к одной формуле. Для автономного модуля
предлагается детерминированная модель:

- прямая без препятствий: за ход `min(Speed, distance)` к `OrderDestination`
  (вывод из §2.1, точное совпадение с суммой шагов на прямой);
- `soTakeoff`/прибытие из дыры: половинный шаг `Min(2, Speed/2)`
  (`aShip.pas:11402`) или, на уровне хода, `min(2, Speed/2)` за первый ход;
- кривые/обход звезды/коллизии — **не моделируются** в первой версии; это
  задокументированное приближение (реальное перемещение ≤ `Speed`). Если нужен
  более точный результат, позже добавить `MovementTurnRate` и обход звезды,
  но это уже второй этап.

Это единственная «не-точная» часть; все переходы состояний, счётчики,
топливо и формулы точек/дней воспроизводятся дословно.

### 4.5 Мост в script_fun (позже, не в этой задаче)

Схема: script-fun пишет только поля D39 (уже умеет). Ходовой слой:

1. На старте хода собрать `ShipTravelState` из `ScriptFunState` (`order`,
   `order_target`, `order_data`, `order_destination_*`, `x/y`, `speed`,
   `star`, `in_hyperspace`, `seed`) и резолвить `TravelTarget`.
2. Вызвать `advance_ship_order` для каждого корабля в звезде.
3. Применить результат: обновить `x/y` (`round` из `space::PointF`), `order`,
   `order_data`, `in_hyperspace`, `star`, `planet`; обработать
   `transferred` (эквивалент `TransferToStar` + рекурсия `DockedTo`),
   `docked`/`landed`, `order_completed`.
4. Script читает обратно через `ShipOrder`/`ShipOrderObj`/`ShipOrderData1/2`,
   `ShipStar`, `ShipInPlanet`, `ShipInSpace` — без новых биндингов.

Никаких правок `script_fun.*` на первом этапе: мост живёт в `srhd_game_turn`
или новом `srhd_game_travel_bridge`, который зависит и от script-fun, и от
travel.

## 5. Что разблокирует и в каком порядке

1. **Завершение `OrderMove`** (`soMove`) — самый простой и сразу проверяет
   модель: `order → kNone` на прибытии, позиция меняется по ходам. Нужен только
   `Speed`, позиция, цель.
2. **`OrderJump`/`soJump`** — счётчик `OrderStateData`, топливо,
   `InHyperspace`, `TransferToStar`, прибытие. Это же даёт корректный
   `ShipInStar` после прыжка и снимает зависший `soJump`.
3. **`MakeShipEnterStar`** — ставит корабль прямо в транзитное состояние
   (`InHyperspace=True`, `OrderStateData=State`, `TransitOriginStar=Origin`,
   `MovementDirection=bearing(Origin→Star)`, `aScriptFun.pas:10118-10142`).
   Модуль даёт этому состояние прибытия/отсчёта; сам биндинг — тонкая обёртка.
4. **`OrderLanding`/`soLand`** — стыковка к планете/кораблю, `DockedTo`/
   `CurrentPlanet`, завершение.
5. **`OrderTakeOff`/`soTakeoff`** — сеттер требует геометрию планеты/дока и seed
   (RNG), а модуль даёт завершение за один ход. Сначала нужны позиция планеты и
   seed, затем биндинг.
6. **`OrderJumpHole`/`soJumpHole`** — после появления `THole` (D38 уже есть
   `HoleInfo`) и выбора стороны по старшему слову.
7. **`ShipCanJump`** — **не** разблокируется одним travel-модулем: нужна связь
   корабля с движком/топливом (`GetJumpRange`, `GetFuelLimitedJumpRange`).
   Модуль может отдавать `engine_jump_range`/`fuel`, но сама проверка — это
   оборудование (`aScriptFun.pas:1842-1877`).
8. **`ShipFreeFlight`** — **не** разблокируется travel-модулем: нужны
   подклассы `TShip` и их `NextDayLogic`/`SelectEnemyShipInStar`/
   `EngageEnemyShip` (`aScriptFun.pas:12744-12767`; базовый `NextDayLogic` пуст,
   `aShip.pas:2179-2183`). Модуль — необходимая, но не достаточная база.

## 6. План тестов (детерминированный)

Стиль `tests/game/turn/star_turn_tests.cpp` (простые `check(...)`, без gtest):

- **move**: `speed=5`, `position=(0,0)`, `destination=(60,0)` → за ход
  `x=5`; через 12 ходов `x=60`, `order=kNone`, `order_target=0`.
  `speed=0` → `order=kNone` (сеттер/отмена).
- **move overshoot**: `destination=(3,0)`, `speed=5` → за один ход прибытие,
  `x=3`, `order=kNone`.
- **jump days**: `origin=(0,0)`, `dest=(30,0)` →
  `Max(2, Round(3.0)+1) = 4`; после 4 отсчётов — прибытие.
  `dest=(10,0)` → `Max(2, Round(1)+1)=2`.
- **jump departure point**: для заданного seed — точка на
  `map_diameter/2`, угол = пеленг ± `SeededRandomIntRange(-4,4,...)`;
  при `chaotic=false` детерминирована, при `chaotic=true` идёт через
  инъектированный RNG.
- **jump fuel**: `fuel=100`, `dist=30` → `fuel_spent=30`, `fuel=70`;
  `fuel=10`, `dist=30` → `fuel=0` (кламп), но прыжок по `ProcessMovementStep`
  всё равно входит в гиперпространство (проверка топлива — только у игрока и
  только до входа).
- **jump engine broken**: `engine_broken=true`, `order=kJump`,
  `fuel_limited_range < dist` → `order=kMove`, `converted_jump_to_move=true`.
- **jump hole direction**: `OrderStateData=2` → `Star2`;
  `$10002` → `Star1`; младшее слово декрементируется, старшее сохраняется.
- **land planet**: путь до `GraphicRadius`, `CanLand` → `landed=true`,
  `landed_planet`, `order=kNone`.
- **land ship**: `docked=true`, `docked_to`, `order=kNone`.
- **takeoff**: из планеты `order=kTakeoff` → за один ход `order=kNone`,
  `position != planet_position`, `DockedTo/CurrentPlanet` сброшены.
- **cancel**: цель-корабль ушла в другую звезду → `order=kNone`;
  `has_engine=false`/`has_fuel_tank=false` → `order=kNone`;
  `speed<=0` (кроме `kTeleport`) → `order=kNone`.
- **follow cancel**: цель враждебна, корабль не партнёр/игрок →
  `order=kNone` (нужен флаг отношения; иначе вынести в отдельную политику).
- **determinism**: одинаковые входы → побайтно одинаковый результат; RNG-поля
  не меняются, если не вызывался инъектированный RNG.
- **chaotic**: при `chaotic=true` `jump_departure_point` использует
  переданный `chaotic_int_range`, а не `seed`.

Запуск: `ctest` (Release и ASan/Debug), отдельно
`travel_simulation_tests`.

## 7. Интеграционный чеклист

- [ ] Вынести `ShipTravelState`/`TravelTarget`/`TravelWorld` в
      `include/srhd/game/travel/`; реализовать чистые хелперы.
- [ ] Реализовать `advance_ship_order` для `kMove` и тесты.
- [ ] Добавить `kJump`/`kJumpHole`: дни, топливо, `InHyperspace`,
      `transferred`, прибытие.
- [ ] Добавить `kLand`/`kTakeoff` и `kFollowShip` (движение по цели).
- [ ] Отмена (`apply_travel_cancellation`) по `CancelInvalidTravelOrder`,
      `TShip.NextDay` и низкому топливу/сломанному движку.
- [ ] Собрать `srhd_game_travel` standalone и прогнать
      `travel_simulation_tests` (Release + ASan) **до** любой привязки.
- [ ] Расширить `turn::StarShip`/`StarTurnState` (или отдельный
      `StarTravelRoster`) полями D39 + `in_hyperspace`, `transit_origin`,
      `movement_direction`, `seed`, `x/y`.
- [ ] Написать мост `script_fun → travel → script_fun` (копирование полей,
      `TransferToStar` с рекурсией по `DockedTo`, округление `x/y`).
- [ ] Добавить `OrderTakeOff`, `MakeShipEnterStar`, обновить
      `OrderJump`/`OrderLanding`/`OrderNone` (сейчас упрощены).
- [ ] `ShipCanJump` — отдельно, после появления `has_engine`/`jump_range`.
- [ ] `ShipFreeFlight` — отдельно, после подклассов/AI.
- [ ] Регресс: корпус скриптов (счётчик неизвестных), Vita3K-прогон,
      `verify_vita_run.py`.
- [ ] Save/load: добавить новые поля в `save_state`/`save_manager`.

## 8. Известные сложные места

- **Топливо/движок.** `soJump` считает топливо как
  `Fuel − Round(расстояние)` (`aShip.pas:10800-10804`), но проверки до прыжка
  используют `GetFuelLimitedJumpRange = Min(Fuel + bonFuel, GetJumpRange)`
  (`aShip.pas:6079-6086`), а `GetJumpRange` зависит от
  `CalculateEngineJumpRange` и `BrokenFlag*0.6` (`aShip.pas:6088-6096`). В
  `ShipInfo` сейчас есть только `fuel`/`fuel_capacity` и `speed`, без
  `has_engine`/`jump_range`/бонусов. Без модели оборудования честно можно
  списать топливо, но нельзя проверить «хватает ли на прыжок».
- **`IshOdds`.** В предоставленном `source/` идентификатора `IshOdds` нет
  (`grep -ri ishodds` пуст). Похоже, это термин из брифа, а не имя из
  декомпиляции; нужно уточнить, что имеется в виду (возможно, один из
  глобальных RNG/шансов). Пока не закладывать в формулы.
- **Chaotic random.** `SeededRandomIntRange` при
  `Galaxy.IsChaoticRandomEnabled` игнорирует переданный seed и берёт глобальный
  `Random` (`aMyFunction.pas:141-151`); то же у `NextRandomIntRange`
  (`:201-218`). Порт `core::seeded_random_int_range` — чистая функция, поэтому
  в chaotic-режиме нужен инъектированный глобальный RNG
  (`TravelWorld::chaotic_int_range`), иначе расхождение с оригиналом.
- **По-звёздные ростеры.** Оригинал держит `CurrentStar.Ships` и
  `TransferToStar` рекурсивно переносит `DockedTo`
  (`aShip.pas:2874-2902`). В script-fun корабли лежат плоско с полем `star`;
  для точного `TransferToStar` и `ShipsInTransit` нужен либо ростер, либо
  фильтр по `star` и явный список транзита.
- **`TTranclucator`/телепорт.** `soTeleport` (`aShip.pas:10206-10286`,
  `10749-10782`) и `TTranclucator` (следование за владельцем,
  `aShip.pas:10587-10620`) — отдельная ветка; её нельзя свести к обычному
  travel-модулю без модели владельца (`OwnerShip`/`FollowOwner`).
- **Кривые/обход/коллизии.** `AppendTurningPath`/`AppendStarAvoidingPath`/
  `AvoidShipPathCollisions` влияют на реальное перемещение; автономный модуль
  первой версии даёт `≤ Speed` и не воспроизводит траекторию. Это осознанное
  приближение.
- **Делфийский `Round`.** `CalculateJumpTravelDays` и `EstimateOrderTravelTurns`
  используют банковское округление; в порту есть `delphi_round`
  (`script_fun.cpp:528`) — использовать его, а не `std::round`.
- **Save/load.** Приказ сохраняется как `Order` + `OrderTarget.Id` +
  `OrderStateData` + `OrderDestination` (`aShip.pas:1095-1111`,
  `1221-1222`, `1370`, `1395`); `ShipsInTransit` — списком id
  (`aGalaxy.pas:1307-1308`, `1770`). Порт должен сохранять/грузить
  `in_hyperspace`, `transit_origin`, `order_data`, `order_destination`,
  позицию и направление, иначе прыжок «потеряется» после загрузки.
- **Тип `OrderTarget`.** В оригинале это полиморфный `TObject`
  (корабль/планета/звезда/дыра). В порту — handle; резолв типа обязателен до
  вызова модуля, иначе `kLand`/`kJump`/`kJumpHole` не отличить.
- **`AfterburnerActive`.** Влияет на `MovementSpeed` через `CalculateSpeed`
  (`aShip.pas:13557`) и на `EstimateOrderTravelTurns`; без модели
  оборудования форсаж не воспроизводится точно.

## 9. Открытые вопросы

1. **Где жить модулю:** отдельная `srhd_game_travel` (рекомендуется, чистая и
   тестируемая) или расширение `srhd_game_turn`? Если travel вызывает
   `TransferToStar`, ему нужен доступ к ростерам звёзд — это либо `TravelWorld`,
   либо `turn`.
2. **Где хранить состояние:** в `ShipInfo` (script-fun), в `models::Ship` или в
   отдельном `ShipTravelState`? Рекомендуется отдельный POD + синхронизация на
   границе хода, чтобы не раздувать `ShipInfo` и не ломать D39-тесты.
3. **Точность позиции:** `ShipInfo::x/y` — `int`. Держать ли в travel
   `space::PointF` (float) и округлять только при записи в script-fun? Иначе
   накопленная ошибка съест мелкие перемещения.
4. **Модель прыжка:** воспроизводить ли дословно «перенос в конце хода, отсчёт в
   целевой звезде, затем появление» (как в оригинале), или упростить до
   «отсчёт в исходной звезде, затем перенос»? Первое честнее, но требует
   `ShipsInTransit` и `InHyperspace` в промежуточном состоянии.
5. **`soTakeoff` за один ход.** Оригинал снимает `soTakeoff` в
   `ClearCompletedTakeoffOrHoleOrder` в конце того же прохода
   (`aGalaxy.pas:13613`). Воспроизводить ли это буквально (взлёт = 1 ход) или
   держать приказ до конца пути?
6. **Топливо.** Обязательна ли проверка `GetFuelLimitedJumpRange` в модуле, если
   `ProcessMovementStep` её не делает? Похоже, это только UI-уведомление и
   защита игрока; нужно решить, включать ли в автономный модуль или оставить
   script-fun/экипировке.
7. **`IshOdds`.** Что это за сущность? В `source/` её нет; уточнить у автора
   брифа, прежде чем закладывать в дизайн.
8. **Chaotic RNG.** Где взять глобальный `Random` Delphi в порте
   (`core::random_int_range` уже есть) и как прокинуть его в `TravelWorld`?
9. **Синхронизация `landing_target` (D18) и `order_target`.** Оставить зеркало
   (проще для тестов) или мигрировать на общее поле?
10. **`kFollowShip` без AI.** Следование требует `GetEffectiveFollowMode`,
    `CalculateFollowRadius` (уже в `simulation::ai_orders`) и репульсии из
    `TStar.NextDay`. Делать ли репульсию в travel-модуле или оставить на
    будущий AI-слой?

## 10. Итог

Автономный модуль должен воспроизводить **переходы состояний** дословно
(счётчики, топливо, `InHyperspace`, `TransferToStar`, посадка/взлёт) и
**прямолинейное перемещение** как `min(Speed, distance)` за ход. Это
разблокирует завершение `soMove`/`soJump`/`soLand`/`soTakeoff` и даёт честную
базу для `MakeShipEnterStar`; `ShipCanJump` ждёт модель оборудования, а
`ShipFreeFlight` — подклассы/AI. Кривые пути, обход звёзд и коллизии —
задокументированное приближение первого этапа.
