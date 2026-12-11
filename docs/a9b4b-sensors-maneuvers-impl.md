# A9b4b — аркада: восемь сенсоров и пять боевых манёвров (план реализации)

Планировочный документ, не срез: `port/cpp`, тесты, срез и другие документы не
меняются, коммитов нет. Новый файл — только этот. Документ переводит
`docs/a9b-navigation-maneuvers-design.md` и
`docs/a9b4-navigation-maneuvers-impl-plan.md` (метка **A9b4b** = бывший A9b3,
манёвры) в конкретные правки поверх уже слитого A9b4a: `ZoneGraph`,
`repel_overlaps`, `World::step`, `Ship`, stop-линии и по-прежнему **простой**
`update_ai` (`port/cpp/src/game/arcade/world.cpp:303-336`).

Обозначения: `ab_Ship.pas:786` — строка из
`/home/ing156/projects/SRHDW-release-2025-10-13/source/arcade`; `world.cpp:303` —
строка порта. Углы — градусы; долгота `[0,360)`, полярный `0..180`; курс
(`bearing`) — по часовой стрелке от «вверх». Расстояния — arc units на сфере
радиуса `SphereRadius` (`ab_Global.pas:95`, по умолчанию 1000; `2Stars.map` —
1000). `SphereCameraDistance` по умолчанию 2300 (`ab_Global.pas:96`). Один тик —
20 мс. `ArcadeTickCount` инкрементируется **до** `UpdateState`/`Advance`
(`ab_MainForm.pas:2743`), что совпадает с `++tick_` в начале `World::step`
(`world.cpp:449`).

## 0. Что уже есть и границы A9b4b

| Элемент | Сейчас в порте | Источник |
|---|---|---|
| Порядок `step` | `++tick → update_ai → UpdateState → Advance → снаряды → (чёт) hits+repel` | `world.cpp:448-462` |
| `Ship` | `thrust`, `turn_input`, `turn_speed`, `max_speed`, scales, health, team, `ai_enabled` | `world.hpp:42-69` |
| `Weapon` | нет поля `range`; есть `projectile_speed`, `lifetime_ticks` | `world.hpp:19-27` |
| Простой ИИ | ближайший враг, `turn ±100`, тяга по `|Δ|`, огонь при `|Δ|<5` | `world.cpp:303-336` |
| Stop-линии | `set_stop_map` хранит точки/линии | `world.hpp:90-93`, `world.hpp:110-111` |
| Коллизии | только `collide_and_reflect` | `collision.hpp:14`, `collision.cpp:11-32` |
| Сферическая математика | `wrap_heading`, `heading_difference`, `remap_clamped`, `spherical_distance`, `bearing_to`, `advance_*` | `sph.hpp:11-32` |
| Граф зон | `ZoneGraph` (веса + all-pairs next-hop), строится **вне** `World` | `nav.hpp:11-26`, `nav.cpp:18-69` |

A9b4b добавляет:

- `get_stop_line_distances` и `stop_line_blocked` в `collision.*`;
- `ObstacleDistances[8]`/`ObstacleLevels[8]`, скан раз в 4 тика,
  `update_avoidance_distances`, `avoid_immediate_obstacle`;
- `ShipAi`, `CombatManeuver`, `TargetPathClear`, `IncomingThreat`, пять `Score*`,
  удержание `ManeuverUntilTick`, пять routine манёвров;
- перенос решения ИИ **после** движения (нативная задержка 1 тик), замену
  `update_ai` на `ai_think` + `follow_route`.

Вне границ: маршруты/релаксация (уже `ZoneGraph`, A9b4a), оружие и его веера,
урон, награды, переходы `Kind=2..4`, камера, ассеты, `NoticeCollision`/retreat.
A9b4b не меняет публичный контракт `World::step()`.

## 1. Сенсоры: 4 вызова, темп, пороги, `get_stop_line_distances`

### 1.1 Четыре вызова → восемь направлений

`TabShip.UpdateObstacleSensors` (`ab_Ship.pas:779-798`) делает **ровно четыре**
вызова `ab_StopLine_GetDistances` (`ab_Ship.pas:786-789`). Каждый вызов пускает
луч вдоль переданного курса и **назад**, поэтому четыре вызова дают восемь
направлений:

```text
GetDistances(bearing + 0)    -> [0] вперёд,        [4] назад
GetDistances(bearing + 45)   -> [1] вперёд-вправо, [5] назад-влево
GetDistances(bearing + 90)   -> [2] вправо,        [6] влево
GetDistances(bearing + 135)  -> [3] назад-вправо,  [7] вперёд-влево
```

`ab_Ship.pas:786-789`; `ab_StopLine_GetDistances` (`ab_StopLine.pas:520-593`)
возвращает `Forward` и `Backward`. Точное соответствие относительно носа:

| Индекс | Направление | Формула | Типичное использование |
|---:|---|---|---|
| 0 | вперёд | `bearing` | `avoid[0]`, `TargetPathClear`, `ScoreReverseTurn` |
| 1 | вперёд-вправо | `bearing+45` | `avoid[1]` |
| 2 | вправо | `bearing+90` | — |
| 3 | назад-вправо | `bearing+135` | `ScoreReverseTurn` |
| 4 | назад | `bearing+180` | `ScoreReverseTurn`, `ScoreReverseFollowing` |
| 5 | назад-влево | `bearing-135` | `ScoreReverseTurn` |
| 6 | влево | `bearing-90` | — |
| 7 | вперёд-влево | `bearing-45` | `avoid[7]` |

