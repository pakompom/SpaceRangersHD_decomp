# A9b — аркада: навигация по зонам и пять боевых манёвров

Планировочный документ, не срез: `port/cpp`, тесты и другие документы не
менялись, коммитов нет. Новый файл — только этот. Документ уточняет подфазы
**A9b2 (навигация)** и **A9b3 (манёвры)** из `docs/a9b-arcade-extensions-plan.md`
и опирается на уже слитый A9a: `World::step`, `Ship`, зоны, stop-линии,
сферическая математика, простой ближайший враг
(`port/cpp/src/game/arcade/world.cpp:302-335`, `world.cpp:389-402`).

Обозначения: `ab_ShipAI.pas:472` — строка Pascal из
`SRHDW-release-2025-10-13/source/arcade`; `world.cpp:389` — строка порта.
Углы — градусы; долгота `[0,360)`, полярный `0..180`; курс (`bearing`) — по
часовой стрелке от «вверх». Расстояния — arc units на сфере радиуса
`SphereRadius` (`ab_Global.pas:95`, по умолчанию 1000; `2Stars.map` — 1000).
Один тик — 20 мс (`ab_MainForm.pas:590`).

## 0. Что уже есть и что добавляет этот документ

Сейчас в порте есть:

- `ArcadeZone`/`ArcadeZoneLink` и парсер зон/связей
  (`map.hpp:28-45`, `map.cpp:125-160`);
- runtime-зоны через `World::set_zones` (`world.hpp:75`), но **связи зон
  теряются** — `set_zones` не сохраняет `ArcadeMap::zone_links`;
- stop-линии и отражение: `World::set_stop_map` (`world.hpp:88-91`),
  `collide_and_reflect` (`collision.hpp:11-15`);
- простой ИИ: цель — ближайший живой враг, поворот на ±100, тяга по
  `|Δ|`, выстрел при `|Δ|<5` (`world.cpp:302-335`).

Нет:

- `ZoneRuntime`/`Routes`/`RouteIndex` и next-hop таблицы;
- `GetDistances` по 8 направлениям и `ObstacleDistances/Levels`;
- `CurrentZone`, `InsideCurrentZone`, `HeadingInsideCurrentZone`;
- `TargetPathClear`, `FollowRoute`, `IsBlocked`;
- пяти манёвров, `Score*`, `ManeuverUntilTick`, `IncomingThreat`.

Документ не трогает оружие, урон, стены, награды, камеру и ассеты (это
A9b1/A9b4–A9b7). Он фиксирует только навигацию и манёвры.

## 1. Граф зон: построение маршрутов и next-hop

### 1.1 Модель зоны и вес связи

`TabZone` (`ab_Zone.pas:17-41`) хранит `RouteIndex`, `RouteDistance`,
`Routes`, `Kind`; `TabZoneLink` (`ab_Zone.pas:43-53`) — `First`, `Last`,
`Distance`, `BarrierLinkMode`. В порте соответствующие поля уже есть в
`ArcadeZone`/`ArcadeZoneLink`, кроме `Distance` и `Routes` (`map.hpp:28-45`).

Радиус зоны считается один раз при обновлении позиции:

```text
Zone.Radius = Pi * SphereRadius * Zone.RadiusDegrees / 180
```

`ab_Zone.pas:172-175`. Вес связи — сферическая дистанция **между центрами**
зон, а не между краями:

```text
Link.Distance = ComputeSphericalDistance(
    Link.First.Longitude, Link.First.PolarAngle,
    Link.Last.Longitude,  Link.Last.PolarAngle,
    SphereRadius)
```

`ab_Zone.pas:378-383`; в порте это `spherical_distance(center_a, center_b,
sphere_radius)` (`sph.hpp`). Связи двунаправленные: `PropagateZoneDistances`
ходит по ним в обе стороны (`ab_Zone.pas:594-620`).

### 1.2 `FindRoute`: релаксация и выбор первого шага

`ab_Zone_FindRoute` (`ab_Zone.pas:586-655`) — не A\* и не Дейкстра с
очередью, а рекурсивная релаксация по всем связям. Точный порядок:

1. Ранний выход `nil`, если зон меньше двух, нет ни одной связи или
   `Source = Target` (`ab_Zone.pas:622-627`).
2. Всем зонам `RouteDistance := 1e20` (`ab_Zone.pas:628-633`).
3. `Target.RouteDistance := 0` (`ab_Zone.pas:632`).
4. `PropagateZoneDistances(Target)` (`ab_Zone.pas:633`). Для каждой связи,
   инцидентной текущей зоне `Zone`, в обе стороны:

   ```text
   if Zone.RouteDistance + Link.Distance < Other.RouteDistance:
       Other.RouteDistance = Zone.RouteDistance + Link.Distance
       PropagateZoneDistances(Other)
   ```

   `ab_Zone.pas:594-620`. Это обычная релаксация кратчайших путей; веса
   положительные, поэтому рекурсия сходится.
5. Выбор next-hop — **сосед Source** с минимальным `RouteDistance`
   (`ab_Zone.pas:635-654`):

   ```text
   BestDistance = 1e20
   for Link in FirstZoneLink (порядок загрузки .map):
       if Link.First == Source: cand = Link.Last
       elif Link.Last == Source: cand = Link.First
       else: continue
       if cand.RouteDistance < BestDistance:
           BestDistance = cand.RouteDistance
           Result = cand
   ```

   Важно: сравнение строгое `<`, начальное `BestDistance = 1e20`. Если цель
   недостижима, все расстояния остались `1e20` и результат `nil`. При равных
   расстояниях побеждает **первая связь в порядке списка**, а не меньший
   индекс зоны.

