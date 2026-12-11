# A9b4 — аркада: граф зон, next-hop и пять боевых манёвров (план реализации)

Планировочный документ, не срез: `port/cpp`, тесты и другие документы не
менялись, коммитов нет. Новый файл — только этот. Документ переводит
`docs/a9b-navigation-maneuvers-design.md` в конкретный порядок работ поверх
уже слитого A9a: `World::step`, `Ship`, `World::set_zones`, stop-линии,
сферическая математика и простой ближайший враг
(`port/cpp/src/game/arcade/world.cpp:302-335`, `world.cpp:389-402`).

> **Нумерация.** В `docs/a9b-arcade-extensions-plan.md` §7 навигация — это
> A9b2 (`:598`), манёвры — A9b3 (`:624`), а A9b4 — оружие (`:647`). В этом
> файле по запросу **A9b4 = навигация + манёвры**. Оружие уже расписано в
> `docs/a9b3-homing-weapons-plan.md` и там предложено называть его A9b4a.
> Чтобы не плодить третью нумерацию, внутри этого плана используются метки
> **A9b4a** (маршруты и сенсоры, бывший A9b2) и **A9b4b** (манёвры, бывший
> A9b3). При сведении планов их нужно переименовать в A9b2/A9b3, а этот
> файл — в `a9b2b3-navigation-maneuvers-impl-plan.md`.

Обозначения: `ab_Zone.pas:586` — строка Pascal из `source/arcade`;
`world.cpp:302` — строка порта. Углы — градусы; долгота `[0,360)`, полярный
`0..180`; курс (`bearing`) — по часовой стрелке от «вверх». Расстояния — arc
units на сфере радиуса `SphereRadius` (`ab_Global.pas:95`, по умолчанию 1000;
`2Stars.map` — 1000). Один тик — 20 мс (`ab_MainForm.pas:590`).

## 0. Что уже есть и границы A9b4

| Элемент | Сейчас в порте | Источник |
|---|---|---|
| Зоны | `ArcadeZone` (`kind`, `radius_degrees`, гравитация/урон) | `map.hpp:28-39` |
| Связи зон | `ArcadeZoneLink` парсится, но в `World` не попадает | `map.hpp:41-45`, `map.cpp:143-160` |
| Runtime-зоны | `World::set_zones` берёт только зоны | `world.hpp:75`, `world.hpp:106` |
| Stop-линии | `set_stop_map`, отражение | `world.hpp:88-91`, `world.cpp:132-175` |
| ИИ | ближайший враг, `turn ±100`, тяга по `|Δ|`, огонь при `|Δ|<5` | `world.cpp:302-335` |
| Тик | `ai → UpdateState → Advance → снаряды → hits` | `world.cpp:389-402` |
| Сферическая математика | `wrap`, `bearing_to`, `spherical_distance`, `advance_*` | `sph.hpp:11-32`, `sph.cpp:25-154` |
| Коллизии | только `collide_and_reflect` | `collision.hpp:11-15`, `collision.cpp:11-32` |

Чего нет и что добавляет этот план:

- `ZoneRuntime`, таблицы next-hop, `route_next`, `heading_inside`,
  `nearest_route_zone`, `random_route`;
- `get_stop_line_distances`, массивы `ObstacleDistances[8]`/`ObstacleLevels[8]`,
  скан раз в 4 тика, `avoid_immediate_obstacle`;
- `ShipAi`, `CombatManeuver`, `TargetPathClear`, `IncomingThreat`,
  `Score*`, удержание `ManeuverUntilTick`, пять routine манёвров;
- `follow_route`, `is_blocked`, нативный порядок «сначала движение, потом
  решение» с задержкой решения на 1 тик.

Вне границ: оружие W01/W02/W05 и веера, `repel_overlaps`, стены `Kind=5/6..8`,
награды, переходы `Kind=2..4`, камера, ассеты. A9b4 не меняет публичный
контракт `World::step()` и не трогает A9a-тесты, кроме замены простого
`update_ai`.

## 1. Граф зон и next-hop

### 1.1 Runtime-модель

Нативные поля: `RouteIndex`, `RouteDistance`, `Routes`, `Kind`
(`ab_Zone.pas:14-31`), `Distance` у связи (`ab_Zone.pas:377-383`). В порте
`ArcadeZone`/`ArcadeZoneLink` — только результат парсинга (`map.hpp:28-45`),
поэтому runtime выносится отдельно и не раздувает сериализуемые структуры.

```cpp
// include/srhd/game/arcade/zone.hpp
struct ZoneRuntime {
  int kind = 0;                 // копия ArcadeZone::kind
  double radius_units = 0.0;    // pi * R * radius_degrees / 180
  int route_index = -1;         // порядок зон Kind<5 (ab_Zone.pas:686)
  double route_distance = 1e20; // рабочее поле релаксации
};

struct ZoneLinkRuntime {
  int first = -1;
  int last = -1;
  double distance = 0.0;        // сферическая дистанция центров
  int barrier_link_mode = 0;    // пригодится A9b6
};
```

Таблица next-hop — плоский `std::vector<int>` размера `zone_count * zone_count`
(для `2Stars.map` 118×118 ≈ 56 КБ при `int`): элемент `-1` означает `nil`.
Это проще, чем воспроизводить `Zone.Routes`/`RouteIndex`, и убирает риск
несовпадения индексации (см. §6, вопрос 1). `route_index` сохраняется только
для логов и для `random_route`, который в нативе индексирует `Routes` по
порядку `Kind<5` (`ab_Zone.pas:752-779`).