То есть `[7]` — **передний левый**, `[3]` — задний правый. В
`docs/a9b-arcade-extensions-plan.md:204` подписи `[3]`/`[7]` перепутаны; приоритет
у исходника `ab_Ship.pas:786-789`. Запись «bearing/±45/90/135» из задания
реализуется именно так: «±45» появляется как обратные направления вызовов
`+45`/`+135` (`[5]`, `[7]`), а не как отдельные вызовы. Дополнительных
`GetDistances` на `−45`/`−90`/`−135` в нативе нет.

### 1.2 Темп: «не чаще раза в 4 тика»

```text
if ArcadeTickCount >= NextObstacleScanTick:
    NextObstacleScanTick = ArcadeTickCount + 4
    UpdateAvoidanceDistances
    4 x GetDistances
    for i in 0..7: level[i] = ...
```

`ab_Ship.pas:783-796`. Это **интервал** 4, а не `tick % 4 == 0`. При
`NextObstacleScanTick = 0` (поле объявлено `ab_Ship.pas:33`, объект создаётся с
нулевым состоянием) и `++tick_`/`Inc(ArcadeTickCount)` в начале тика сканы идут
на тиках **1, 5, 9, 13, …** (если корабль существует с тика 0). Для позже
заспавненного корабля — на первом его тике, далее +4.

В порте поле `next_obstacle_scan_tick` живёт в `ShipAi`, а не в `Ship`
(§4.1). Функция вызывается из `World::step` после `advance` каждого корабля
(§4.4), то есть видит уже перемещённое состояние, как натив
(`ab_Ship.pas:636`: `UpdateObstacleSensors` внутри `TabShip.Advance` после
`inherited Advance`).

### 1.3 Пороги `Outer/Middle/Inner` и уровни

`TabShip.UpdateAvoidanceDistances` (`ab_Ship.pas:763-777`):

```text
if TurnSpeed = 0:
    Outer = Middle = Inner = 30
else:
    Outer  = 180 / (TurnSpeed * TurnSpeedScale) * (5 * MaxSpeed)     / Pi * 2
    Middle = 180 / (TurnSpeed * TurnSpeedScale) * (5 * MaxSpeed / 4) / Pi * 2
    Inner  = 60
```

`ab_Ship.pas:765-775`. Уровни (`ab_Ship.pas:791-795`), сравнения **строгие**:

```text
level = 0 if d > Outer
      = 1 if d > Middle       (Middle < d <= Outer)
      = 2 if d > Inner        (Inner  < d <= Middle)
      = 3 otherwise           (d <= Inner)
```

Границы: ровно `Outer` → 1, ровно `Middle` → 2, ровно `Inner = 60` → 3. Для ИИ
A9a (`turn_speed = 2.5`, `turn_speed_scale = 1`, `max_speed = 7`)
`Outer = 5040/π ≈ 1604.3`, `Middle = 1260/π ≈ 401.1`, `Inner = 60`. Для игрока
(`3.3`, `11`) `Outer = 6000/π ≈ 1909.9`, `Middle = 1500/π ≈ 477.5`,
`Inner = 60`.

> **Гистерезис `60/80` удаляется.** В нативе его нет: `Inner = 60`, `Outer` и
> `Middle` динамические. `60/80` — добавка A9a
> (`docs/a9a-arcade-loop-slice-plan.md:437-451`). A9b4b переходит на нативные
> `Outer/Middle/Inner` и `ObstacleLevels`. Констант `256` в `source/arcade` тоже
> нет (см. §6, вопрос 2).

Порог считается на каждом скане по **текущему** `turn_speed_scale` (натив
обновляет его в `UpdateState`, `ab_Ship.pas:594-604`; порт — в
`world.cpp:26-27`). Поэтому порядок «`update_state` до `advance` до сенсоров»
надо сохранить.

### 1.4 Предлагаемый `get_stop_line_distances` в порте

Натив (`ab_StopLine.pas:520-593`):

1. нет ни одной `FirstCollisionLine` → `Forward = Backward = 1e20`;
2. строится look-at кадр на `SphereCameraDistance` из точки источника, ось — на
   центр сферы; берутся только линии, у которых **оба** конца ближе центра
   кадра (`A.Z < CenterDepth && B.Z < CenterDepth`; в сферической модели это
   «оба конца в пределах 90° от источника»);
3. концы линии проецируются; отрезок должен пересекать вертикальную ось
   (`A.X` и `B.X` по разные стороны от 0);
4. пересечение с лучом `(0,0)-(0,1)` даёт `Hit.Y`; `Hit.Y <= 0` → forward
   (`-Hit.Y`), `Hit.Y >= 0` → backward (`Hit.Y`), берётся минимум;
5. перевод: `degrees(asin(clamp(d / SphereRadius, 0, 1))) * (Pi * SphereRadius /
   180)`, только если `d != 0` и `d < 1e15` (`ab_StopLine.pas:586-589`).