Сложность наивной реализации — `O(Z^2 * E)` для `BuildAllRoutes`
(`Z` зон, `E` связей): внешние циклы по Source/Target, внутри релаксация. Для
`2Stars.map` это ~118 зон и ~80 связей (`docs/a1-arcade-map-status.md:9`,
`docs/a2-arcade-zones-polygons-status.md:15`), то есть дёшево и делается один
раз при загрузке.

### 1.3 `BuildAllRoutes`, `BuildRoutes`, `GetRoute`

- `ab_Zone_BuildAllRoutes` (`ab_Zone.pas:673-691`) идёт по зонам в порядке
  списка, присваивает `Zone.RouteIndex := Index` только зонам `Kind < 5` и
  вызывает `ab_Zone_BuildRoutes(Zone)`.
- `ab_Zone_BuildRoutes` (`ab_Zone.pas:657-671`) очищает `Zone.Routes` и
  добавляет `FindRoute(Zone, Target)` для **каждой** зоны `Target.Kind < 5`,
  включая `nil`-результаты. Поэтому длина `Routes` равна числу зон `Kind < 5`,
  и позиция элемента соответствует `Target.RouteIndex`.
- `ab_Zone_GetRoute` (`ab_Zone.pas:694-700`):

  ```text
  if Target.Kind >= 5: nil
  else: Source.Routes[Target.RouteIndex]
  ```

  `Source` в нативном коде — всегда `CurrentZone` из
  `FindContainingOrNearest`, а тот возвращает только `Kind < 5`
  (`ab_Zone.pas:470-501`), поэтому `Source.Routes` существует. В порте
  разумно хранить таблицу сразу по индексам зон и не воспроизводить
  `RouteIndex`, но тогда нужно отдельно проверить эквивалентность
  индексирования (см. §6, вопрос 2).

### 1.4 `IsHeadingInside`, `FindContainingOrNearest`, `RandomRoute`

`ab_Zone_IsHeadingInside` (`ab_Zone.pas:702-720`):

```text
(bearing_delta, distance) = bearing_and_distance(Source -> Zone)
if Zone.Radius >= distance:
    result = true; bearing_delta = 0
else:
    angular_radius = RadiansToHeadingDegrees(asin(Zone.Radius / distance))
    result = |bearing_delta| < angular_radius
```

Сравнение строгое `<`. При `Radius >= distance` нативный `AngularRadius` не
присваивается; для детерминизма в порте задать `angular_radius = 0` (при
`bearing_delta = 0` это не влияет на ветки `FollowRoute`, где используется
только `|delta| < angular_radius/2`).

`ab_Zone_FindContainingOrNearest` (`ab_Zone.pas:470-501`) перебирает только
`Kind < 5`: если точка внутри зоны (`Distance < Zone.Radius`) — сразу
возвращает её и `Result=True`; иначе запоминает зону с минимальным
`Distance - Zone.Radius` и `Result=False`. Порядок зон — порядок `.map`.

`ab_Zone_RandomRoute` (`ab_Zone.pas:752-779`):

```text
if Source.Routes = nil or Count < 1: nil
Current = Source
for step in 1..Steps:
    for attempt in 1..5:
        Candidate = Current.Routes[RandomIntRange(0, Count-1)]
        if Candidate <> nil and Candidate.Routes <> nil
           and Candidate.Routes.Count >= 1
           and Candidate <> Source and Candidate <> Current:
            Current = Candidate; break
    if attempts exhausted: nil
return Current
```

`Steps` в нативном вызове — 2 для `NoticeCollision`/avoidance и 3–4 для
retreat (`ab_ShipAI.pas:450-455`, `ab_ShipAI.pas:570-573`). Случайность —
глобальный `RandomIntRange`, в порте — RNG мира.

`ab_Zone_FindReachableRouteZone` (`ab_Zone.pas:722-750`) возвращает ближайшую
зону `Kind < 5`, до которой `not ab_StopLine_IsBlocked(...)`; если `Source`
уже `Kind < 5`, возвращает сам Source. В A9b2 она нужна только для
bonus/avoidance-маршрутов, не для боевого next-hop; можно отложить (§5,
«что можно аппроксимировать»).

### 1.5 Что добавить в порт

- `set_map(const ArcadeMap&)` или дополнительный `set_zone_links(...)`,
  потому что текущий `set_zones` теряет `zone_links` (`world.hpp:75`);
- `build_zone_routes()` — один раз после `set_map`; повторно — только после
  смерти барьера (A9b6), не каждый тик;
- `route_next(source_zone, target_zone)` — O(1) после построения;
- `heading_inside(...)`, `current_zone(...)` (аналог
  `FindContainingOrNearest`), `random_route(...)`.

## 2. Обстакл-сенсоры: 8 направлений, пороги, темп

### 2.1 Темп сканирования

`TabShip.UpdateObstacleSensors` (`ab_Ship.pas:778-798`) вызывается из
`TabShip.Advance` после движения (`ab_Ship.pas:636`) и делает скан не чаще
чем раз в 4 тика:

```text
if ArcadeTickCount >= NextObstacleScanTick:
    NextObstacleScanTick = ArcadeTickCount + 4
    UpdateAvoidanceDistances
    4 x ab_StopLine_GetDistances(...)
    for i in 0..7: вычислить ObstacleLevels[i]
```

`ab_Ship.pas:783-796`. Важно: это «не чаще, чем раз в 4 тика», а не жёсткое
`tick mod 4 == 0`; фаза зависит от начального `NextObstacleScanTick` и от
того, с какого значения стартует `ArcadeTickCount`. В порте нужно
зафиксировать конвенцию и тестировать **интервал** между сканами (см. §5).

### 2.2 Восемь направлений

Четыре вызова `ab_StopLine_GetDistances` дают сразу forward/backward пары
(`ab_Ship.pas:787-790`):

```text
bearing          -> ObstacleDistances[0], [4]
bearing + 45     -> ObstacleDistances[1], [5]
bearing + 90     -> ObstacleDistances[2], [6]
bearing + 135    -> ObstacleDistances[3], [7]
```

`GetDistances(Source, Forward, Backward)` пускает луч вдоль
`Source.BearingDegrees` вперёд и назад. Поэтому точное соответствие
относительно носа корабля:

| Индекс | Направление | Смысл |
|---:|---|---|
| 0 | `bearing + 0` | вперёд |
| 1 | `bearing + 45` | вперёд-вправо |
| 2 | `bearing + 90` | вправо |
| 3 | `bearing + 135` | назад-вправо |
| 4 | `bearing + 180` | назад |
| 5 | `bearing + 225` = `bearing − 135` | назад-влево |
| 6 | `bearing + 270` = `bearing − 90` | влево |
| 7 | `bearing + 315` = `bearing − 45` | вперёд-влево |

То есть `[7]` — это **передний левый** сенсор, а `[3]` — задний правый.
В `docs/a9b-arcade-extensions-plan.md:204` подписи `[3]`/`[7]` перепутаны;
здесь приоритет у исходника `ab_Ship.pas:787-790`. Именно поэтому
`AvoidImmediateObstacle` смотрит `[0],[1],[7]` — вперёд, вперёд-вправо,
вперёд-влево (`ab_ShipAI.pas:691-698`).

`ab_StopLine_GetDistances` (`ab_StopLine.pas:520-593`):

- возвращает `1e20` в оба поля, если коллизионных линий нет;
- в нативном коде строит look-at кадр на `SphereCameraDistance` и проецирует
  концы `FirstCollisionLine`; берёт только линии впереди центра кадра;
- пересечение луча `(0,0)-(0,1)` с линией даёт `Hit.Y`; `Hit.Y <= 0` —
  forward, `Hit.Y >= 0` — backward;
- переводит экранное расстояние в длину дуги:
  `RadiansToHeadingDegrees(asin(d/SphereRadius)) * (Pi*SphereRadius/180)`;
- `ab_StopLine_IsBlocked(Source, Target)` — это
  `ForwardDistance < Distance` (`ab_StopLine.pas:595-604`).

Порт уже умеет пересечение луча с отрезком в касательной плоскости
(`collision.cpp:collide_and_reflect`), но отдельного `get_distances` пока нет
(`collision.hpp:11-15`). Для A9b2 нужен вариант
`get_stop_line_distances(state, forward, backward)` с теми же `1e20` и
формулой перевода в дугу.

### 2.3 Пороги и уровни

`TabShip.UpdateAvoidanceDistances` (`ab_Ship.pas:762-776`):

```text
if TurnSpeed = 0:
    Outer = Middle = Inner = 30
else:
    Outer  = 180 / (TurnSpeed * TurnSpeedScale) * (5 * MaxSpeed) / Pi * 2
    Middle = 180 / (TurnSpeed * TurnSpeedScale) * (5 * MaxSpeed / 4) / Pi * 2
    Inner  = 60
```

Уровни (`ab_Ship.pas:791-795`):

```text
level[i] = 0  if dist > Outer
         = 1  if dist > Middle
         = 2  if dist > Inner
         = 3  otherwise
```

Границы строгие: ровно `Outer` — уже уровень 1, ровно `Middle` — 2, ровно
`Inner` (60) — 3. Для типичного ИИ A9a (`TurnSpeed = 2.5`,
`TurnSpeedScale = 1`, `MaxSpeed = 7`) это `Outer ≈ 1604.3`,
`Middle ≈ 401.1`, `Inner = 60`. Для игрока (`3.3`, `11`) —
`Outer ≈ 1908.6`, `Middle ≈ 477.1`.

**Про «60/80».** В нативе есть только `Inner = 60`; числа `80` в
`ab_Ship.pas` нет. `60/80` — это гистерезис A9a
(`docs/a9a-arcade-loop-slice-plan.md:437-451`), добавка порта, которой в
нативе не было. A9b2 должен убрать гистерезис и перейти на нативные
`Outer/Middle/Inner` и `ObstacleLevels`.

### 2.4 Решение об объезде

`TabShipAI.AvoidImmediateObstacle` (`ab_ShipAI.pas:691-698`):

```text
if Thrust > 0 and (Levels[0] >= 3 or Levels[1] >= 3 or Levels[7] >= 3):
    if Levels[1] < Levels[7]: SetTurnInput(100)   // вправо свободнее
    else if Levels[7] < Levels[1]: SetTurnInput(-100)
    // равенство — поворот не меняется
```