### 1.2 Радиус зоны и вес связи

Радиус считается один раз при построении/обновлении позиции:

```text
zone.radius_units = Pi * SphereRadius * zone.radius_degrees / 180
```

`ab_Zone.pas:171-175`. Вес связи — дистанция **между центрами**, не между
краями:

```text
link.distance = spherical_distance(center(first), center(last), SphereRadius)
```

`ab_Zone.pas:377-383`; в порте — `spherical_distance(SphericalState{a.lon,
a.polar}, SphericalState{b.lon, b.polar}, R)` (`sph.cpp:52-63`). Связи
двунаправленные: релаксация идёт в обе стороны (`ab_Zone.pas:594-620`).

### 1.3 Построение таблицы: `build_zone_routes`

Нативный `ab_Zone_FindRoute` — не A* и не Дейкстра с очередью, а рекурсивная
релаксация:

1. ранний `nil`, если зон меньше двух, нет связей или `Source = Target`
   (`ab_Zone.pas:622-627`);
2. всем `RouteDistance = 1e20`, затем `Target.RouteDistance = 0`
   (`ab_Zone.pas:628-633`);
3. `PropagateZoneDistances(Target)` по всем связям в обе стороны
   (`ab_Zone.pas:594-620`):

   ```text
   if Zone.RouteDistance + Link.Distance < Other.RouteDistance:
       Other.RouteDistance = Zone.RouteDistance + Link.Distance
       PropagateZoneDistances(Other)
   ```

4. next-hop — сосед `Source` с минимальным `RouteDistance`, строгое `<`,
   начальное `BestDistance = 1e20`, порядок — порядок связей в `.map`
   (`ab_Zone.pas:635-654`).

Ключевая тонкость: релаксация **не фильтрует `Kind`** — путь может проходить
через зоны `Kind>=5` (барьеры). Фильтры есть только там, где выбирается
строка/цель: `BuildRoutes`/`BuildAllRoutes` строят строки лишь для
`Kind<5` (`ab_Zone.pas:657-691`), `GetRoute` возвращает `nil` при
`Target.Kind>=5` (`ab_Zone.pas:694-700`). Это нужно воспроизвести.

```cpp
// src/game/arcade/zone.cpp
void World::build_zone_routes() {
  const int n = static_cast<int>(zones_.size());
  zone_runtime_.assign(n, ZoneRuntime{});
  zone_links_.clear();
  zone_links_.reserve(zone_links_raw_.size());

  int route_index = 0;
  for (int i = 0; i < n; ++i) {
    const ArcadeZone& z = zones_[i];
    zone_runtime_[i].kind = z.kind;
    zone_runtime_[i].radius_units =
        k_pi * config_.sphere_radius * z.radius_degrees / 180.0;
    if (z.kind < 5) zone_runtime_[i].route_index = route_index++;
  }
  for (const ArcadeZoneLink& l : zone_links_raw_) {
    zone_links_.push_back(ZoneLinkRuntime{
        l.first, l.last,
        spherical_distance(center(zones_[l.first]), center(zones_[l.last]),
                           config_.sphere_radius),
        l.barrier_link_mode});
  }

  zone_next_hop_.assign(static_cast<std::size_t>(n) * n, -1);
  if (n < 2 || zone_links_.empty()) return;
  for (int source = 0; source < n; ++source) {
    if (zone_runtime_[source].kind >= 5) continue;  // строки только Kind<5
    for (int target = 0; target < n; ++target) {
      if (zone_runtime_[target].kind >= 5 || source == target) continue;
      zone_next_hop_[source * n + target] = find_route(source, target);
    }
  }
}
```

`find_route` может быть буквальным переносом рекурсии или Дейкстрой с
последующим проходом связей в порядке `.map`. Второе дешевле, но для
побитового совпадения с нативом при равных путях безопаснее оставить
рекурсивную релаксацию и добавить предохранитель (счётчик обновлений/глубины).
Для 118 зон и 80 связей это всё равно делается один раз при загрузке.

### 1.4 `route_next` и семантика

```text
route_next(source, target):
  если source/target вне диапазона           -> -1
  если zones[target].kind >= 5                -> -1   (ab_Zone.pas:696)
  если zones[source].kind >= 5                -> -1   (у натива нет строки)
  если source == target                       -> -1   (ab_Zone.pas:625)
  иначе next_hop[source * n + target]         -> индекс зоны или -1
```

Сложность — O(1), без аллокаций. Если цель недостижима, все `RouteDistance`
остались `1e20`, строгое `<` не сработало, и в таблице `-1`
(`ab_Zone.pas:635-654`). При равных расстояниях побеждает **первая связь в
порядке `.map`**, а не меньший индекс зоны; плоская таблица это сохраняет,
потому что `find_route` идёт по `zone_links_` в исходном порядке.

Перестроение: один раз после `set_map` и повторно только при смерти барьера
(A9b6). На тике `build_zone_routes` не вызывается. `set_zones` (используется
тестами и текущим слайсом, `srhd_vita_slice.cpp:2540`) остаётся, но получает
пустые связи; новый `set_map(const ArcadeMap&)` копирует зоны **и**
`zone_links`, затем вызывает `build_zone_routes()`.

### 1.5 `heading_inside`, `nearest_route_zone`, `random_route`

`ab_Zone_IsHeadingInside` (`ab_Zone.pas:702-720`):