`Hit.Y` — это **боковое смещение на радиусе R** (концы лежат на сфере), поэтому
`asin(d/R)` восстанавливает угол, а множитель — длину дуги. Точный камерный кадр
строить не обязательно: ту же величину даёт сферическая модель концов.

Предлагаемая сигнатура (в стиле текущего `collision.hpp`):

```cpp
// include/srhd/game/arcade/collision.hpp
void get_stop_line_distances(const SphericalState& source,
                             const std::vector<ArcadePoint>& points,
                             const std::vector<ArcadeLine>& lines,
                             double sphere_radius,
                             double& forward, double& backward);

bool stop_line_blocked(const SphericalState& source,
                       const SphericalState& target,
                       double sphere_radius);
```

Алгоритм (сферическая аппроксимация, воспроизводящая `asin`-перевод):

```text
forward = backward = 1e20
if нет коллизионных линий: return
for line in lines:
    if not line.collidable: continue
    for endpoint in {points[line.first], points[line.last]}:
        D    = spherical_distance(source, endpoint, R)      // длина дуги
        beta = heading_difference(source.bearing, bearing_to(source, endpoint))
        theta = D / R                                        // радианы
        // оба конца должны быть ближе центра кадра = в пределах 90°
        if theta >= Pi/2: skip line
        x = R * sin(theta) * sin(radians(beta))              // боковое смещение
        y = R * sin(theta) * cos(radians(beta))              // вдоль курса
    if (x1 - x2) == 0: continue                              // параллельна оси
    if not (x1 и x2 по разные стороны или один == 0): continue
    t = x1 / (x1 - x2)
    hit = y1 + t * (y2 - y1)
    if hit <= 0: forward  = min(forward,  -hit)
    else:        backward = min(backward,  hit)
if forward  < 1e15 and forward  != 0:
    forward  = degrees(asin(clamp(forward  / R, 0, 1))) * (Pi * R / 180)
if backward < 1e15 and backward != 0:
    backward = degrees(asin(clamp(backward / R, 0, 1))) * (Pi * R / 180)
```

`stop_line_blocked` — это `forward < spherical_distance(source, target)`
(`ab_StopLine.pas:595-604`), с лучом вдоль `bearing_to(source, target)`.

Замечания:

- `sphere_camera_distance` из сигнатуры опущен: в сферической модели глубина
  сокращается, остаётся только фильтр «`< 90°`». Если позже понадобится точный
  камерный кадр для golden-replay, параметр возвращается (§6, вопрос 1).
- `spherical_distance`/`bearing_to` берутся из `sph.hpp`; `points` — `float`,
  переводятся в `SphericalState`.
- В отличие от `collide_and_reflect` (`collision.cpp:11-32`), это не отражение,
  а отдельный проход; общий код не выделяем.
- Фильтр только `line.collidable`; индексы валидны после парсера
  (`map.cpp:119-123`).

## 2. Решение об объезде и перезапись поворота

`TabShipAI.AvoidImmediateObstacle` (`ab_ShipAI.pas:691-698`):

```text
if Thrust <= 0: return
if Levels[0] < 3 and Levels[1] < 3 and Levels[7] < 3: return
if Levels[1] < Levels[7]:      TurnInput = +100   // вправо свободнее
else if Levels[7] < Levels[1]: TurnInput = -100   // влево свободнее
// равенство — TurnInput не меняется
```

Существенно:

- срабатывает только при `Thrust > 0` и хотя бы одном `>= 3` среди передних
  `[0],[1],[7]`;
- **не трогает тягу**, только `turn_input`;
- вызывается **последним** в `DecideActions` (`ab_ShipAI.pas:631`), после
  `FollowRoute`/routine манёвра/`FollowDirectDestination`, поэтому перезаписывает
  поворот, выставленный ими;
- кламп до `turn_speed * turn_speed_scale` происходит позже, в
  `World::update_state` (`world.cpp:17-28`), а не в самой функции;
- при равенстве `Levels[1] == Levels[7]` поворот остаётся от предыдущего шага.

В порте это `void avoid_immediate_obstacle(const Ship&, ShipAi&)`, вызывается
последней строкой `ai_think` (после выбора/применения манёвра и firing-гейта).
Поскольку `update_ai` заменяется, старый безусловный `turn_input = ±100`
(`world.cpp:327`) исчезает; поворот теперь задают манёвр/маршрут, а обход —
только при опасной близости.

## 3. Пять боевых манёвров

### 3.1 Включение, сброс, выбор, удержание

`DecideActions` (`ab_ShipAI.pas:472-658`) запускает манёвры только при
`TargetPathClear`. Флаг считается в `TabShipAI.Advance` после движения
(`ab_ShipAI.pas:425-430`):

```text
TargetBearing        = bearing_and_distance(self -> target)
ReverseTargetBearing = bearing_and_distance(target -> self)
TargetPathClear = false
if target != nil:
    GetDistances(bearing + TargetBearing.delta, fwd, back)
    TargetPathClear = TargetBearing.distance < fwd
```

Если цели нет — `TargetPathClear` остаётся `false`.

При `TargetPathClear` (`ab_ShipAI.pas:501-551`):

1. `tick > ManeuverUntilTick` → `CombatManeuver = amUnselected` (`:503`);
2. удерживаемый манёвр сбрасывается, если его `Score* < 0` (`:504-508`);
   `Score*` пересчитывается каждый тик, поэтому случайная составляющая может
   снять манёвр досрочно;