`SetTurnInput` лишь записывает `TurnInput`; кламп до
`TurnSpeed * TurnSpeedScale` происходит позже в `TabShip.UpdateState`
(`ab_Ship.pas:573-593`, `world.cpp:17-28`). Функция вызывается в конце
`DecideActions` (`ab_ShipAI.pas:656`), то есть после выбора манёвра/маршрута,
и может перезаписать поворот, выставленный манёвром. Тяга при этом не
меняется.

## 3. Пять боевых манёвров

### 3.1 Выбор, удержание и сброс

`DecideActions` (`ab_ShipAI.pas:472-658`) запускает манёвры только при
`TargetPathClear` (`ab_ShipAI.pas:501`). `TargetPathClear` считается в
`TabShipAI.Advance` (`ab_ShipAI.pas:425-430`): луч вдоль
`bearing + TargetBearing.BearingDeltaDegrees`, затем
`TargetPathClear = TargetBearing.Distance < ForwardDistance`. Если цели нет,
флаг остаётся `False`.

При `TargetPathClear`:

1. Если `ArcadeTickCount > ManeuverUntilTick` — `CombatManeuver =
   amUnselected` (`ab_ShipAI.pas:503`).
2. Удерживаемый манёвр сбрасывается, если его `Score* < 0`
   (`ab_ShipAI.pas:504-508`). `Score*` вызывается заново на каждом тике, то
   есть случайная составляющая может снять манёвр досрочно.
3. Если `CombatManeuver < 0` (`amUnselected = -1`,
   `ab_ShipAI.pas:10-16`), scores пересчитываются в порядке
   `Approach → CloseEvasion → Flank → ReverseTurn → FollowReverse`; берётся
   строго больший (`>`), `BestScore` стартует с `0`
   (`ab_ShipAI.pas:509-545`). Поэтому score `<= 0` не выбирается вообще, а
   при равенстве побеждает более ранний манёвр в этом порядке.
4. Новому манёвру ставится `ManeuverUntilTick = tick + 100`; только
   `amFollowReverse` — `tick + 500` (`ab_ShipAI.pas:517,524,531,538,544`).
   Удержание не продлевается: пока манёвр валиден, `ManeuverUntilTick` не
   переписывается.
5. Выполняется routine выбранного манёвра (`ab_ShipAI.pas:547-551`).

Если `TargetPathClear = False`:

```text
CombatManeuver = amUnselected
ManeuverUntilTick = 0
FollowRoute
```

`ab_ShipAI.pas:553-558`. Если все scores `<= 0` и манёвр не выбран, ни одна
routine не вызывается; остаются `Thrust/TurnInput` от
`FollowDirectDestination`, затем всё равно вызывается
`AvoidImmediateObstacle` (`ab_ShipAI.pas:656`).

`IncomingThreat` вычисляется **только для игрока** (`PlayerArcadeShip =
Self`, `ab_ShipAI.pas:484-497`): для каждого врага
`Enemy.BearingAndDistanceTo(Self)`, и если враг не текущая цель,
`|BearingDelta| < 5` и `Distance < 400`, флаг ставится. У ИИ-врагов
`IncomingThreat` остаётся `False`; это надо сохранить, иначе
`ScoreFlanking` для ИИ станет неверным.

### 3.2 Управление манёврами

`StartThrust` ставит `Thrust = 2.5`, `StartReverseThrust` — `Thrust = -1.8`,
`StopThrust` — `0` (`ab_Ship.pas:362-378`).

| Манёвр | `SetTurnInput` | Тяга | Источник |
|---|---|---|---|
| `amApproach` | `TargetBearing.BearingDeltaDegrees` | если `MinimumWeaponRange*0.8 < Distance`: `t = remap(\|Δ\|, 0,180, 2.5,0)`, затем `Thrust = remap(Distance,100,1000,0.5,1) * t`; иначе `StartReverseThrust` | `ab_ShipAI.pas:765-777` |
| `amCloseEvasion` | если `\|ReverseTargetBearing.BearingDeltaDegrees\| < 20`: `-TargetBearing.BearingDeltaDegrees`, иначе `TargetBearing.BearingDeltaDegrees` | `StartReverseThrust` | `ab_ShipAI.pas:788-795` |
| `amFlank` | если `Δ > 0`: `Δ - 65`, иначе `Δ + 65` | `StartThrust; Thrust = remap(Distance,100,1000,0.5,1) * 2.5` | `ab_ShipAI.pas:811-819` |
| `amReverseTurn` | `TargetBearing.BearingDeltaDegrees` | `StartReverseThrust` | `ab_ShipAI.pas:839-845` |
| `amFollowReverse` | **не трогает** `TurnInput` | `StartReverseThrust` | `ab_ShipAI.pas:863-867` |

`MinimumWeaponRange` — минимум `Weapons[i].Range`, `MaximumWeaponRange` —
максимум; при отсутствии оружия первое `1e20`, второе `0`
(`ab_Ship.pas:542-561`). `amFollowReverse` сохраняет поворот, выставленный
ранее `FollowDirectDestination` (`ab_ShipAI.pas:680-685`), потому что
`MatchReversingTarget` вызывает только `StartReverseThrust`.

### 3.3 Scores: вход, удержание, выход