```text
delta    = heading_difference(state.bearing, bearing_to(state, zone_center))
distance = spherical_distance(state, zone_center, R)
if zone.radius_units >= distance:
    result = true; delta = 0; angular_radius = 0   // в нативе AngularRadius не меняется
else:
    angular_radius = degrees(asin(clamp(zone.radius_units / distance, 0, 1)))
    result = |delta| < angular_radius              // строгое <
```

`ab_Zone_FindContainingOrNearest` (`ab_Zone.pas:469-501`) перебирает только
`Kind<5`: внутри (`distance < radius_units`) сразу возвращает зону и
`inside=true`; иначе запоминает минимальное `distance - radius_units` и
`inside=false`. Порядок — порядок `zones_`.

`ab_Zone_RandomRoute` (`ab_Zone.pas:750-779`) — случайное блуждание по
next-hop: `Steps` шагов, на каждом до 5 попыток выбрать `Candidate =
Current.Routes[random]`, пропуская `nil`, `Source`, `Current` и зоны без
строки `Routes`. В порте:

```text
random_route(source, steps):
  current = source
  for step in 1..steps:
      for attempt in 1..5:
          target = kind<5 zone с индексом rng_range(0, route_count-1) // порядок zones_
          cand = route_next(current, target)
          if cand >= 0 and cand != source and cand != current:
              current = cand; break
      if not picked: return -1
  return current
```

RNG — мира (`World::rng_*`) или per-ship LCG; выбор фиксируется в §6, вопрос 5.
Для A9b4 `random_route` нужен только `NoticeCollision`/retreat (A9b6), но
функция добавляется сейчас, чтобы не менять API позже.

### 1.6 API и файлы

| Функция | Файл | Натив |
|---|---|---|
| `World::set_map(const ArcadeMap&)` | `world.cpp` | загрузка зон/связей |
| `World::build_zone_routes()` | `zone.cpp` | `ab_Zone_BuildAllRoutes` (`:673-691`) |
| `World::route_next(int,int) const` | `zone.cpp` | `ab_Zone_GetRoute` (`:694-700`) |
| `World::nearest_route_zone(const SphericalState&, bool&) const` | `zone.cpp` | `ab_Zone_FindContainingOrNearest` (`:469-501`) |
| `World::heading_inside(const SphericalState&, int, double&, double&) const` | `zone.cpp` | `ab_Zone_IsHeadingInside` (`:702-720`) |
| `World::random_route(int,int)` | `zone.cpp` | `ab_Zone_RandomRoute` (`:750-779`) |

Поля `World` (`world.hpp:97-111`): `std::vector<ArcadeZoneLink>
zone_links_raw_`, `std::vector<ZoneLinkRuntime> zone_links_`,
`std::vector<ZoneRuntime> zone_runtime_`, `std::vector<int> zone_next_hop_`.
`zone_links_raw_` хранит порядок `.map` для tie-break; `zone_links_` — уже
посчитанные веса.

## 2. Восемь сенсоров, пороги и обход

### 2.1 Данные и темп

Поля нативного `TabShip`: `Outer/Middle/InnerAvoidanceDistance`,
`NextObstacleScanTick`, `ObstacleDistances[0..7]`, `ObstacleLevels[0..7]`
(`ab_Ship.pas:29-34`). В порте — в `ShipAi` (§4.2), чтобы не менять
`Ship` (`world.hpp:40-67`).

`TabShip.UpdateObstacleSensors` вызывается из `TabShip.Advance` после движения
(`ab_Ship.pas:636`) и сканирует не чаще раза в 4 тика:

```text
if tick >= next_obstacle_scan_tick:
    next_obstacle_scan_tick = tick + 4
    update_avoidance_distances()
    4 x get_stop_line_distances(bearing + 0/45/90/135)
    для i in 0..7: level[i] = ...
```

`ab_Ship.pas:778-798`. Это интервал, а не `tick % 4 == 0`: при
`next = 0` и `tick_` после `++tick_` сканы идут на тиках 1, 5, 9, …; тест
проверяет **интервал 4** и фиксирует абсолютную фазу (см. §6, вопрос 3).

### 2.2 Направления

Четыре вызова дают forward/backward пары (`ab_Ship.pas:786-789`):

```text
bearing + 0    -> [0] вперёд,        [4] назад
bearing + 45   -> [1] вперёд-вправо, [5] назад-влево
bearing + 90   -> [2] вправо,        [6] влево
bearing + 135  -> [3] назад-вправо,  [7] вперёд-влево
```

В `docs/a9b-arcade-extensions-plan.md:204` подписи `[3]`/`[7]` перепутаны;
приоритет у `ab_Ship.pas:786-789`. Поэтому `AvoidImmediateObstacle` смотрит
`[0]` (вперёд), `[1]` (вперёд-вправо), `[7]` (вперёд-влево)
(`ab_ShipAI.pas:691-698`).

### 2.3 `get_stop_line_distances`

Натив (`ab_StopLine.pas:520-593`):

- нет коллизионных линий → `ForwardDistance = BackwardDistance = 1e20`;
- строится look-at кадр на `SphereCameraDistance`, концы `FirstCollisionLine`
  проецируются; берутся только линии, у которых обе точки ближе центра кадра;
- пересечение отрезка с лучом `(0,0)-(0,1)` даёт `Hit.Y`;
  `Hit.Y <= 0` → forward `-Hit.Y`, `Hit.Y >= 0` → backward `Hit.Y` (минимум);