3. если `CombatManeuver < 0` (`amUnselected = -1`, `ab_ShipAI.pas:11-16`),
   scores считаются в порядке `Approach → CloseEvasion → Flank → ReverseTurn →
   FollowReverse`, берётся строго больший (`>`), `BestScore` стартует с `0`
   (`:509-545`) — score `0` не выбирается, при равенстве побеждает более ранний;
4. новому манёвру ставится `ManeuverUntilTick = tick + 100`; только
   `amFollowReverse` — `tick + 500` (`:517,524,531,538,544`); при удержании
   значение **не продлевается**;
5. выполняется routine выбранного манёвра (`:547-551`).

Если `TargetPathClear = false` (`ab_ShipAI.pas:553-558`):

```text
CombatManeuver = amUnselected
ManeuverUntilTick = 0
FollowRoute
```

Если все score `<= 0`, routine не вызывается: остаются прежние
`Thrust/TurnInput`, затем всё равно вызывается `AvoidImmediateObstacle`
(`ab_ShipAI.pas:631`).

С удержанием и `++tick_`: выбор на тике `t` ставит `until = t + 100`; условие
`tick > until` срабатывает на `t + 101`. Эффект выбранного манёвра применяется
со следующего тика (нативная задержка), то есть 100 тиков управления
`t+1 .. t+100`.

### 3.2 Входные scores (условия выбора)

`RandomRange(a,b)` включителен и использует per-object LCG `RandomState`
(`ab_Object.pas:378-391`; инициализация — `AdvanceRandomSeed` от seed боя,
`ab_Object.pas:92-93`, `aMyFunction.pas:190-197`).

| Score | Точная формула | Диапазон | Источник |
|---|---|---|---|
| `ScoreApproach` | `1 + RandomRange(-1,1)` | `0..2` | `ab_ShipAI.pas:780-785` |
| `ScoreCloseEvasion` | `0`; если `Distance<200 && \|Δ\|<40` → `2`; иначе если `\|Δ\|>90` → `-1` | `-1,0,2` | `ab_ShipAI.pas:798-808` |
| `ScoreFlanking` | `RandomRange(0,2)`; если `\|revΔ\|<30 && Distance<500`: `+1`, `+1` если `\|Δ\|>\|revΔ\|`, `+1` если игрок и `Health<round(Max*0.4)`, `+1` если `IncomingThreat`, `+RandomRange(-1,1)`; затем `-1` если `Distance>500`; `-2` если `Health>Max*0.7` | зависит | `ab_ShipAI.pas:822-836` |
| `ScoreReverseTurn` | `0`; если `\|Δ\|>120` и хотя бы один из `Levels[3],[4],[5] == 0`: `+3`, `+1` игроку при низком HP, `+RandomRange(-2,2)`; иначе `-1` | `-1` или `1..6` | `ab_ShipAI.pas:848-860` |
| `ScoreReverseFollowing` | `0`; если `\|Δ\|<20 && \|revΔ\|<30 && Levels[4]<=1 && target.thrust<0`: `+2`, `+2` если `MaxRange*0.7 < Distance`, `+RandomRange(-1,1)`; иначе `-1` | `-1` или `1..5` | `ab_ShipAI.pas:870-882` |

`Δ = TargetBearing.BearingDeltaDegrees`; `revΔ =
ReverseTargetBearing.BearingDeltaDegrees` (пеленг от цели на себя,
`ab_ShipAI.pas:422-423`). Тонкости, которые нельзя «упростить»:

- `ScoreApproach` может быть `0`; при `BestScore = 0` и строгом `>` approach
  тогда не выбирается (M8);
- `ScoreReverseTurn` требует **нулевой** уровень (далеко), а не близкий;
- `ScoreReverseFollowing` требует `target.thrust < 0` (цель уже даёт задний ход)
  и `Levels[4] <= 1` (сзади не ближе `Middle`);
- в ветке `ScoreReverseFollowing` натив не обновляет `BestScore` (`:542-545`
  против `:517` и др.); это не влияет на результат, потому что манёвр последний,
  но для точности стоит сохранить.

### 3.3 Как манёвры задают `thrust`/`turn_input`

`SetTurnInput(v)` только пишет `TurnInput` (`ab_Ship.pas:355-358`);
`StartThrust = 2.5`, `StopThrust = 0`, `StartReverseThrust = -1.8`
(`ab_Ship.pas:362-380`). Кламп поворота — позже в `UpdateState`
(`ab_Ship.pas:590-596`, порт `world.cpp:17-28`); тяга применяется в `advance`
(`world.cpp:30-37`).

| Манёвр | `turn_input` | Тяга | Источник |
|---|---|---|---|
| `kApproach` | `Δ` | если `MinRange*0.8 < Distance`: `t = remap(\|Δ\|,0,180,2.5,0)`, `thrust = remap(Distance,100,1000,0.5,1) * t`; иначе `-1.8` | `ab_ShipAI.pas:765-777` |
| `kCloseEvasion` | `\|revΔ\|<20 ? -Δ : Δ` | `-1.8` | `ab_ShipAI.pas:788-795` |
| `kFlank` | `Δ>0 ? Δ-65 : Δ+65` | `remap(Distance,100,1000,0.5,1) * 2.5` | `ab_ShipAI.pas:811-819` |
| `kReverseTurn` | `Δ` | `-1.8` | `ab_ShipAI.pas:839-845` |
| `kFollowReverse` | **не трогает** `turn_input` | `-1.8` | `ab_ShipAI.pas:863-867` |