`RandomRange(a,b)` включителен и использует `RandomState` **самого объекта**
(`ab_Object.pas:378-391`):

```text
RandomState = 16807 * (RandomState mod 127773) - 2836 * (RandomState div 127773)
Result = abs(Integer(RandomState) - 1)
Result = a + Result mod (b - a + 1)      // при a <= b
```

Это не глобальный RNG мира и не RTL `Random`. Для побитового replay нужно
либо воспроизвести `RandomState` каждого корабля, либо явно принять
отклонение (см. §6, вопрос 5).

| Score | Точная формула | Диапазон | Источник |
|---|---|---|---|
| `ScoreApproach` | `1 + RandomRange(-1,1)` | `0..2` | `ab_ShipAI.pas:780-785` |
| `ScoreCloseEvasion` | `0`; если `Distance<200 && \|Δ\|<40` → `+2`; иначе если `\|Δ\|>90` → `-1` | `-1,0,2` | `ab_ShipAI.pas:798-808` |
| `ScoreFlanking` | `RandomRange(0,2)`; если `\|reverse.Δ\|<30 && Distance<500`: `+1`, `+1` если `\|Δ\|>\|reverse.Δ\|`, `+1` если игрок и `Health < Round(MaxHealth*0.4)`, `+1` если `IncomingThreat`, `+RandomRange(-1,1)`; затем `-1` если `Distance>500`; `-2` если `Health > MaxHealth*0.7` | зависит от условий | `ab_ShipAI.pas:822-836` |
| `ScoreReverseTurn` | `0`; если `\|Δ\|>120` и хотя бы один из `ObstacleLevels[3],[4],[5] = 0`: `+3`, `+1` если игрок и `Health < Round(MaxHealth*0.4)`, `+RandomRange(-2,2)`; иначе `-1` | `-1` или `1..6` | `ab_ShipAI.pas:848-860` |
| `ScoreReverseFollowing` | `0`; если `\|Δ\|<20 && \|reverse.Δ\|<30 && ObstacleLevels[4]<=1 && TargetShip.Thrust<0`: `+2`, `+2` если `MaximumWeaponRange*0.7 < Distance`, `+RandomRange(-1,1)`; иначе `-1` | `-1` или `1..5` | `ab_ShipAI.pas:870-882` |

`Δ` = `TargetBearing.BearingDeltaDegrees`; `reverse.Δ` =
`ReverseTargetBearing.BearingDeltaDegrees` (пеленг от цели на себя,
`ab_ShipAI.pas:416-419`). `ReverseTargetBearing` нужен и для
`ScoreCloseEvasion`, и для `ScoreFlanking`, и для
`ScoreReverseFollowing`.

Следствия для тестов и реализации:

- `ScoreApproach` может быть `0`, но `BestScore` стартует с `0` и сравнение
  строгое, поэтому при `0` approach **не выбирается**, если нет другого
  положительного score. Это надо проверять отдельно (M8).
- `ScoreReverseTurn` требует хотя бы один **нулевой** уровень среди задних
  сенсоров `[3],[4],[5]`; «свободно» = далеко, а не «близко».
- `ScoreReverseFollowing` требует `TargetShip.Thrust < 0`, то есть цель уже
  даёт задний ход.
- Манёвр удерживается `100` тиков, `amFollowReverse` — `500`; сброс — по
  таймеру или `Score < 0`.

## 4. Предлагаемые C++ структуры и порядок `step`

### 4.1 Структуры

Стиль — существующий `srhd::game::arcade`, snake_case, headless. Чтобы не
раздувать сериализуемый/рендерный `Ship` (`world.hpp:40-67`), AI-поля лучше
держать в отдельном `ShipAi` и параллельном векторе `World::ai_` с тем же
индексом, что и `ships_` (корабли в порте не удаляются, а помечаются
`alive=false`, поэтому индексы стабильны).

```cpp
// include/srhd/game/arcade/zone.hpp
struct ZoneRuntime {
  int kind = 0;
  double radius = 0.0;          // pi*R*radius_degrees/180  (ab_Zone.pas:174)
  int route_index = -1;        // порядок Kind<5            (ab_Zone.pas:686)
  double route_distance = 1e20;// рабочее поле релаксации
  std::vector<int> next_hop;   // [target_route_index], -1 = nil
};

// include/srhd/game/arcade/ai.hpp
enum class CombatManeuver {
  kUnselected = -1, kApproach = 0, kCloseEvasion = 1,
  kFlank = 2, kReverseTurn = 3, kFollowReverse = 4,
};

struct ShipAi {
  int target = -1;
  double target_bearing_delta = 0.0;
  double target_distance = 0.0;
  double reverse_target_bearing_delta = 0.0;
  double reverse_target_distance = 0.0;
  bool target_path_clear = false;

  int current_zone = -1;
  bool inside_current_zone = false;
  double current_zone_bearing = 0.0;
  double current_zone_angular_radius = 0.0;
  bool heading_inside_current_zone = false;

  int route_zone = -1;
  double route_bearing = 0.0;
  double route_angular_radius = 0.0;
  bool heading_inside_route = false;

  CombatManeuver combat_maneuver = CombatManeuver::kUnselected;
  int maneuver_until_tick = 0;
  bool incoming_threat = false;

  std::array<double, 8> obstacle_distances{};
  std::array<int, 8> obstacle_levels{};
  int next_obstacle_scan_tick = 0;
  double outer_avoidance_distance = 30.0;
  double middle_avoidance_distance = 30.0;
  double inner_avoidance_distance = 30.0;

  std::uint32_t random_state = 1;  // если выбран per-ship RandomRange
};
```