- перевод в длину дуги:

  ```text
  arc = degrees(asin(clamp(d / SphereRadius, 0, 1))) * (Pi * SphereRadius / 180)
  ```

  только если `d != 0` и `d < 1e15`.

```cpp
// include/srhd/game/arcade/collision.hpp
void get_stop_line_distances(const SphericalState& source,
                             const std::vector<ArcadePoint>& points,
                             const std::vector<ArcadeLine>& lines,
                             double sphere_radius,
                             double sphere_camera_distance,
                             double& forward, double& backward);

bool stop_line_blocked(const SphericalState& source,
                       const SphericalState& target,
                       double sphere_radius);
```

Фильтр — только `line.collidable`; индексы валидны после парсера
(`map.cpp:119-123`). `stop_line_blocked` — `forward < spherical_distance(...)`
(`ab_StopLine.pas:595-604`).

Допустимая аппроксимация: касательная плоскость по `bearing_to`/
`spherical_distance`, как в отражении (`world.cpp:139-148`), вместо точного
камерного кадра. Тогда нужно либо оставить формулу `asin`, либо явно
документировать, что возвращаемая величина — arc distance, и проверить допуск
на `2Stars`. В A9b4 рекомендуется точный кадр для сенсоров и касательная —
только как fallback (§6, вопрос 6).

### 2.4 Пороги и уровни

`TabShip.UpdateAvoidanceDistances` (`ab_Ship.pas:762-776`):

```text
if turn_speed * turn_speed_scale == 0:
    outer = middle = inner = 30
else:
    outer  = 180 / (turn_speed * turn_speed_scale) * (5 * max_speed)     / Pi * 2
    middle = 180 / (turn_speed * turn_speed_scale) * (5 * max_speed / 4) / Pi * 2
    inner  = 60
```

Уровни (`ab_Ship.pas:791-795`), границы строгие:

```text
level = 0 if d > outer
      = 1 if d > middle
      = 2 if d > inner
      = 3 otherwise        // d <= 60 -> 3
```

Для ИИ A9a (`turn_speed=2.5`, `scale=1`, `max_speed=7`) это
`outer ≈ 1604.3`, `middle ≈ 401.1`, `inner = 60`; для игрока (`3.3`, `11`) —
`outer ≈ 1908.6`, `middle ≈ 477.1`.

> **Про «256/60» из задания.** В `ab_Ship.pas` и `source/arcade` константы
> `256` нет. Натив использует **динамические** `Outer/Middle` (формулы выше) и
> фиксированный `Inner=60`; `256` не встречается ни в пороге, ни в
> `NextObstacleScanTick`. Если требование «256/60» — сознательная
> порт-константа (упрощение), её нужно вводить отдельным флагом
> `WorldConfig::fixed_avoidance_thresholds`, иначе golden-replay разойдётся с
> нативом. План по умолчанию реализует нативные пороги; «256/60» вынесено в
> §6, вопрос 2. A9a-гистерезис `60/80` (`docs/a9a-arcade-loop-slice-plan.md:437-451`)
> при этом удаляется.

### 2.5 Решение об объезде и перезапись поворота

`TabShipAI.AvoidImmediateObstacle` (`ab_ShipAI.pas:690-698`):

```text
if thrust <= 0: return
if levels[0] < 3 and levels[1] < 3 and levels[7] < 3: return
if levels[1] < levels[7]:      turn_input = +100   // вправо свободнее
else if levels[7] < levels[1]: turn_input = -100   // влево свободнее
// равенство — turn_input не меняется
```

Тяга не меняется. Функция вызывается **последней** в `DecideActions`
(`ab_ShipAI.pas:634`), поэтому может перезаписать поворот, выставленный
`follow_route` или манёвром. Кламп до `turn_speed * turn_speed_scale`
происходит позже, в `World::update_state` (`world.cpp:17-28`).

## 3. Пять боевых манёвров

### 3.1 `TargetPathClear`, `ReverseTargetBearing`, `IncomingThreat`

`TabShipAI.Advance` (`ab_ShipAI.pas:392-432`) после движения:

```text
TargetBearing        = bearing_and_distance(self -> target)
ReverseTargetBearing = bearing_and_distance(target -> self)
TargetPathClear = false
if target != nil:
    get_stop_line_distances(bearing + TargetBearing.delta, fwd, back)
    TargetPathClear = TargetBearing.distance < fwd
```

В порте:

```text
target.delta            = heading_difference(self.bearing, bearing_to(self.state, target.state))
target.distance         = spherical_distance(self.state, target.state, R)
reverse.delta           = heading_difference(target.state.bearing, bearing_to(target.state, self.state))
reverse.distance        = target.distance
target_path_clear       = target != nil && target.distance < forward_along(self.bearing + target.delta)
```

`IncomingThreat` считается **только для игрока** (`ab_ShipAI.pas:483-497`):
для каждого врага, кроме текущей цели, `|delta| < 5` и `distance < 400`.
Для ИИ флаг остаётся `false`; иначе `ScoreFlanking` станет неверным.

### 3.2 Автомат выбора и удержания

`DecideActions` (`ab_ShipAI.pas:501-558`):

```text
if TargetPathClear:
    if tick > ManeuverUntilTick: maneuver = unselected
    для каждого удерживаемого манёвра: если его Score < 0 -> unselected
    if maneuver < 0:
        best = 0
        для m в [approach, close, flank, reverse, follow_reverse]:
            score = Score_m()
            if score > best: best = score; maneuver = m
                             until = tick + (m == follow_reverse ? 500 : 100)
    выполнить routine выбранного манёвра
else:
    maneuver = unselected; until = 0; follow_route()
```