`kFollowReverse` сохраняет поворот, выставленный ранее
`FollowDirectDestination` (`ab_ShipAI.pas:678-685`), потому что
`MatchReversingTarget` вызывает только `StartReverseThrust`. В порте это значит:
`apply_maneuver` для follow-reverse не пишет `ship.turn_input`.

Диапазоны тяги: approach — `[0, 2.5]` (ноль при `|Δ| -> 180`), reverse — ровно
`-1.8`, flank — `[1.25, 2.5]` для `Distance` в `[100,1000]` (вне диапазона
`remap_clamped` зажимает к `0.5/1.0`).

### 3.4 Зависимость от дальности оружия

`MinimumWeaponRange` — минимум `Weapons[i].Range`, `MaximumWeaponRange` —
максимум; без оружия первое `1e20`, второе `0` (`ab_Ship.pas:542-561`).
В порте `Weapon` (`world.hpp:19-27`) поля `range` нет, поэтому до включения
`ScoreApproach`/`ScoreFlanking`/`ScoreReverseFollowing` нужен один из вариантов:

- добавить `double range` в `Weapon` и заполнять при спавне; либо
- ввести `weapon_min_range(ship)`/`weapon_max_range(ship)`, считающие
  `projectile_speed * lifetime_ticks` (для спавна A9a 12 * 30 = 360).

Рекомендуется helper, чтобы не трогать сериализацию `Weapon`; порог approach
тогда `0.8 * 360 = 288`, reverse-following — `0.7 * 360 = 252` (см. §6,
вопрос 5).

### 3.5 `IncomingThreat`

Считается **только для игрока** (`ab_ShipAI.pas:483-497`): для каждого врага,
кроме текущей цели, `|Δ| < 5` и `Distance < 400` → `true`. У ИИ-врагов флаг
остаётся `false`; иначе `ScoreFlanking` станет неверным. В порте —
`ai.incoming_threat` выставляется только при `ship.is_player` (или autopilot,
если он появится).

### 3.6 RNG scores

Per-object LCG (`ab_Object.pas:381-388`):

```text
RandomState = 16807 * (RandomState mod 127773) - 2836 * (RandomState div 127773)
Result = |Integer(RandomState) - 1|
Result = a + Result mod (b - a + 1)        // при a <= b
```

`RandomState` инициализируется `AdvanceRandomSeed(seed)` каждый раз, когда
создаётся боевой объект (`ab_Object.pas:92-93`). Для детерминизма A9b4b
рекомендуется воспроизвести именно этот LCG в `ShipAi::random_state`
(`std::uint32_t`), а не `World::rng_state_` (`world.hpp:113`). Побитовое
совпадение с нативом возможно только при той же начальной seed-цепочке
(§6, вопрос 3).

## 4. Предлагаемые C++ поля/функции и порядок `step`

### 4.1 `ai.hpp` / `ai.cpp`

```cpp
// include/srhd/game/arcade/ai.hpp
#include "srhd/game/arcade/map.hpp"
#include "srhd/game/arcade/sph.hpp"

#include <array>
#include <cstdint>

namespace srhd::game::arcade {

class World;  // forward; ai.cpp включает world.hpp

enum class CombatManeuver : int {
  kUnselected = -1, kApproach = 0, kCloseEvasion = 1,
  kFlank = 2, kReverseTurn = 3, kFollowReverse = 4,
};

struct ShipAi {
  int target = -1;

  // Цель/обратный пеленг, считаются в ai_think после движения.
  double target_bearing_delta = 0.0;
  double target_distance = 0.0;
  double reverse_target_bearing_delta = 0.0;
  double reverse_target_distance = 0.0;
  bool target_path_clear = false;

  // Навигация (A9b4a-поля; нужны FollowRoute при сбросе манёвра).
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

  // Сенсоры (A9b4b).
  std::array<double, 8> obstacle_distances{};
  std::array<int, 8> obstacle_levels{};
  int next_obstacle_scan_tick = 0;
  double outer_avoidance_distance = 30.0;
  double middle_avoidance_distance = 30.0;
  double inner_avoidance_distance = 30.0;

  std::uint32_t random_state = 1;  // per-ship LCG, ab_Object.pas:381-388
};

} // namespace srhd::game::arcade
```

Функции `ai.cpp` (стиль snake_case, headless, без аллокаций в горячем цикле):

```cpp
void update_ai_nav(const World&, Ship&, ShipAi&);            // CurrentZone до движения
void update_obstacle_sensors(const World&, Ship&, ShipAi&);  // после движения, раз в 4
void avoid_immediate_obstacle(const Ship&, ShipAi&);
void follow_route(const World&, Ship&, ShipAi&);
bool is_blocked(const World&, const Ship&, int route_zone);
void ai_think(const World&, Ship&, ShipAi&);                 // DecideActions
int score_approach(const Ship&, const ShipAi&);
int score_close_evasion(const Ship&, const ShipAi&);
int score_flanking(const Ship&, const ShipAi&);
int score_reverse_turn(const Ship&, const ShipAi&);
int score_reverse_following(const Ship&, const ShipAi&);
void apply_maneuver(const World&, Ship&, ShipAi&);           // dispatch routine
int random_range(ShipAi&, int a, int b);                     // per-ship LCG
double weapon_min_range(const Ship&);                        // 1e20 без оружия
double weapon_max_range(const Ship&);                        // 0 без оружия
```