В `World` (`world.hpp:69-112`) добавить:

```cpp
void set_map(const ArcadeMap& map);              // зоны + связи + stop-линии
void build_zone_routes();                        // BuildAllRoutes
int route_next(int source, int target) const noexcept;          // GetRoute
int nearest_route_zone(const SphericalState&, bool& inside) const; // FindContainingOrNearest
bool heading_inside(const SphericalState&, int zone,
                    double& bearing_delta, double& angular_radius) const;
int random_route(int source, int steps);         // RandomRoute, RNG мира

void update_obstacle_sensors(Ship&, ShipAi&);
void avoid_immediate_obstacle(const Ship&, ShipAi&);
void follow_route(Ship&, ShipAi&);
bool is_blocked(const SphericalState& from, const SphericalState& to) const;

void ai_think(Ship&, ShipAi&);                   // DecideActions
int score_approach(...);                         // и остальные Score*
void apply_maneuver(Ship&, ShipAi&);

std::vector<ArcadeZoneLink> zone_links_;
std::vector<ZoneRuntime> zone_runtime_;
std::vector<ShipAi> ai_;
```

В `collision.hpp` добавить:

```cpp
void get_stop_line_distances(const SphericalState& source,
                             const std::vector<ArcadePoint>& points,
                             const std::vector<ArcadeLine>& lines,
                             double sphere_radius,
                             double& forward, double& backward);
bool stop_line_blocked(const SphericalState& source,
                       const SphericalState& target, double sphere_radius);
```

Сигнатуры могут быть методами `World`/`StopLineIndex`; важно сохранить
`1e20`, фильтр `line.collidable`, формулу перевода в дугу и направление
forward/backward.

### 4.2 Порядок `step`

Сейчас (`world.cpp:389-402`):

```text
++tick
update_ai()        // решение ДО движения, применяется в этом же тике
update_state()     // все корабли
advance()          // все корабли
advance_projectiles()
resolve_projectile_hits()  // чётные тики
```

Натив (`ab_MainForm.pas:2743-2790`, A5 §1.3): ввод → `UpdateState` всех →
`Advance` всех (внутри `TabShipAI.Advance` после движения считается
`TargetPathClear` и вызывается `DecideActions`) → триггеры → камера →
`repel_overlaps` на чётных тиках. Поэтому решение ИИ применяется со
**следующего** тика (нативная задержка 1 тик), а `UpdateObstacleSensors`
видит уже перемещённое состояние и обновлённые `TurnSpeedScale`
(`ab_Ship.pas:636`).

Предлагаемый порядок A9b:

```text
++tick
input (слайс выставляет Thrust/TurnInput игрока; A9a InputState)
for ship in ships_: update_state(ship)                  // поворот + scales
for ship in ships_: advance(ship)                       // движение
for ship in ships_: update_obstacle_sensors(ship, ai)   // раз в 4 тика
for ship in ships_: if ai_enabled: ai_think(ship, ai)   // на след. тик
advance_projectiles(); if (tick&1)==0: resolve_projectile_hits()
objective/triggers
```

Допустимая альтернатива — вызывать `ai_think` внутри цикла `advance` сразу
после движения конкретного корабля (ближе к нативному порядку списка
объектов), но тогда `TargetBearing` для позже стоящих кораблей будет видеть
позиции ещё не перемещённых кораблей. Для детерминизма и простоты лучше
«после всех advance»; это deviation, которое надо зафиксировать в
acceptance-тесте.

### 4.3 Файлы и CMake

| Файл | Содержимое |
|---|---|
| `include/srhd/game/arcade/zone.hpp` + `src/game/arcade/zone.cpp` | `ZoneRuntime`, `build_zone_routes`, `route_next`, `heading_inside`, `nearest_route_zone`, `random_route` |
| `include/srhd/game/arcade/ai.hpp` + `src/game/arcade/ai.cpp` | `ShipAi`, `CombatManeuver`, `ai_think`, `follow_route`, `avoid_immediate_obstacle`, `score_*`, `apply_maneuver` |
| `include/srhd/game/arcade/collision.hpp` + `src/game/arcade/collision.cpp` | `get_stop_line_distances`, `stop_line_blocked` |
| `include/srhd/game/arcade/world.hpp` + `src/game/arcade/world.cpp` | `set_map`, `zone_links_`, `zone_runtime_`, `ai_`, новый порядок `step` |
| `tests/game/arcade/ai_route_tests.cpp` | R-тесты |
| `tests/game/arcade/ai_sensor_tests.cpp` | S-тесты |
| `tests/game/arcade/ai_maneuver_tests.cpp` | M-тесты |
| `CMakeLists.txt` | новые `.cpp` в `srhd_game_arcade` (`CMakeLists.txt:252-260`) и `add_test` по образцу (`CMakeLists.txt:429-456`) |

## 5. Подфазы, детерминированные тесты и приёмка

Порядок — по зависимостям: маршруты → сенсоры/обход → `FollowRoute` →
манёвры → интеграция. A9a-тесты не меняются, кроме явного теста на нативную
задержку 1 тик, если он уже был заявлен.