Следствия, которые надо сохранить:

- сравнение строго `>`, `BestScore` стартует с `0`: score `0` не выбирается;
- при равенстве побеждает более ранний манёвр в порядке вызовов;
- `ManeuverUntilTick` ставится только при новом выборе и **не продлевается**;
- сброс по `tick > until` или `Score < 0` (score пересчитывается каждый тик,
  поэтому случайная составляющая может снять манёвр досрочно);
- если все score `<=0`, routine не вызывается и остаются предыдущие
  `thrust/turn_input`; `avoid_immediate_obstacle` всё равно вызывается.

### 3.3 Управление манёврами

`StartThrust = 2.5`, `StartReverseThrust = -1.8`, `StopThrust = 0`
(`ab_Ship.pas:361-380`).

| Манёвр | `turn_input` | Тяга | Источник |
|---|---|---|---|
| `kApproach` | `TargetBearing.delta` | если `MinRange*0.8 < Distance`: `t = remap(|Δ|,0,180,2.5,0)`, `thrust = remap(Distance,100,1000,0.5,1) * t`; иначе `-1.8` | `ab_ShipAI.pas:760-777` |
| `kCloseEvasion` | `|reverse.Δ| < 20 ? -Δ : Δ` | `-1.8` | `ab_ShipAI.pas:783-795` |
| `kFlank` | `Δ > 0 ? Δ - 65 : Δ + 65` | `remap(Distance,100,1000,0.5,1) * 2.5` | `ab_ShipAI.pas:806-819` |
| `kReverseTurn` | `Δ` | `-1.8` | `ab_ShipAI.pas:834-845` |
| `kFollowReverse` | **не трогает** `turn_input` | `-1.8` | `ab_ShipAI.pas:858-867` |

`Δ = TargetBearing.BearingDeltaDegrees`. `kFollowReverse` сохраняет поворот
от предыдущей routine/`FollowDirectDestination`, потому что
`MatchReversingTarget` вызывает только `StartReverseThrust`.

Где именно переопределяются `thrust/turn_input`:

- routine манёвра пишет их в `Ship` (в нативе — `TabShip.SetTurnInput`,
  `StartThrust/StartReverseThrust`, `ab_Ship.pas:355-380`; в порте это поля
  `Ship::turn_input` и `Ship::thrust`, `world.hpp:45-46`);
- `avoid_immediate_obstacle` вызывается после и может перезаписать
  `turn_input` (`ab_ShipAI.pas:634,690-698`);
- `World::update_state` в следующем тике клампит поворот
  (`world.cpp:17-28`), `World::advance` применяет тягу
  (`world.cpp:33-37`).

### 3.4 Scores

`RandomRange(a,b)` — включительный, per-object LCG `RandomState`
(`ab_Object.pas:378-391`):

```text
RandomState = 16807 * (RandomState mod 127773) - 2836 * (RandomState div 127773)
Result = |Integer(RandomState) - 1|
Result = a + Result mod (b - a + 1)
```

| Score | Формула | Диапазон | Источник |
|---|---|---|---|
| `ScoreApproach` | `1 + rand(-1,1)` | `0..2` | `ab_ShipAI.pas:775-782` |
| `ScoreCloseEvasion` | `0`; если `Distance<200 && |Δ|<40` → `2`; иначе если `|Δ|>90` → `-1` | `-1,0,2` | `ab_ShipAI.pas:793-804` |
| `ScoreFlanking` | `rand(0,2)`; если `|reverse.Δ|<30 && Distance<500`: `+1`, `+1` если `|Δ|>|reverse.Δ|`, `+1` если игрок и `Health < round(Max*0.4)`, `+1` если `IncomingThreat`, `+rand(-1,1)`; затем `-1` если `Distance>500`; `-2` если `Health > Max*0.7` | зависит | `ab_ShipAI.pas:817-832` |
| `ScoreReverseTurn` | `0`; если `|Δ|>120` и хотя бы один из `levels[3],[4],[5] == 0`: `+3`, `+1` игроку при низком HP, `+rand(-2,2)`; иначе `-1` | `-1` или `1..6` | `ab_ShipAI.pas:843-856` |
| `ScoreReverseFollowing` | `0`; если `|Δ|<20 && |reverse.Δ|<30 && levels[4]<=1 && target.thrust<0`: `+2`, `+2` если `MaxRange*0.7 < Distance`, `+rand(-1,1)`; иначе `-1` | `-1` или `1..5` | `ab_ShipAI.pas:865-880` |

`ScoreReverseTurn` требует именно **нулевой** уровень (далеко), а не близкий.
`ScoreReverseFollowing` требует, чтобы цель уже давала задний ход.

### 3.5 Удержание

| Манёвр | `ManeuverUntilTick` |
|---|---|
| approach / close / flank / reverse | `tick + 100` |
| follow_reverse | `tick + 500` |

Новое значение ставится только при выборе, не при удержании
(`ab_ShipAI.pas:517,524,531,538,544`). Сброс — `tick > until` или
`Score < 0`; при `TargetPathClear=false` — `until=0` и `follow_route`
(`ab_ShipAI.pas:553-558`).

### 3.6 Дальности оружия

`MinimumWeaponRange`/`MaximumWeaponRange` — минимум/максимум `Range` по слотам
оружия (`ab_Ship.pas:542-561`); при отсутствии оружия первое `1e20`, второе
`0`. В порте `Weapon` (`world.hpp:19-26`) поля `range` нет — его нужно
добавить (или вычислять `projectile_speed * lifetime_ticks`) до включения
`ScoreApproach`, `ScoreFlanking`, `ScoreReverseFollowing`. Иначе эти score
нельзя воспроизвести (см. §6, вопрос 8).