Небольшие свободные функции (`score_*`, `apply_maneuver`, `random_range`)
упрощают unit-тесты без спавна `World`; `World`-обёртки тонкие.

### 4.2 `World`: граф, `ai_`, `set_map`

Текущий `World` не хранит связи зон (`world.hpp:77` принимает только зоны), а
`ZoneGraph` строится в слайсе снаружи
(`srhd_vita_slice.cpp:2642-2650`). Для `FollowRoute`/`TargetPathClear` граф
нужен внутри мира:

```cpp
// world.hpp
void set_map(const ArcadeMap& map);          // зоны + связи + stop-линии + граф
void set_zones(std::vector<ArcadeZone> zones); // оставить для A9a-тестов: связи = {}
const ZoneGraph& zone_graph() const noexcept;
void ensure_ai();

private:
void update_ai_nav(Ship&, ShipAi&);
void update_obstacle_sensors(Ship&, ShipAi&);
void ai_think(Ship&, ShipAi&);

std::vector<ArcadeZoneLink> zone_links_raw_;
ZoneGraph zone_graph_;
std::vector<ShipAi> ai_;
```

- `set_map` копирует `zones`, `zone_links`, `points`, `lines` и вызывает
  `zone_graph_.build(zones, zone_links, config_.sphere_radius)`
  (сигнатура `nav.hpp:13-14`).
- `set_zones` сохраняет текущее поведение, но очищает связи и перестраивает
  пустой граф, чтобы A9a-тесты и текущий слайс не ломались.
- `ensure_ai()` в начале `step` добивает `ai_.resize(ships_.size())` (корабли не
  удаляются, только `alive=false`, индексы стабильны; тесты добавляют через
  `ships().push_back`, `world.hpp:75`).
- Опционально `ai_think` получает `ZoneGraph` через `World`-метод `route_next`
  (обёртка над `ZoneGraph::next_hop`).

### 4.3 `collision.hpp` / `collision.cpp`

Добавить `get_stop_line_distances` и `stop_line_blocked` (§1.4). `World` берёт
`stop_points_`/`stop_lines_` (`world.hpp:110-111`), `config_.sphere_radius`
(`world.hpp:11`). `set_stop_map` не меняется.

### 4.4 Порядок `step`

Сейчас (`world.cpp:448-462`):

```text
++tick
update_ai()          // решение ДО движения, применяется в этом же тике
update_state()       // все корабли
advance()            // все корабли
advance_projectiles()
resolve_projectile_hits() + repel_overlaps()  // чётные тики
```

Предлагаемый порядок A9b4b:

```text
++tick
ensure_ai()
for ship: update_ai_nav(ship, ai)           // CurrentZone по состоянию до движения
for ship: update_state(ship)                // поворот + scales
for ship: advance(ship)                     // движение
for ship: update_obstacle_sensors(ship, ai) // раз в 4 тика, после движения
for ship: if ai_enabled && alive: ai_think(ship, ai)  // решение на след. тик
advance_projectiles()
if (tick & 1) == 0: resolve_projectile_hits(); repel_overlaps()
```

Отклонение от натива: `ai_think` вызывается после движения **всех** кораблей, а
не внутри списка после каждого (натив в цикле `ab_MainForm.pas:2777-2789`
вызывает `Obj.Advance`, а `DecideActions` сидит внутри `TabShipAI.Advance`,
`ab_ShipAI.pas:392-436`). Это детерминированнее,
но поздно стоящие корабли видят уже перемещённых ранних. Задержка 1 тик
сохраняется; отклонение фиксируется тестом F4/I1. Старый `update_ai` удаляется;
выбор цели (ближайший враг) и firing-гейт `|Δ|<5` переезжают в `ai_think` после
`avoid_immediate_obstacle` (натив `ab_ShipAI.pas:632-655`), чтобы поведение A9a
«ИИ стреляет» осталось валидным.

### 4.5 Файлы и CMake

| Файл | Содержимое |
|---|---|
| `include/srhd/game/arcade/ai.hpp` + `src/game/arcade/ai.cpp` | `ShipAi`, `CombatManeuver`, сенсоры, scores, манёвры, `follow_route`, `avoid_immediate_obstacle` |
| `include/srhd/game/arcade/collision.hpp` + `src/game/arcade/collision.cpp` | `get_stop_line_distances`, `stop_line_blocked` |
| `include/srhd/game/arcade/world.hpp` + `src/game/arcade/world.cpp` | `set_map`, `zone_graph_`, `ai_`, `ensure_ai`, новый `step`, удаление `update_ai` |
| `tests/game/arcade/ai_sensor_tests.cpp` | S/A-тесты |
| `tests/game/arcade/ai_maneuver_tests.cpp` | M-тесты |
| `tests/game/arcade/ai_integration_tests.cpp` | I-тесты (на грани с A9b4a) |
| `CMakeLists.txt` | `src/game/arcade/ai.cpp` в `srhd_game_arcade` (`:252-260`), 3 таргета по образцу (`:434-462`) |