### A9b2a — `ZoneRuntime`, построение маршрутов, next-hop

**Scope.** `set_map`/`zone_links_`, `ZoneRuntime`, `build_zone_routes`,
`route_next`, `heading_inside`, `nearest_route_zone`.

**Тесты.**

- R1 цепочка `A—B—C`: `route_next(A,C)=B`, `route_next(B,C)=C`.
- R2 нет связи/недостижимая цель: `route_next = -1`; `Source=Target = -1`.
- R3 веса: путь `10+10` предпочитается пути `25`; вес = сферическая
  дистанция центров, не радиусы зон.
- R4 равные расстояния: побеждает связь, первая в порядке `.map`
  (`ab_Zone.pas:640-654`).
- R5 `heading_inside`: `Radius >= Distance → true, delta=0`; иначе
  `angular_radius = asin(R/D)`, `|delta| == angular_radius → false`.
- R6 `nearest_route_zone`: внутри зоны — она; снаружи — минимальное
  `Distance - Radius`; `Kind >= 5` игнорируются.
- R7 `random_route`: при одном seed — одинаковая последовательность; шаги
  2/3–4; ≤5 попыток; `nil` при исчерпании.
- R8 идемпотентность: повторный `build_zone_routes` даёт ту же таблицу.

**Acceptance-логи.**

```text
arcade zones: routes <n> links <n> next_hop <int> target <int>
arcade ai nav: zone <int> inside <0|1> nearest <int>
```

### A9b2b — `GetDistances`, сенсоры, уровни, `AvoidImmediateObstacle`

**Scope.** `get_stop_line_distances`, `update_obstacle_sensors`,
`update_avoidance_distances`, `avoid_immediate_obstacle`; удаление A9a
гистерезиса `60/80`.

**Тесты.**

- S1 синтетическая линия впереди: `forward` ≈ длина дуги, `backward=1e20`;
  без линий — оба `1e20`.
- S2 направления: линия на `bearing+45` попадает в `[1]` (forward), линия
  сзади-слева — в `[5]`/`[7]` по таблице §2.2.
- S3 границы: `dist > Outer → 0`, `== Outer → 1`,
  `Middle < dist <= Outer → 1`, `== Middle → 2`, `== Inner(60) → 3`,
  `dist < 60 → 3`.
- S4 темп: между сканами (`tick+1..+3`) уровни не меняются, на `+4`
  пересчитываются; интервал ровно 4.
- S5 `avoid_immediate_obstacle`: `Thrust<=0` — без изменений;
  `Levels[1] < Levels[7] → +100`; `Levels[7] < Levels[1] → -100`;
  равенство — без изменений; срабатывает при любом из `[0],[1],[7] >= 3`.
- S6 `TurnSpeed=0 → Outer=Middle=Inner=30`.

**Acceptance-логи.**

```text
arcade ai sensors: tick <n> fwd <int> right <int> left <int> levels <a,b,...>
arcade ai avoid: thrust <int> levels <a,b,...> turn <int>
```

### A9b2c — `TargetPathClear`, `FollowRoute`, `IsBlocked`, порядок `step`

**Scope.** `target_path_clear`, `is_blocked`, `follow_route`, перенос
`ai_think` после движения; удаление A9a D1-тяги.

**Тесты.**

- F1 `target_path_clear=false` → манёвр сброшен, `ManeuverUntilTick=0`,
  вызван `FollowRoute`.
- F2 линия между кораблём и next-hop: `IsBlocked=true`, `FollowRoute` не
  пересекает линию за N тиков.
- F3 `HeadingInsideRoute`: тяга включена, поворот к 0 при
  `|route_bearing| < angular_radius/2`.
- F4 нативная задержка: после `spawn` первый `step` не меняет скорость ИИ
  от нового решения; решение применяется на следующем тике.
- F5 `TargetPathClear`: цель за линией → `false`, цель до линии → `true`
  (`TargetBearing.Distance < ForwardDistance`).
- F6 нет цели → `target_path_clear=false`, маршрут не зацикливается.

### A9b3a — манёврный автомат, scores, удержание

**Scope.** `ShipAi`-поля, enum, `Score*`, `ManeuverUntilTick`,
`IncomingThreat`, `TargetBearing/ReverseTargetBearing`, dispatch.

**Тесты.**

- M1 `ScoreApproach ∈ {0,1,2}`.
- M2 `ScoreCloseEvasion`: `Distance<200 && |Δ|<40 → 2`;
  `|Δ|>90 → -1`; иначе `0`.
- M3 `ScoreReverseTurn`: без нулевого `[3]/[4]/[5]` → `-1`; с нулевым →
  `3 + RandomRange(-2,2)`, плюс бонус игрока при низком HP.
- M4 `ScoreReverseFollowing`: `TargetShip.Thrust<0` обязателен; при
  `ObstacleLevels[4]>1` → `-1`; при большой дистанции `+2`.
- M5 удержание: approach/close/flank/reverse — 100 тиков; follow_reverse —
  500; `ManeuverUntilTick` не продлевается.
- M6 сброс по `tick > ManeuverUntilTick` и по `Score < 0`.
- M7 порядок при равенстве: approach побеждает close/flank/reverse/follow
  при одинаковом score (строгое `>` и порядок вызовов).