## 4. Предлагаемые структуры, функции и порядок `step`

### 4.1 `zone.hpp` / `zone.cpp`

Структуры из §1.1. Функции — таблица §1.6. Файл не зависит от `World`:
`build_zone_routes` можно сделать свободной функцией, принимающей
`zones/links/config`, а `World` — тонкой обёрткой. Это упрощает unit-тесты
маршрутов без спавна кораблей.

### 4.2 `ai.hpp` / `ai.cpp`

```cpp
// include/srhd/game/arcade/ai.hpp
enum class CombatManeuver : int {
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

  CombatManeuver maneuver = CombatManeuver::kUnselected;
  int maneuver_until_tick = 0;
  bool incoming_threat = false;

  std::array<double, 8> obstacle_distances{};
  std::array<int, 8> obstacle_levels{};
  int next_obstacle_scan_tick = 0;
  double outer_avoidance_distance = 30.0;
  double middle_avoidance_distance = 30.0;
  double inner_avoidance_distance = 60.0;

  std::uint32_t random_state = 1;  // per-ship LCG, как ab_Object.pas:378-391
};
```

Функции `ai.cpp`:

```cpp
void update_ai_nav(const World&, const Ship&, ShipAi&);          // CurrentZone (до движения)
void update_obstacle_sensors(const World&, const Ship&, ShipAi&); // после движения
void avoid_immediate_obstacle(const Ship&, ShipAi&);
void follow_route(const World&, const Ship&, ShipAi&);
bool is_blocked(const World&, const Ship&, int route_zone);
void ai_think(const World&, Ship&, ShipAi&);                      // DecideActions
int score_approach(...); int score_close_evasion(...);
int score_flanking(...); int score_reverse_turn(...);
int score_reverse_following(...);
void apply_maneuver(World&, Ship&, ShipAi&);                      // dispatch routine
int random_range(ShipAi&, int a, int b);                          // per-ship LCG
```

`World` получает `std::vector<ShipAi> ai_` с тем же индексом, что
`ships_`. Корабли не удаляются (только `alive=false`), поэтому индексы
стабильны. `World::ensure_ai()` вызывается в начале `step()` и добивает
`ai_.resize(ships_.size())`, потому что тесты и слайс могут добавлять корабли
через `ships().push_back` (`world.hpp:73`).

### 4.3 `collision.hpp` / `collision.cpp`

Добавить `get_stop_line_distances` и `stop_line_blocked` (§2.3). Сигнатуры
могут быть методами `World`/`StopLineIndex`; важно сохранить `1e20`, фильтр
`line.collidable`, формулу перевода в дугу и направление forward/backward.

### 4.4 Изменения `World`

```cpp
// world.hpp
void set_map(const ArcadeMap& map);              // зоны + связи + build
void build_zone_routes();
int route_next(int source, int target) const noexcept;
int nearest_route_zone(const SphericalState&, bool& inside) const;
bool heading_inside(const SphericalState&, int zone,
                    double& bearing_delta, double& angular_radius) const;
int random_route(int source, int steps);

private:
void update_ai_nav(Ship&, ShipAi&);
void update_obstacle_sensors(Ship&, ShipAi&);
void ai_think(Ship&, ShipAi&);
void ensure_ai();

std::vector<ArcadeZoneLink> zone_links_raw_;
std::vector<ZoneLinkRuntime> zone_links_;
std::vector<ZoneRuntime> zone_runtime_;
std::vector<int> zone_next_hop_;
std::vector<ShipAi> ai_;
```

`set_zones` (`world.hpp:75`) остаётся для A9a-тестов и очищает связи:
`zone_links_raw_.clear(); build_zone_routes();`. `set_stop_map`
(`world.hpp:88-91`) не меняется. `update_ai` (`world.cpp:302-335`) удаляется
или превращается в `follow_direct_destination`-заглушку; простой ближайший
враг переносится в `ai_think` как выбор цели, а не как управление.

### 4.5 Порядок `step`

Сейчас (`world.cpp:389-402`):

```text
++tick
update_ai()          // решение до движения, применяется в этом же тике
update_state()       // все корабли
advance()            // все корабли
advance_projectiles()
resolve_projectile_hits()  // чётные тики
```

Натив (`ab_MainForm.pas:2743-2790`): ввод → `UpdateState` всех → `Advance`
всех (внутри `TabShipAI.Advance` после движения считается
`TargetPathClear` и вызывается `DecideActions`) → триггеры → камера.
`CurrentZone`/`HeadingInsideCurrentZone` считаются в `UpdateState`
(`ab_ShipAI.pas:380-390`), сенсоры — в `TabShip.Advance`
(`ab_Ship.pas:636`). Значит, решение ИИ применяется со **следующего** тика.

Предлагаемый порядок A9b4:

```text
++tick
for ship: update_ai_nav(ship, ai)          // CurrentZone по состоянию до движения
for ship: update_state(ship)               // поворот + scales
for ship: advance(ship)                    // движение
for ship: update_obstacle_sensors(ship, ai)// раз в 4 тика, после движения
for ship: if ai_enabled: ai_think(ship, ai)// решение на следующий тик
advance_projectiles()
if (tick & 1) == 0: resolve_projectile_hits()
objective/triggers
```