## 5. Детерминированные тесты и приёмка

Все тесты — host, без Vita; `WorldConfig::low_speed_drag =
high_speed_drag = 0`, чтобы скорость не «плыла». Тестовая обвязка — как в
`ai_tests.cpp:1-14` (`check`, `check_near`, счётчик `failures`).

### 5.1 S — сенсоры, уровни, темп

- **S1** линия впереди: корабль в `lon=0, polar=90, bearing=0` (север); отрезок
  на `polar = 90 - θ` симметрично по долготе. `forward ≈ θ * πR/180`,
  `backward = 1e20`; без коллизионных линий — оба `1e20`.
- **S2** направления: линия под `bearing+45` даёт `[1]` (не `[7]`), под
  `bearing+135` — `[3]`, сзади-слева — `[5]`. Проверить, что `[7]` — передний
  левый (`bearing-45`).
- **S3** границы: напрямую выставить `d` в `Outer`, `Middle`, `Inner`
  (`turn_speed=2.5, max_speed=7`) и проверить `0/1/2/3`; `d == Outer → 1`,
  `d == Middle → 2`, `d == 60 → 3`, `d = 60+ε → 2`.
- **S4** темп: после спавна `step` 9 раз; сканы на тиках 1, 5, 9; уровни не
  меняются на `+1..+3` и пересчитываются на `+4`.
- **S5** `avoid_immediate_obstacle`: `thrust <= 0` — без изменений;
  `Levels[1] < Levels[7] → turn_input = +100`; `Levels[7] < Levels[1] → -100`;
  равенство — без изменений; срабатывает при `Levels[0]`, `Levels[1]` или
  `Levels[7] >= 3`.
- **S6** `TurnSpeed = 0 → Outer = Middle = Inner = 30` (все три).

### 5.2 A — обход перезаписывает поворот, но не тягу

- **A1** манёвр выставил `turn_input = 30`, `thrust = 2.0`; сенсоры дали
  `Levels[0] = 3`, `Levels[1] = 2`, `Levels[7] = 1` → после `ai_think`
  `turn_input = -100` (влево свободнее), `thrust` остался `2.0`.
- **A2** `thrust = -1.8` → `avoid` ничего не меняет.
- **A3** равенство `Levels[1] == Levels[7]` → `turn_input` от манёвра сохранён.
- **A4** кламп: `turn_input = +100` при `turn_speed = 2.5`, `scale = 1` →
  после `update_state` `bearing` изменился ровно на `2.5°`.

### 5.3 M — пять манёвров

Для score-тестов фиксировать `ShipAi::random_state` и считать ожидание
локальной копией LCG из §3.6 (или задавать такие `a=b`, где результат
однозначен: `RandomRange(0,0)=0`).

- **M1 Approach / score.** `ScoreApproach ∈ {0,1,2}`; при фиксированном seed —
  точное `1 + RandomRange(-1,1)`.
- **M2 Approach / управление.** `Δ=30°`, `Distance=1000`, `MinRange=360`
  (`0.8*360=288 < 1000`): `turn_input = 30`,
  `thrust = 1.0 * remap(30,0,180,2.5,0) = 2.5 - 2.5*30/180 ≈ 2.0833`.
  `Distance=100 < 288`: `thrust = -1.8`, `turn_input` остаётся `30`.
- **M3 CloseEvasion / score.** `Distance<200 && |Δ|<40 → 2`; `|Δ|>90 → -1`;
  иначе `0`.
- **M4 CloseEvasion / управление.** `|revΔ|=10 < 20` → `turn_input = -Δ`;
  `|revΔ|=30` → `turn_input = Δ`; в обоих случаях `thrust = -1.8`.
- **M5 Flank / score + управление.** `Δ=+80` → `turn_input = 15`;
  `Distance=300` → `thrust = remap(300,100,1000,0.5,1)*2.5 ≈ 1.5278`.
  `Δ=-80` → `turn_input = -15`.
- **M6 ReverseTurn.** `|Δ|>120` и `Levels[3] = 0` → `turn_input = Δ`,
  `thrust = -1.8`; score `3 + bonus + RandomRange(-2,2)`. Без нулевого
  `[3]/[4]/[5]` score `= -1`, и удерживаемый reverse снимается.
- **M7 ReverseFollowing.** `|Δ|<20`, `|revΔ|<30`, `Levels[4]<=1`,
  `target.thrust<0` → `turn_input` **не меняется** (заданный sentinel остаётся),
  `thrust = -1.8`; при `Distance > MaxRange*0.7` score `+2`.
- **M8 Выбор и ноль.** Все scores `<= 0` → манёвр остаётся
  `kUnselected`, routine не вызвана, прежние `thrust/turn_input` сохранены;
  `ScoreApproach = 0` при `BestScore = 0` не выбирается.
- **M9 Порядок при равенстве.** Искусственно равные scores → выигрывает
  `kApproach` (порядок вызовов `:509-545`, строгое `>`).
- **M10 Удержание.** Выбор на тике `t` → `until = t+100`; на тиках
  `t+1..t+100` манёвр держится и не продлевается; на `t+101` сбрасывается
  (`tick > until`). Для `kFollowReverse` — `t+500`.