- M8 score `0` не выбирается (`BestScore=0`, `Score > BestScore`).
- M9 детерминизм RNG: один seed → одинаковая последовательность выборов;
  при использовании `World::rng` зафиксировать отклонение от нативного
  per-object `RandomState`.
- M10 `IncomingThreat` ставится только для игрока.

**Acceptance-логи.**

```text
arcade ai maneuver: <approach|close|flank|reverse|follow_reverse> until <tick>
arcade ai score: approach <n> close <n> flank <n> reverse <n> follow <n>
arcade ai threat: incoming <0|1> target <i>
```

### A9b3b — интеграция и replay

**Scope.** связка маршрут+сенсоры+манёвры, `2Stars.map`, слайс.

**Тесты.**

- I1 1000 тиков фиксированного боя: тот же seed → тот же хеш
  `(tick, позиции, bearing, health, maneuver, until)`.
- I2 ИИ проходит маршрут из 2–3 зон без пересечения stop-линий; при
  застревании срабатывает `AvoidImmediateObstacle`.
- I3 10 000 тиков без NaN/Inf.
- I4 100 кораблей/10 000 тиков — без аллокаций в горячем цикле (кроме
  спавна/удаления); `build_zone_routes` не вызывается на тике.
- I5 `2Stars.map`: next-hop для случайной пары зон совпадает с
  эталонной таблицей, посчитанной отдельным скриптом/тестом.

**Приёмочные команды.**

```sh
cmake -S port/cpp -B /tmp/srhd-a9b-build
cmake --build /tmp/srhd-a9b-build
ctest --test-dir /tmp/srhd-a9b-build -R arcade --output-on-failure
```

Плюс ASan/UBSan и `-Wall -Wextra -Wpedantic` без предупреждений.

### Что можно аппроксимировать

| Элемент | Допустимое приближение | Риск |
|---|---|---|
| `GetDistances` | касательная плоскость вместо нативного look-at кадра | расхождение у полюсов и на больших дугах; проверить на `2Stars` |
| `build_zone_routes` | релаксация как в нативе или Дейкстра с явным tie-break по порядку связей | Дейкстра без tie-break даёт другой next-hop при равных путях |
| `RouteDistance` | `double` без ограничения итераций | при положительных весах сходится; добавить предохранитель от бесконечной рекурсии |
| Пороги сенсоров | считать `Outer/Middle` на скане, `TurnSpeedScale` — текущий | нативный `TurnSpeedScale` обновляется в `UpdateState` до `Advance`, порядок надо сохранить |
| Скан сенсоров | интервал 4 тика, фаза фиксируется портом | абсолютная фаза может отличаться от натива |
| `ai_think` | после всех `advance` | натив решает по ходу списка объектов; задержка 1 тик сохраняется |
| RNG scores | `World::rng` вместо per-ship `RandomState` | replay не совпадёт с нативом побитово; выбрать явно |
| `FindReachableRouteZone` | не реализовывать в A9b2 | нужна только bonus/avoidance-маршрутам |
| Динамическое перестроение | только при смерти барьера (A9b6) | не каждый тик; детерминизм сохраняется |

## 6. Открытые вопросы

1. **Перестроение маршрутов.** Перестраивать `build_zone_routes` при смерти
   барьера один раз (план) или делать ленивую инвалидацию? Меняет ли это
   порядок `next_hop` при равных путях?
2. **Tie-break маршрутов.** Воспроизводить рекурсивную релаксацию и порядок
   связей `.map` или использовать Дейкстру с явным ключом
   `(distance, порядок_связи)`? Второе быстрее, но требует доказательства
   эквивалентности.
3. **Фаза скана сенсоров.** `NextObstacleScanTick` по умолчанию 0, а
   `ArcadeTickCount` инкрементируется в начале тика; зафиксировать
   `tick % 4 == 1` или `tick % 4 == 0`? Тесты должны проверять интервал, но
   golden-replay — абсолютную фазу.
4. **Момент `ai_think`.** После всех `advance` (просто, детерминированно) или
   внутри списка после каждого корабля (ближе к нативу, но зависит от
   порядка)? Нужно решить до golden-тестов.
5. **RNG манёвров.** Нативный `RandomRange` — per-object LCG
   (`ab_Object.pas:378-391`), а A9b-план предлагает `World::rng_range`.
   Побитовый replay с нативом требует первого; тесты проще со вторым.
6. **`IncomingThreat` для ИИ.** Оставить `false` (как в нативе, флаг
   считается только для игрока) или считать для всех? Второе меняет
   `ScoreFlanking`.
7. **`GetDistances` и полюса.** Достаточно ли касательной аппроксимации для
   `2Stars.map`, или нужен точный камерный кадр? Какой допуск считать
   приёмочным?
8. **Застревание.** Натив не хранит историю маршрута; `FollowRoute` может
   циклически ходить у стены. Добавлять ли таймаут/`RecentHitCount` сверх
   натива в A9b2c?
9. **`FindReachableRouteZone` и `RandomRoute`.** Нужны ли они в A9b2 для
   avoidance/retreat, или достаточно next-hop для боевого маршрута, а
   `RandomRoute` подключить только в A9b6 (`NoticeCollision`)?
10. **Тип `Health` в scores.** Натив сравнивает с
    `Round(MaxHealth*0.4)`, а в порте `health/max_health` — `double`.
    Округление где: при сравнении или при хранении?