Отклонение: `ai_think` вызывается после движения **всех** кораблей, а не
внутри списка после каждого. Это детерминированнее, но позже стоящие корабли
видят уже перемещённых ранних. Задержка 1 тик сохраняется; отклонение
фиксируется тестом F4/I1. Альтернатива — `for ship: { advance; if ai:
ai_think; }` ближе к нативу, но зависит от порядка объектов.

### 4.6 Файлы и CMake

| Файл | Содержимое |
|---|---|
| `include/srhd/game/arcade/zone.hpp` + `src/game/arcade/zone.cpp` | `ZoneRuntime`, `ZoneLinkRuntime`, build/route/heading/random |
| `include/srhd/game/arcade/ai.hpp` + `src/game/arcade/ai.cpp` | `ShipAi`, `CombatManeuver`, sensors, routes, scores, maneuvers |
| `include/srhd/game/arcade/collision.hpp` + `src/game/arcade/collision.cpp` | `get_stop_line_distances`, `stop_line_blocked` |
| `include/srhd/game/arcade/world.hpp` + `src/game/arcade/world.cpp` | `set_map`, поля графа/`ai_`, новый `step` |
| `tests/game/arcade/ai_route_tests.cpp` | R-тесты |
| `tests/game/arcade/ai_sensor_tests.cpp` | S-тесты |
| `tests/game/arcade/ai_maneuver_tests.cpp` | M-тесты |
| `tests/game/arcade/ai_integration_tests.cpp` | I-тесты |
| `CMakeLists.txt` | новые `.cpp` в `srhd_game_arcade` (`:252-260`), `add_test` по образцу (`:438-461`) |

## 5. Фазовые тесты и приёмка

Порядок — по зависимостям: маршруты → сенсоры/обход → `FollowRoute` →
манёвры → интеграция. A9a-тесты (`ai_tests.cpp:33-82`, `world_tests.cpp`)
сохраняются; тест «ИИ поворачивает к игроку» остаётся валидным, но проверяет
уже новый `ai_think`.

### 5.1 R — граф зон и next-hop

- **R1** цепочка `A—B—C`: `route_next(A,C)=B`, `route_next(B,C)=C`.
- **R2** нет связи/недостижимая цель: `route_next=-1`; `Source=Target=-1`;
  `Target.Kind>=5 → -1`.
- **R3** веса: путь `10+10` предпочитается пути `25`; вес — сферическая
  дистанция центров, не радиусы зон.
- **R4** равные расстояния: побеждает связь, первая в порядке `.map`.
- **R5** путь через `Kind>=5` разрешён как транзит, но строка/цель `Kind>=5`
  даёт `-1`.
- **R6** `heading_inside`: `Radius >= Distance → true, delta=0`; иначе
  `angular_radius = asin(R/D)`, `|delta| == angular_radius → false`.
- **R7** `nearest_route_zone`: внутри — она; снаружи — минимальное
  `Distance - Radius`; `Kind>=5` игнорируются.
- **R8** `random_route`: один seed → одинаковая последовательность; шаги
  2/3–4; ≤5 попыток; `-1` при исчерпании.
- **R9** идемпотентность: повторный `build_zone_routes` даёт ту же таблицу;
  `2Stars.map` — эталонная таблица из отдельного скрипта.

**Acceptance-логи:**

```text
arcade zones: routes <n> links <n> next_hop <int> target <int>
arcade ai nav: zone <int> inside <0|1> nearest <int>
```

### 5.2 S — сенсоры, уровни, обход

- **S1** синтетическая линия впереди: `forward ≈` длина дуги,
  `backward=1e20`; без линий — оба `1e20`.
- **S2** направления: линия на `bearing+45` попадает в `[1]` (forward), линия
  сзади-слева — в `[5]` или `[7]` по таблице §2.2.
- **S3** границы: `d > outer → 0`, `d == outer → 1`,
  `middle < d <= outer → 1`, `d == middle → 2`, `d == inner(60) → 3`,
  `d < 60 → 3`.
- **S4** темп: между сканами (`tick+1..+3`) уровни не меняются, на `+4`
  пересчитываются; интервал ровно 4.
- **S5** `avoid_immediate_obstacle`: `thrust<=0` — без изменений;
  `levels[1] < levels[7] → +100`; `levels[7] < levels[1] → -100`; равенство —
  без изменений; срабатывает при любом из `[0],[1],[7] >= 3`.
- **S6** `turn_speed * scale == 0 → outer=middle=inner=30`.
- **S7** «256/60» (если включат флаг): проверить отдельно от нативных
  порогов и зафиксировать отклонение в golden-логе.

**Acceptance-логи:**

```text
arcade ai sensors: tick <n> fwd <int> right <int> left <int> levels <a,b,...>
arcade ai avoid: thrust <int> levels <a,b,...> turn <int>
```

### 5.3 F — маршрут, `TargetPathClear`, `IsBlocked`, порядок

- **F1** `target_path_clear=false` → манёвр сброшен, `until=0`, вызван
  `follow_route`.
- **F2** линия между кораблём и next-hop: `is_blocked=true`, `follow_route`
  не пересекает линию за N тиков.
- **F3** `heading_inside_route`: тяга включена, поворот к 0 при
  `|route_bearing| < angular_radius/2`.
- **F4** нативная задержка: после `spawn` первый `step` не меняет скорость ИИ
  от нового решения; решение применяется на следующем тике.
- **F5** `target_path_clear`: цель за линией → `false`, цель до линии →
  `true` (`target.distance < forward`).