- **M11 Сброс по score.** Удерживаемый `kCloseEvasion` при `|Δ|>90` получает
  score `-1` и снимается в том же тике; затем идёт обычный выбор.
- **M12 `TargetPathClear = false`.** Цель за линией → `follow_route`,
  `maneuver = kUnselected`, `until = 0`; цель до линии → манёвр доступен.
- **M13 RNG-детерминизм.** Один `random_state` → одна последовательность
  `Score*`-выборов; сверить с эталонными значениями `RandomRange`.

### 5.4 I — интеграция и replay

- **I1** 1000 тиков фиксированного боя: тот же seed → тот же хеш
  `(tick, lon, polar, bearing, health, maneuver, until)` для всех кораблей.
- **I2** ИИ проходит 2–3 зоны по next-hop без пересечения stop-линий; при
  застревании `avoid_immediate_obstacle` меняет только поворот.
- **I3** 10 000 тиков без NaN/Inf.
- **I4** 100 кораблей / 10 000 тиков: нет аллокаций в горячем цикле, кроме
  спавна; `zone_graph_.build` не вызывается на тике.
- **I5** задержка 1 тик: после `spawn` первый `step` не меняет скорость от
  нового решения; эффект — со следующего тика.

### 5.5 Приёмочные логи и команды

Добавить в `srhd_vita_slice.cpp` рядом с `arcade nav`
(`srhd_vita_slice.cpp:2650`), после 100 шагов `loop_world`:

```text
arcade ai sensors: tick <n> fwd <int> right <int> left <int> levels <a,b,c,d,e,f,g,h>
arcade ai avoid: thrust <int> levels <a,b,c,d,e,f,g,h> turn <int>
arcade ai score: approach <n> close <n> flank <n> reverse <n> follow <n>
arcade ai maneuver: <approach|close|flank|reverse|follow_reverse> until <tick>
arcade ai threat: incoming <0|1> target <i>
```

Это согласуется с логами из `docs/a9b-navigation-maneuvers-design.md:642-699`.
Приёмочные команды:

```sh
cmake -S port/cpp -B /tmp/srhd-a9b4b-build
cmake --build /tmp/srhd-a9b4b-build
ctest --test-dir /tmp/srhd-a9b4b-build -R arcade --output-on-failure
```

Плюс прогон с ASan/UBSan и сборка `-Wall -Wextra -Wpedantic` без предупреждений.
Ожидаемый счёт: текущие 59/59 (release и ASan) + новые `arcade_ai_sensor_tests`,
`arcade_ai_maneuver_tests`, `arcade_ai_integration_tests`.

## 6. Открытые вопросы

1. **`get_stop_line_distances`.** Достаточно ли сферической аппроксимации
   `R*sin(θ)*sin/cos(β)` + `asin` (рекомендуется, совпадает с формулой натива)
   или нужен точный look-at кадр на `SphereCameraDistance`? Какой допуск
   считать приёмочным на `2Stars` и у полюсов?
2. **«256/60».** В `source/arcade` таких констант нет: `Inner = 60`, `Outer` и
   `Middle` динамические. Подтвердить, что «256/60» — не требование фиксированных
   порогов; если да, вводить ли `WorldConfig::fixed_avoidance_thresholds`?
3. **Фаза скана.** При `NextObstacleScanTick = 0` и `++tick_` сканы идут на
   1, 5, 9, … Зафиксировать эту фазу (`tick % 4 == 1`) или `tick % 4 == 0`?
   Golden-replay зависит от абсолютной фазы, не только от интервала.
4. **RNG.** Per-ship LCG (`ab_Object.pas:378-391`, рекомендуемый для parity) или
   `World::rng_state_` для простоты? Если LCG — как выводить начальный seed
   каждого корабля (`AdvanceRandomSeed`, `aMyFunction.pas:190-197`)?
5. **Дальность оружия.** Добавить `Weapon::range` или helper
   `projectile_speed * lifetime_ticks`? От этого зависят `ScoreApproach`,
   `ScoreFlanking`, `ScoreReverseFollowing`.
6. **`IncomingThreat` для ИИ.** Оставить `false`, как в нативе (флаг только для
   игрока), или считать всем? Второе меняет `ScoreFlanking`.
7. **Округление HP.** Натив сравнивает целый `Health` с
   `Round(MaxHealth*0.4)` (и с `MaxHealth*0.7`), в порте `health/max_health` —
   `double`. Округлять через `std::round` при сравнении или хранить HP целым?
8. **Момент `ai_think`.** После всех `advance` (план) или внутри списка после
   каждого корабля (ближе к нативу)? От этого зависит, видят ли поздние корабли
   позиции ранних; задержка 1 тик сохраняется в обоих вариантах.
9. **Удержание и `++tick_`.** Считать `until` от `tick_` (выбор на `t`, сброс на
   `t+101`) или от следующего тика? Зафиксировать до golden-тестов.
10. **Сброс при потере цели/нулевом score.** Натив сохраняет прежние
    `Thrust/TurnInput`, если все scores `<= 0` или цель потеряна. Подтвердить,
    что порт тоже не обнуляет тягу/поворот (иначе корабль «зависнет»).