- **F6** нет цели → `target_path_clear=false`, маршрут не зацикливается.

### 5.4 M — манёвры

- **M1** `ScoreApproach ∈ {0,1,2}`.
- **M2** `ScoreCloseEvasion`: `Distance<200 && |Δ|<40 → 2`; `|Δ|>90 → -1`;
  иначе `0`.
- **M3** `ScoreReverseTurn`: без нулевого `[3]/[4]/[5] → -1`; с нулевым →
  `3 + rand(-2,2)`, плюс бонус игрока при низком HP.
- **M4** `ScoreReverseFollowing`: `target.thrust<0` обязателен; при
  `levels[4]>1 → -1`; при большой дистанции `+2`.
- **M5** удержание: approach/close/flank/reverse — 100 тиков; follow_reverse —
  500; `until` не продлевается.
- **M6** сброс по `tick > until` и по `Score < 0`.
- **M7** порядок при равенстве: approach побеждает close/flank/reverse/follow
  при одинаковом score.
- **M8** score `0` не выбирается (`best=0`, `score > best`).
- **M9** `apply_maneuver` для каждого манёвра пишет ожидаемые
  `turn_input/thrust` (таблица §3.3).
- **M10** `avoid_immediate_obstacle` перезаписывает поворот манёвра, не
  трогает тягу.
- **M11** `IncomingThreat` ставится только для игрока.
- **M12** RNG: один seed → одинаковая последовательность выборов; при
  per-ship LCG сравнить с эталонными значениями `RandomRange`.

**Acceptance-логи:**

```text
arcade ai maneuver: <approach|close|flank|reverse|follow_reverse> until <tick>
arcade ai score: approach <n> close <n> flank <n> reverse <n> follow <n>
arcade ai threat: incoming <0|1> target <i>
```

### 5.5 I — интеграция и replay

- **I1** 1000 тиков фиксированного боя: тот же seed → тот же хеш
  `(tick, позиции, bearing, health, maneuver, until)`.
- **I2** ИИ проходит маршрут из 2–3 зон без пересечения stop-линий; при
  застревании срабатывает `avoid_immediate_obstacle`.
- **I3** 10 000 тиков без NaN/Inf.
- **I4** 100 кораблей / 10 000 тиков — без аллокаций в горячем цикле (кроме
  спавна); `build_zone_routes` не вызывается на тике.
- **I5** `2Stars.map`: next-hop для случайной пары зон совпадает с эталонной
  таблицей, посчитанной отдельным тестом/скриптом.

**Команды приёмки:**

```sh
cmake -S port/cpp -B /tmp/srhd-a9b4-build
cmake --build /tmp/srhd-a9b4-build
ctest --test-dir /tmp/srhd-a9b4-build -R arcade --output-on-failure
```

Плюс ASan/UBSan и `-Wall -Wextra -Wpedantic` без предупреждений.

## 6. Открытые вопросы

1. **Tie-break и индексация.** Делать плоскую таблицу `[source][target]` по
   индексам зон (план) или воспроизводить `RouteIndex`/`Routes` как в нативе?
   Плоская таблица удобнее, но требует доказать, что фильтры `Kind<5` и
   `Source=Target` дают тот же `nil`.
2. **«256/60».** В исходнике таких констант нет: `Inner=60`, а
   `Outer/Middle` динамические. Нужно подтвердить, что «256/60» — не
   опечатка/не требование фиксированных порогов; если да, вводить ли
   `WorldConfig::fixed_avoidance_thresholds`?
3. **Фаза скана сенсоров.** `NextObstacleScanTick=0` при `++tick_` в начале
   тика даёт сканы на 1,5,9,… Зафиксировать эту фазу или `tick % 4 == 0`?
   Golden-replay зависит от абсолютной фазы, не только от интервала.
4. **Алгоритм маршрутов.** Буквальная рекурсивная релаксация (точный порядок,
   риск глубокой рекурсии) или Дейкстра с явным tie-break по порядку связей?
   Второе быстрее, но требует проверки эквивалентности на `2Stars`.
5. **RNG манёвров.** Per-ship LCG `RandomState` (`ab_Object.pas:378-391`) для
   побитового replay или `World::rng` для простоты тестов? План склоняется к
   per-ship LCG; это надо утвердить до golden-тестов.
6. **`GetDistances` и полюса.** Точный камерный кадр на
   `SphereCameraDistance` или касательная аппроксимация? Какой допуск считать
   приёмочным на `2Stars` и как вести себя у полюсов?
7. **Момент `ai_think`.** После всех `advance` (план) или внутри списка после
   каждого корабля (ближе к нативу)? От этого зависит, видят ли поздние
   корабли позиции ранних.
8. **Дальность оружия.** Добавлять `Weapon::range` или вычислять
   `projectile_speed * lifetime_ticks`? От этого зависят `ScoreApproach`,
   `ScoreFlanking`, `ScoreReverseFollowing`.
9. **Округление HP.** Натив сравнивает целый `Health` с
   `Round(MaxHealth*0.4/0.7)`, в порте `health/max_health` — `double`.
   Округлять при сравнении (`std::round`) или хранить целым?
10. **Застревание и потеря цели.** Натив не хранит историю маршрута;
    `follow_route` может циклически ходить у стены. Добавлять ли
    таймаут/`RecentHitCount` сверх натива уже в A9b4a, или оставить A9b6?
    Также решить, сбрасывать ли `thrust/turn_input` при потере цели (натив
    их сохраняет).
