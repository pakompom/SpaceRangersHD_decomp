# A9b — аркада: отложенные расширения после A9a

Планировочный документ, не срез: `port/cpp` и другие документы не менялись,
коммитов нет. Новый файл — только этот. A9b продолжает аркадную линию A1–A9a
и перечисляет то, что явно вынесено за границу A9a
(`docs/a9a-arcade-loop-slice-plan.md` §7–§8). Предусловие — A9a слит:
`World::spawn_player/populate_ai/step(InputState)`, `ShipAi`, цель/победа/
поражение, follow-камера, маркеры и HUD уже есть.

Исследование — по `SRHDW-release-2025-10-13/source/arcade`:
`ab_MainForm.pas`, `ab_ShipAI.pas`, `ab_Ship.pas`, `ab_Zone.pas`,
`ab_StopLine.pas`, `ab_Item.pas`, `ab_Hit.pas`, `abWall.pas`, `ab_W.pas`,
`ab_W01.pas`, `ab_W02.pas`, `ab_W05.pas`, `ab_Space.pas`, `ab_Global.pas`,
`Globals.pas`; порт —
`port/cpp/include/srhd/game/arcade/{world,map,sph,collision}.hpp`,
`port/cpp/src/game/arcade/{world,sph,collision,map}.cpp`,
`port/cpp/tools/srhd_vita_slice.cpp`,
`port/cpp/tests/game/arcade/*_tests.cpp`, `port/cpp/CMakeLists.txt`.

Обозначения: `ab_ShipAI.pas:471` — строка Pascal из release-дерева;
`world.cpp:30` — строка порта. Углы — градусы; долгота `[0,360)`, полярный
`0..180`; курс (`bearing`) — по часовой стрелке от «вверх». Расстояния — arc
units на сфере радиуса `SphereRadius` (`ab_Global.pas:95`, по умолчанию 1000;
`2Stars.map` — 1000), один тик — 20 мс (`ab_MainForm.pas:590`).

> Терминологическая оговорка та же, что в A5/A6/A9a: буквы A5–A9 заняты и в
> `docs/agent-execution-plan.md`. Ниже A9b* — подфазы аркадной линии, не
> пакетные очереди.

## 0. Цель и границы A9b

A9a даёт играбельный минимум: спавн, «приблизиться/стрелять W03», обход
порога 60, exit-latch, snap-камера и маркеры. A9b закрывает разрыв с нативом
в шести областях:

1. **камера** — плавное слежение `CameraFollowStep=14`, переход дистанции
   камеры `D=21000→2300` (карта) и `2300→21000` (карта/бой), бюджет
   перепроекции карты каждый тик;
2. **навигация ИИ** — маршруты по зонам (next-hop по связям), `IsBlocked`,
   `TargetPathClear`, 8 обстакл-сенсоров с уровнями 0..3 и гистерезисом;
3. **манёвры ИИ** — все пять `amApproach/amCloseEvasion/amFlank/
   amReverseTurn/amFollowReverse` и их `Score*`;
4. **оружие** — самонаведение/фазы W01/W02/W05, веера/кластеры W04/W11–W14,
   боезапас/перезарядка бонусами, щит, дружественный огонь, `Disrupt`;
5. **столкновения** — стены/барьеры `Kind=5/6..8`, `repel_overlaps`,
   краевые случаи stop-линий и маркеров (offscreen, горизонт, невидимость);
6. **переходы/награды/кампания** — реальный `Kind=2..4` → переход/выход,
   `PopulateObjects` по `Danger`, награды предметами, кампанийные статы,
   спрайты `GAI`, звуки, палитры.

Ядро остаётся headless: `srhd_game_arcade` не зависит от `srhd::ui`,
`srhd::render`, GOG/GAI. Слайс — единственное место, где живут текстуры, звук
и проекция. Порядок подфаз выбран по зависимостям: камера → навигация →
манёвры → оружие → урон/бонусы → стены/маркеры → переходы/награды/ассеты.

## 1. Камера: сглаживание, переходы дистанции, стоимость перепроекции

### 1.1 Нативные константы и код

| Параметр | Значение | Источник |
|---|---|---|
| `SphereRadius` | 1000 | `ab_Global.pas:95` |
| `SphereCameraDistance` | 2300 в бою (`R+1300`) | `ab_Global.pas:96`, `ab_MainForm.pas:2408-2409` |
| `SphereNearCameraOffset` | 1300 | `ab_Global.pas:97` |
| `SphereFarCameraOffset` | 20000 | `ab_Global.pas:98` |
| `SphereFieldOfView` | 88° | `ab_Global.pas:99` |
| `CameraFollowStep` | 14 units/tick | `ab_Global.pas:100` |
| `CameraLookAheadDistance` | 0 | `ab_Global.pas:101` |
| near/far | `D-R-100`, `D+R+100` | `ab_Global.pas:318-319` |
| snap после `EnterCurrentSpace` | `view=player`, `bearing=0`, `D=R+20000` | `ab_MainForm.pas:2414-2417` |
| переход в бой (D↓) | шаг `Max(10,(D-(R+1300))/20)`, ускорение/замедление ±50/−10 | `ab_MainForm.pas:2701-2709` |
| переход в карту (D↑) | шаг до 1000, ±20/−5 | `ab_MainForm.pas:2715-2723` |
| follow | шаг по большой окружности не больше 14 | `ab_MainForm.pas:2818-2826` |
| Keller-кадр | шаг не больше 28, `bearing:=0` | `ab_MainForm.pas:2836-2842` |

Нативное слежение (`ab_MainForm.pas:2818-2826`) — не линейный lerp углов, а
движение **по сфере** вдоль пеленга к игроку:

```text
state = player.state
state = advance_along_bearing(state, state.bearing, CameraLookAheadDistance=0)
bearing = bearing_to(view_state, state)          // из view в player
if bearing.distance > CameraFollowStep:          // кламп дуги
    bearing.distance = CameraFollowStep
bearing_deg = wrap(view_state.bearing + bearing.delta)
view_state = advance_along_bearing(view_state, bearing_deg, bearing.distance)
```

То есть камера «догоняет» игрока не более чем на 14 units за тик; на 60 fps
при 3 фиксированных шагах это до 42 units/кадр. `view_state.bearing` меняется
только ручным поворотом (`±0.3°/tick`, `ab_MainForm.pas:2768-2778`) и в follow
не следует за курсом игрока — курс игрока задаёт только пеленг догона.

### 1.2 Решение A9b1

- Ввести `ArcadeCamera`/`CameraState` в слайсе (anonymous namespace рядом с
  текущим `project`, `srhd_vita_slice.cpp:2413-2434`), не в ядре.
- На каждом тике `World::step` вызывать `camera_follow(view, player_state)`:
  `advance_along_bearing`/`bearing_to` берутся из `sph.hpp:11-32`, не
  дублируются.
- `CameraLookAheadDistance=0` в A9b; поле оставить, чтобы Keller/скрипты
  позже включили look-ahead без смены формулы.
- Переходы `D`: отдельное поле `camera_distance` и `transition_speed`,
  повторяющее шаги `ab_MainForm.pas:2701-2723`. `Kind=2..4` сначала запускает
  `D↑` (если это карта) или `BeginBattleExit` (если `soJumpHole`/активный
  arcade-request), затем `D↓` в новом пространстве.
- Follow включается флагом `camera_follow` (по умолчанию true в бою);
  canonical `(0,90,0)` остаётся debug/fallback, как в A9a §5.2.

### 1.3 Стоимость перепроекции и бюджет

`2Stars.map`: **13 097 точек**, **4 844 линии**, **10 441 полигон**, 118 зон,
80 связей (`docs/a1-arcade-map-status.md:9`, `docs/a2-arcade-zones-polygons-status.md:15`,
`docs/vita-test-kit.md:229-231`). Сейчас слайс проецирует всё **один раз** при
загрузке в `screen_bases[2]` (`srhd_vita_slice.cpp:2403,2469-2510`); лог
`arcade render: lines 2705 polys 5843` — только фронтальная полусфера
(`docs/a4-arcade-perspective-status.md:9`).

Если камера едет, `project`/`draw_line` должны вызываться каждый тик:
`O(points + lines + polys)` c Bresenham (`srhd_vita_slice.cpp:2435-2457`).
`project` — дешёвый (несколько `sin/cos` + `lround`), дороже растеризация
линий/полигонов. Меры A9b1:

1. **Статический кэш** — проекция точки зависит только от `(lon,polar)` и
   камеры; при неподвижной камере переиспользовать `arcade_ui_base`
   (копия `screen_bases[2]`, A9a §5.6), перерисовывать только при сдвиге
   `view`/`camera_distance` больше порога (например, `0.05°`/`0.5 unit`).
2. **Куллинг до растеризации** — сначала `project` всех вершин, затем
   рисовать только линии, у которых обе вершины прошли `front && zv`-тест
   (как сейчас `srhd_vita_slice.cpp:2495-2507`). Полигоны — контуры; заливка
   и `.opt`-куллинг по-прежнему вне A9b (A4 §6.4).
3. **Разделение слоёв** — карта в `ui_texture`, маркеры/HUD отдельными
   текстурами (`srhd_vita_slice.cpp:2698-2711`), чтобы перепроекция карты не
   трогала HUD.
4. **Профиль** — замер `arcade reproject: points <n> lines <n> polys <n>
   us <n>` на Vita3K; бюджет — укладываться в 60 fps при 3 шагах/кадр. Если
   не укладывается: прореживание полигонов (`material`/размер), кэш по
   «камера неподвижна», понижение частоты перепроекции карты до каждого
   2-го тика при движении.

Слайс должен перестать вызывать `world.step()` только 10 раз на загрузке
(`srhd_vita_slice.cpp:2543-2546`) и шагать в цикле кадров по A9a §5.5.

## 2. Навигация ИИ: маршруты по зонам и уровни обхода

### 2.1 Маршруты по зонам (не A*, а next-hop)

Натив не запускает A* на тик. Это предвычисленный **next-hop** по графу
связей зон, алгоритмом Дейкстры/релаксации (`ab_Zone.pas:586-779`):

- `ab_Zone_FindRoute(Source, Target)` сбрасывает `RouteDistance`, ставит
  `Target.RouteDistance=0`, рекурсивно распространяет расстояния по
  двунаправленным связям (`PropagateZoneDistances`, `ab_Zone.pas:592-626`),
  затем выбирает соседа `Source` с минимальным `RouteDistance`
  (`ab_Zone.pas:633-655`).
- `ab_Zone_BuildRoutes`/`BuildAllRoutes` строят таблицу `Zone.Routes[target]`
  один раз при загрузке для всех зон `Kind<5` (`ab_Zone.pas:657-691`).
- `ab_Zone_GetRoute(Source, Target)` — `Source.Routes[Target.RouteIndex]`,
  `nil` при `Target.Kind>=5` (`ab_Zone.pas:694-700`).
- `ab_Zone_IsHeadingInside` — летит ли курс внутрь зоны; возвращает
  `BearingDelta` и `AngularRadius=asin(R_zone/Distance)` (`ab_Zone.pas:702-720`).
- `ab_Zone_FindReachableRouteZone` — ближайшая `Kind<5` зона, до которой нет
  stop-линии (`ab_Zone.pas:722-750`).
- `ab_Zone_RandomRoute(Source, Steps)` — случайный маршрут на 2/3–4 шага для
  avoidance/retreat, ≤5 попыток на шаг (`ab_Zone.pas:752-779`).

В порте уже есть `ArcadeZoneLink` (`map.hpp:41-45`) и парсер связей
(`map.cpp:143-160`), но нет рантайм-зоны `Kind`, `Routes`, `RouteIndex`.
A9b2 добавляет:

```cpp
struct ZoneRuntime {
  int kind = 0;
  double radius_units = 0;      // pi*R*radius_degrees/180
  int route_index = -1;
  double route_distance = 1e20;
  std::vector<int> next_hop;    // индекс в zones_ или -1
};

// Один раз после set_map:
void World::build_zone_routes();               // BuildAllRoutes
int World::route_next(int source, int target) const noexcept;  // GetRoute
bool World::heading_inside(const SphericalState&, int zone,
                           double& delta, double& angular_radius) const;
int World::random_route(int source, int steps); // RandomRoute, RNG мира
```

`next_hop[target]` — это результат `ab_Zone_FindRoute`, поэтому на тик
остаётся только `route_next(current_zone, target_zone)` — O(1). A9b2 не
делает динамический A*: граф меняется только при смерти барьера
(`abWall.pas:128-136`), тогда таблицу достаточно перестроить один раз
(`build_zone_routes`), а не каждый тик.

### 2.2 Восемь сенсоров и уровни обхода

`TabShip.UpdateObstacleSensors` (`ab_Ship.pas:778-798`) раз в **4 тика**
(`NextObstacleScanTick := tick+4`, строки `783-785`) пускает лучи по
`bearing + {0,45,90,135}` вперёд и назад:

```text
GetDistances(bearing)     -> ObstacleDistances[0], [4]  // вперёд/назад
GetDistances(bearing+45)  -> [1], [5]
GetDistances(bearing+90)  -> [2], [6]
GetDistances(bearing+135) -> [3], [7]   // [3] = −45° вперёд, [7] = −135°=+45 назад
```

Пороги из `UpdateAvoidanceDistances` (`ab_Ship.pas:762-776`):

```text
Inner  = 60
Middle = 180/(TurnSpeed*TurnSpeedScale) * (5*MaxSpeed/4) / Pi * 2
Outer  = 180/(TurnSpeed*TurnSpeedScale) * (5*MaxSpeed)   / Pi * 2
level[i] = 0 если dist > Outer; 1 если > Middle; 2 если > Inner; иначе 3
```

`AvoidImmediateObstacle` (`ab_ShipAI.pas:690-698`) смотрит только `[0],[1],[7]`
(вперёд/вправо/влево): при `Thrust>0` и любом `>=3` поворачивает `+100`, если
`level[1] < level[7]`, иначе `-100`, если `level[7] < level[1]`; при равенстве
поворот не меняется.

A9a уже реализует непрерывные `clear_forward/right/left` и гистерезис
60/80 (A9a §3.4). A9b2 заменяет его на нативную модель:

- хранить `ObstacleDistances[8]`, `ObstacleLevels[8]`,
  `NextObstacleScanTick` в `Ship`;
- считать `Outer/Middle/Inner` один раз на скан (зависят от `TurnSpeed`,
  `MaxSpeed`, `TurnSpeedScale`) — как `ab_Ship.pas:762-776`;
- обновлять сенсоры раз в 4 тика, а не каждый тик (отклонение A9a убирается);
- `FollowRoute`/`TargetPathClear`/`IsBlocked` использовать `stop_line` лучи
  (`ab_StopLine.pas:520-604`).

### 2.3 `FollowRoute` и `TargetPathClear`

Порядок `DecideActions` (`ab_ShipAI.pas:471-658`): сначала `ClearRoute`,
`SetRoute(target.CurrentZone)`, `FollowDirectDestination`; если
`TargetPathClear` — выбирается боевой манёвр (§3), иначе `FollowRoute`
(`ab_ShipAI.pas:498-558`). `FollowRoute` (`ab_ShipAI.pas:719-761`):

```text
if route heading inside zone: thrust; turn к 0/±100; exit
if not IsBlocked(state, route_zone): thrust если RouteBearing<45; turn; exit
if !InsideCurrentZone:
    если курс внутрь текущей зоны — thrust + turn к её центру; иначе turn; exit
иначе turn по RouteBearing
```

`TryMoveToDestination` (`ab_ShipAI.pas:884-903`) и `SetAndFollowRoute`
(`ab_ShipAI.pas:905-915`) — тот же паттерн для бонусов/avoidance.

A9b2 добавляет в `World`/`ai.hpp`:

```cpp
int current_zone;                 // FindContainingOrNearest, kind<5
bool inside_current_zone;
std::array<double, 8> obstacle_distances;
std::array<int, 8> obstacle_levels;
int next_obstacle_scan_tick;
int route_zone;                   // next-hop
double route_bearing;
double route_angular_radius;
bool heading_inside_route;
bool inside_zone_heading;         // HeadingInsideCurrentZone
```

и функции `follow_route`, `is_blocked`, `try_move_to_destination`.
`A9a D1` (тяга ≤1.0 при `!path_clear`, A9a §3.3) удаляется — вместо неё
нативный маршрут.

## 3. Полный набор боевых манёвров

### 3.1 Выбор и удержание

`DecideActions` выбирает манёвр только при `TargetPathClear`
(`ab_ShipAI.pas:501-546`). Текущий манёвр сбрасывается, если истёк
`ManeuverUntilTick` или `Score<0`; иначе пересчитываются пять `Score*`,
берётся максимум, `ManeuverUntilTick = tick+100` (для `amFollowReverse` —
`+500`) (`ab_ShipAI.pas:503-545`). Если `TargetPathClear=false`, манёвр
сбрасывается и вызывается `FollowRoute` (`ab_ShipAI.pas:553-558`).

### 3.2 Формулы манёвров

| Манёвр | Управление | Источник |
|---|---|---|
| `amApproach` | `turn = TargetBearing.delta`; если `MinRange*0.8 < Distance`: `thrust = remap(\|Δ\|,0,180,2.5,0) * remap(Distance,100,1000,0.5,1)`, иначе `StartReverseThrust` (−1.8) | `ab_ShipAI.pas:764-777` |
| `amCloseEvasion` | если `\|ReverseTargetBearing.delta\| < 20`: `turn = -TargetBearing.delta`, иначе `turn = TargetBearing.delta`; `thrust = -1.8` | `ab_ShipAI.pas:787-795` |
| `amFlank` | `turn = delta ± 65` (знак по `delta`); `thrust = remap(Distance,100,1000,0.5,1)*2.5` | `ab_ShipAI.pas:810-819` |
| `amReverseTurn` | `turn = TargetBearing.delta`; `thrust = -1.8` | `ab_ShipAI.pas:838-845` |
| `amFollowReverse` | только `thrust = -1.8` | `ab_ShipAI.pas:862-867` |

### 3.3 `Score*`

| Score | Формула | Источник |
|---|---|---|
| `ScoreApproach` | `1 + rand(-1,1)` | `ab_ShipAI.pas:779-785` |
| `ScoreCloseEvasion` | `2` если `Distance<200 && \|delta\|<40`; `-1` если `\|delta\|>90`; иначе `0` | `ab_ShipAI.pas:797-808` |
| `ScoreFlanking` | `rand(0,2)`; при `\|reverse.delta\|<30 && Distance<500` — `+1`, плюс бонусы за больший delta, низкое HP, `IncomingThreat`, `rand(-1,1)`; `−1` если `Distance>500`; `−2` если `Health>0.7*Max` | `ab_ShipAI.pas:821-836` |
| `ScoreReverseTurn` | `3 + rand(-2,2)` если `\|delta\|>120` и хотя бы один из `ObstacleLevels[3..5]==0`; иначе `-1` | `ab_ShipAI.pas:847-860` |
| `ScoreReverseFollowing` | `2` (плюс `+2`, если `MaxRange*0.7<Distance`, плюс `rand(-1,1)`) если `\|delta\|<20`, `\|reverse.delta\|<30`, `ObstacleLevels[4]<=1`, цель `Thrust<0`; иначе `-1` | `ab_ShipAI.pas:869-882` |

`MinRange`/`MaxRange` — `MinimumWeaponRange`/`MaximumWeaponRange` по слотам
оружия (`ab_Ship.pas:531-540`). `IncomingThreat` — враг в `|delta|<5` и
`Distance<400` (`ab_ShipAI.pas:484-497`).

A9b3 добавляет `combat_maneuver`, `maneuver_until_tick`, `incoming_threat`,
`reverse_target_bearing`, `direct_*` в `ShipAi`; `ai_think` повторяет порядок
`DecideActions` включая `TargetBonus`/`AvoidanceZone`/`DamagingZone`
(§5.1). RNG `Score*` — только `World::rng_range`, чтобы replay оставался
детерминированным.

## 4. Полное оружие: W01/W02/W05, боезапас, щит, дружественный огонь

### 4.1 Самонаведение и фазы

A8 дал общий `Projectile` и прямой путь (аналог W03). A9b добавляет
поведенческие семейства `ProjectileKind`:

| Kind | Класс | Ключевое поведение | Источник |
|---|---|---|---|
| 0 | `TabW01` | `TurnSpeed=4`; после шага доворачивает к `SourceObject.FindNearestEnemy` не более 4°/тик; `ExpireTick=tick+30`; урон при попадании; взрыв и удаление | `ab_W01.pas:32-45,67-90,91-128` |
| 1 | `TabW02` | `Phase=0` полёт, игнорирует владельца; после `ArmTick=tick+25` → `Phase=1`, `Velocity:=0`, `Thrust:=0`; в фазе 1 при враге `<300` доворачивает на `BearingDelta`, `Thrust=2`, `MaxSpeed=2`, иначе стоит; по `tick>ExpireTick(=tick+100)` → `Phase=2` (взрыв); во всех фазах, кроме 0, владелец **не** исключается из коллизии | `ab_W02.pas:28-38,52-67,68-119` |
| 4 | `TabW05` | 7 снарядов, офсеты −15…+15; `TurnDelta=Offset/5`; после `inherited Advance` `bearing += TurnDelta` (искривление со следующего тика); `ExpireTick=tick+25`; попадание с `Disrupt=True` | `ab_W05.pas:31-42,64-88,89-113` |
| 3 | `TabW04` | фазовый кластер, дочерние снаряды | `ab_W.pas:326-332` |
| 11 | `TabW12` | 2 снаряда, 0° и 180°, `Damage/2` | `ab_W.pas:406-416` |
| 12 | `TabW13` | 3 снаряда, 0°/40°/320° | `ab_W.pas:417-431` |
| 13 | `TabW14` | 24 радиальных снаряда, шаг 15°, `MaxAmmo=10000` | `ab_W.pas:432-445` |
| 14 | `TabW15` | 8 радиальных, шаг 45°, `MaxAmmo=10000` | `ab_W.pas:446-457` |
| 5/6/7…10/15…17 | `TabW06…W18` | остальные самонаведения/фазы/пары | `ab_W.pas:364-480` |

Диспетчер создания — `ab_Weapon_Fire` (`ab_W.pas:267-481`); для W05
`Damage/7` на снаряд и офсеты (`ab_W.pas:333-363`). Все снаряды копируют
`State`/`Velocity` владельца на момент выстрела, `Collidable=False`,
`CollisionRadius=1`, `Mass=1`, `MaxSpeed=100` (`ab_W01.pas:33-43`,
`ab_W02.pas:29-36`, `ab_W05.pas:30-39`).

Порядок в `advance_projectile`:

```text
advance_body(p)                       // TabObject.Advance
if p.exploding: тик взрыва/удаление; return
if kind == kW05: p.state.bearing = wrap(p.state.bearing + p.turn_delta)
if kind == kW01: home_to_nearest_enemy(p)          // не более turn_speed
if kind == kW02: phase machine (arm/seek/expire)
hit = find_collision(p)                            // только чётные тики
if hit || tick > expire: применить урон; exploding = true; explode_ticks = ...
```

Отклонение порта: заменить `DeletionPending := Image.Finished`
(`ab_W01.pas:128`, `ab_W02.pas:119`, `ab_W05.pas:111`) на явный
`explode_ticks` (`docs/a6-arcade-weapons-design.md` §2.5, Q1).

### 4.2 Боезапас, перезарядка и авто-смена

`TabShip.UpdateState` (`ab_Ship.pas:572-603`):

```text
Ammo := Min(MaxAmmo, Ammo + Round(RechargePerTick * AmmoRechargeScale
                    * (bonus[abkRecharge]>0 ? AmmoRechargeBonusScale : 1)))
```

`AmmoRechargeBonusScale=2` (`ab_Global.pas:141`), `AmmoCost` списывается в
`FirePrimary` (не у игрока при `AmmoModEnabled`, `ab_Ship.pas:404-405`).
`CanFireWeapon` — `AmmoCost <= Ammo` и интервал (`ab_Ship.pas:531-540`).
Авто-смена слота — при `Ammo < AmmoCost` (`ab_Ship.pas:410-431`) и фоновая
перезарядка-выбор слота раз в 32 тика при `Ammo < MaxAmmo/4`
(`ab_ShipAI.pas:403-415`). Бонусы `abkRecharge/abkDamage` — `BonusTicks`
(`ab_Ship.pas:28`), длительность `20 * BonusDurationSeconds[kind]`
(`ab_Item.pas:226`, `ab_Global.pas:120-121`).

### 4.3 Щит, дружественный огонь, `Disrupt`

Цепочка `ApplyDamage`:

1. `TabShipAI.ApplyDamage` — `LastDamageTick`, `RecentHitCount`, смена цели
   (`ab_ShipAI.pas:207-375`).
2. `TabShip.ApplyDamage` — `ShieldDamageScale=0.4` при `BonusTicks[abkShield]>0`,
   иначе `DamageTakenScale` (`ab_Ship.pas:343-351`, `ab_Global.pas:142`).
3. `TabHit.ApplyDamage` (`ab_Hit.pas:77-190`):
   - дружественный огонь: если источник и цель — корабли и цели нет в
     `Source.Enemies`, `Amount := Amount div 4` (`ab_Hit.pas:85-92`);
   - `GodMod` для игрока (`ab_Hit.pas:87`);
   - автопилот игрока `*0.7`, сложность
     `GalaxyDifficultyTuning[...].ArcadeDamageTakenScale` (`ab_Hit.pas:93-99`);
   - `Disrupt`: не вычитает `Amount`, а `Health := max(0,Health-2)` и
     продлевает `DisruptUntilTick` на `Amount` (кламп 350 у игрока,
     `ab_Hit.pas:101-111`); замедление — `SpeedScale/TurnSpeedScale`
     0.7/0.6 (игрок) или 0.5/0.4 (ИИ) в `TabHit.UpdateState`
     (`ab_Hit.pas:192-215`);
   - обычный урон: `Health := max(0, Health - Amount)` (`ab_Hit.pas:112`).

A9b5 добавляет в `Ship` `bonus_ticks[8]`, `damage_taken_scale`,
`weapon_damage_scale`, `ammo_recharge_scale`, `disrupt_until_tick`,
`reveal_ticks`, `has_fired_weapon`; в `World` — `apply_damage(target, amount,
source, disrupt)` с `/4`, щитом и `Disrupt`. `team`/`enemies` из A9a заменяют
`Enemies`-список: дружественный огонь — «источник и цель одной команды».

## 5. `repel_overlaps`, стены и краевые случаи маркеров

### 5.1 `repel_overlaps`

`ab_Ship_RepelOverlaps` (`ab_Ship.pas:800-839`) выполняется в конце
`TimerTakt` (`ab_MainForm.pas:2940`) только на чётных тиках
(`ab_Ship.pas:806`):

```text
if (tick & 1) != 0: return
for Obj in objects:                       // порядок вставки
  if Obj is not TabHit || Health<=0 || !Active || Obj is TabWall: continue
  for Other in objects:                   // без Break
    if Other==Obj || not TabHit || Health<=0 || !Active: continue
    if Other is TabWall && Other.ZoneRadius<=1: continue
    (bearing, distance) = bearing_and_distance(Obj, Other)
    if Obj.ZoneRadius + Other.ZoneRadius > distance && distance > 0:
       speed = max(1, |Obj.Velocity| / 2)
       bearing = wrap(bearing + 180)        // от Other к Obj
       Obj.Velocity = (sin(bearing)*speed, -cos(bearing)*speed)
       if Obj is TabShipAI: NoticeCollision   // RandomRoute(CurrentZone,2)
```

Краевые случаи (из `docs/a7b-repel-overlaps-design.md`):

- порог — сумма **`ZoneRadius`**, не `CollisionRadius`;
- `Collidable` не проверяется; снаряды/предметы не `TabHit` — не участвуют;
- стена только как `Other` и только при `ZoneRadius>1`; сама стена не
  двигается;
- при нескольких перекрытиях побеждает **последний** `Other` (нет `Break`),
  скорость может делиться на 2 несколько раз;
- позиции не меняются — эффект виден на следующем `Advance`.

A9b6: `World::repel_overlaps()` после `advance` при `(tick_&1)==0`.
`ship()` уже хранит `zone_radius` (`world.hpp:54`); добавить флаг стены и
`active`, если вводится `ObjectKind`.

### 5.2 Стены/барьеры `Kind=5/6..8`

- `TabWall` создаётся для зон `Kind=5` всегда и `Kind=6..8` только при
  наличии врагов (`ab_MainForm.pas:2315-2335`); `CollisionRadius=11`,
  `ZoneRadius=Zone.Radius`, `Health=200` (`abWall.pas:44-46,79-80`).
- Между связанными зонами `BarrierLinkMode=1` создаются невидимые
  `Collidable=True` stop-линии (`ab_MainForm.pas:2344-2410`).
- Снаряд/корабль бьёт стену как `TabHit`; при `Health<=0` стена отключает
  свои stop-линии и обнуляет `Zone.DamagePerTick/GravityStrength`
  (`abWall.pas:97-136`). Победа срезает здоровье стен до `min(20,H)`
  (`ab_Ship.pas:157-181`).
- Полигоны `.map` остаются **только рендером**, не коллизией (A5 §2.1).

A9b6: `World` получает `walls_` (`zone_index`, `health`, `stop_line_ids`),
`build_walls()` из `zones_`/`zone_links_`, `apply_wall_damage` и отключение
стоп-линий. `set_map` должен сохранять `zone_links` (сейчас `set_zones` берёт
только зоны, `world.hpp:70`).

### 5.3 Краевые случаи stop-линий

- `reflect` использует порог `11` и `*0.8` после отражения
  (`ab_StopLine.pas:413-518`); текущий порт делает это в
  `world.cpp:132-175`.
- `GetDistances` возвращает `1e20` при отсутствии линии
  (`ab_StopLine.pas:520-593`); `IsBlocked` — `ForwardDistance < Distance`
  (`ab_StopLine.pas:595-604`).
- Линии только с `Collidable=True`; `PrepareCollision` пуст
  (`ab_StopLine.pas:384-411`).
- Отражение после смерти барьера не должно срабатывать: флаг линии
  `collidable` в рантайме, а не только в `.map`.
- Свипа нет: снаряд до 100 units/tick при радиусе 1–5 может «проскочить»
  цель (`ab_Object.pas:218-236`) — это свойство оригинала; не добавлять
  свип без явной опции.

### 5.4 Маркеры: offscreen, горизонт, невидимость

- Видимость — `front && zv>near && zv<=far && depth<horizon`
  (A9a §5.1, `ab_Global.pas:308-340`). Точка за горизонтом/на задней
  полусфере не рисуется.
- Игрок при follow всегда в `(480,272)`; ближайший ИИ — `front=true`
  (A9a тесты C3-C4).
- Offscreen-стрелки натива: пеленг в экранных координатах, 8 секторов, позиция
  прижимается к краю (`ab_Ship.pas:729-757`). A9a их не рисует — A9b6
  добавляет 8-секторную стрелку для врагов вне экрана.
- Невидимость: `BonusTicks[abkInvisibility]>0 && RevealTicks<=0` →
  alpha 0.2 (враг) / 0.5 (игрок); выстрел ставит `RevealTicks=275`
  (`ab_Ship.pas:29`, `ab_Global.pas:143`, `ab_Hit.pas`-соседние).
- Маркер размера — `clamp(round(6*2300/(D+wz)), 2, 8)`, как в A4/A9a;
  HUD и маркеры — отдельные текстуры, не часть карты.
- Подписи (`OffscreenLabel`) и спрайты `GAI` — §6.

## 6. Переходы, награды, кампанийные статы и ассеты

### 6.1 `Kind=2..4` → переход/выход

Натив (`ab_MainForm.pas:2791-2806`): если игрок жив, `InsideCurrentZone`,
`CurrentZone.Kind in [2..4]`:

- `GetPlayer.Order = soJumpHole` → `BeginBattleExit`;
- иначе → `BeginMapTransition`.

A9a латчит `kReachedExit` (A9a §4.2). A9b7:

- `BeginMapTransition` (`ab_MainForm.pas:2055-2076`): `ArcadeViewMode=1`,
  удалить все объекты кроме игрока, `TransitionSpeed=10`; далее `D↑` до
  `R+20000`, затем `EnterMapView` (карта).
- `EnterCurrentSpace` (`ab_MainForm.pas:2146-2210`): загрузить `.map` нового
  пространства, пересчитать цвета/зоны/стены/связи, `view=player`,
  `bearing=0`, `D=R+20000`, `TransitionSpeed=500`, затем `D↓` до `R+1300`.
- `BeginBattleExit` (`ab_MainForm.pas:3849-3888`): перенести `Health` в
  `GetPlayer.GetHull.HullPoints`, `InHyperspace`, `ReportSurvivingShips`,
  завершить arcade-request, вернуться на карту/скрипт.
- Повторный спавн по `PopulateObjects` и `EnterCurrentSpace` вместо
  A9a-latch; `kReachedExit` становится переходом, а не терминалом.

### 6.2 Победа, поражение, награды

- Победа (`ab_Ship.pas:157-181`): нет живых врагов → `StopThrust`,
  `SetTurnInput(0)`, `ArcadeEnemiesDefeated=True`, стены `Health=min(20,H)`,
  `ShowVictory` (`ab_MainForm.pas:4405-4465`); достижение
  «победа без выстрелов» при `not HasFiredWeapon`.
- Поражение: `DefeatCountdownTicks=150` (`ab_MainForm.pas:370`), декремент
  после смерти (`ab_MainForm.pas:2511-2538`), затем
  `ScoreScreen.RecordPlayerResult(False)` (`fScore.pas:931`).
- Награда за убийство (`ab_ShipAI.pas:105-205,241-369`): `GetRewardItem`
  и `ApplyDamage` создают предмет при смерти врага; `RewardScale` зависит от
  `LivingEnemies`, `Danger+ApproachDanger`, `TechLevel`, `Wealth`,
  `GalaxyDifficultyTuning[7].ArcadeRewardScale`, `GetArcadeDropValueModifier`
  (`ab_ShipAI.pas:300-366`). `InitialEnemies` + `GetRewardItem(True)` дают
  превью награды при артефакте-анализаторе (`ab_MainForm.pas:3259-3300`).

A9b7 добавляет headless-модель награды (список `reward_items` с типом/уровнем/
весом) и хук в `apply_damage`/`Destroy`; реальная генерация предметов
подключается к существующим модулям экономики/`TEquipment`, а не
дублируется в аркаде. `World` хранит `kill_count`, `enemies_defeated`,
`has_fired_weapon`, `reward_scale_seed`.

### 6.3 Кампанийные статы

`PopulateObjects` (`ab_Space.pas:188-278`) определяет число/силу врагов:

| Вход | Влияние | Источник |
|---|---|---|
| `Danger` (0..100) | число врагов 0…5, множитель `Scale` 0.8…1.2 | `ab_Space.pas:199-227` |
| `ApproachDanger` | минералы/`Scale` | `ab_Space.pas:259-260` |
| `HyperspaceKillCount` | `Scale`, лимит числа, `Count=1` при 0 | `ab_Space.pas:209-225` |
| `TechLevel` | диапазон `Kind` оружия `Minimum..Maximum` | `ab_Space.pas:213-214` |
| `Wealth`/`StrengthInBestRanger` | `Scale`, число слотов оружия | `ab_Space.pas:228,250-253` |
| `GalaxyDifficultyTuning` | HP/скорость/поворот/урон | `ab_Space.pas:234-254` |
| `GetArcadeDamageModifier`/`GetArcadeHitpointsModifier` | урон/HP | `ab_Space.pas:245,254` |

A9a фиксирует 3 ИИ и один слот W03 (A9a §2.2). A9b7 подключает
`WorldConfig` с `danger/tech_level/wealth/kill_count` и (опционально)
адаптер `CampaignProfile`, чтобы headless-тесты передавали значения явно, а
слайс — из `Galaxy`. God-mod/ammo-mod/награды/достижения — через хуки, не в
ядре.

### 6.4 Ассеты

| Ассет | Где используется | Источник |
|---|---|---|
| `Ship2`/`Ruins` спрайты кораблей, хвосты | визуал кораблей | `ab_Ship.pas:49-51,173-210` |
| `GAI,Bm.AB.w01_f/s`, `w01a_f`, `w01b_f` | W01 полёт/трейл/взрыв | `ab_W01.pas:67-90,132-190` |
| `GAI,Bm.AB.w02_f/s`, `w02a_f` | W02 полёт/взрыв | `ab_W02.pas:52-67,123-130` |
| `GAI,Bm.AB.w05_f/s`, `w05a_f`, `w05b_f` | W05 полёт/трейл/взрыв | `ab_W05.pas:64-88,115-174` |
| `Bm.Weapon.Expl`, `Bm.AB.expl0_s`, `Bm.AB.hit00_f/s` | взрывы/попадания | `ab_Hit.pas:124-180` |
| `ItemAB.{Kind}`/`ItemAB.Unknown`, `Bm.ABItem.*_Ring` | бонусы/иконки | `ab_Item.pas:89-99`, `ab_MainForm.pas:3266-3280` |
| `Sound.ab_*`, `ArcadeWeaponFirstSounds`, `ArcadeWeaponLoopSounds`, `ArcadeExplosionSounds`, `ArcadeHitSounds`, `ArcadeItemSounds` | звук | `Globals.pas:274-277`, `ab_W.pas:290-480`, `ab_Hit.pas:160-180` |
| `ArcadeMapPalette` (6×6), `AdvanceMapColors` | цвета карты | `ab_Global.pas:117-136`, `ab_MainForm.pas:2420-2455` |

A9b7: загрузка спрайтов/звуков — только в слайсе, через существующие
`renderer`/`SoundManager` (если появился) или заглушки; ядро отдаёт
`projectile.kind`, `exploding`, `ship.bonus_ticks`. Без ассетов — цветные
примитивы, как сейчас. Требуется измерить память Vita под `GAI`-спрайты и
звуки; при нехватке — приоритет W01/W05 и player/enemy маркеров.

## 7. Подфазы A9b1..A9b7

Порядок — по зависимостям и риску. Каждая подфаза: код + host-тесты +
acceptance-строки; A9a-тесты не меняются.

### A9b1 — камера, переходы дистанции, бюджет перепроекции

**Scope.** `CameraState` в слайсе, `camera_follow` (14 units/tick),
`D↑/D↓` по `ab_MainForm.pas:2701-2723`, кэш `arcade_ui_base`, профиль
перепроекции, fixed-step в цикле кадров.

**Файлы.** `tools/srhd_vita_slice.cpp`; при желании — вынести `ArcadeCamera`
в `port/cpp/tools/arcade_camera.hpp` (host-тестируемо).

**Тесты.** C1 canonical совпадает с A4 §6.2 (`max|Δ|<1e-6`); C2
`Sph(0,90,R)→(480,272)`; C3 follow: игрок в центре, дистанция камеры
уменьшается не более чем на 14/tick; C4 `D↑` до `R+20000` и `D↓` до
`R+1300` за предсказуемое число шагов; C5 точка за горизонтом невидима;
C6 10 000 тиков движения без NaN.

**Acceptance-логи.**

```text
arcade camera: view lon <int> polar <int> bearing <int> D <int> follow 1
arcade camera: follow step <int> distance <int> clamped <0|1>
arcade reproject: points <n> lines <n> polys <n> us <n>
arcade transition: view <map|battle> D <int> speed <int>
```

### A9b2 — маршруты по зонам, `IsBlocked`, 8 уровней обхода

**Scope.** `ZoneRuntime`, `build_zone_routes`, `route_next`,
`heading_inside`, `random_route`; `ObstacleDistances[8]`/`ObstacleLevels[8]`,
скан раз в 4 тика, `FollowRoute`, `TargetPathClear`, удаление A9a D1.

**Файлы.** `world.hpp/.cpp`, `ai.hpp/.cpp`, `collision.hpp/.cpp`
(`get_stop_line_distances` для прямого и обратного луча уже нужен A9a;
добавить вариант по 8 направлениям), `zone.hpp/.cpp` (новый) или внутри
`world`. `tests/game/arcade/ai_route_tests.cpp`.

**Тесты.** R1 две зоны с линией: `route_next` = сосед; R2 без связи —
`-1`, `FollowRoute` не зацикливается; R3 `IsBlocked` на линии → маршрут;
R4 уровень 3 при `dist<=60`, 2 при `61..Middle`, 1 при `Middle..Outer`, 0
выше; R5 сенсор обновляется раз в 4 тика; R6 `Score`-независимый обход:
линия на 50 впереди → поворот в сторону большего просвета; R7
`random_route` детерминирован при одном seed.

**Acceptance-логи.**

```text
arcade zones: routes <n> links <n> next_hop <int> target <int>
arcade ai nav: zone <int> route <int> heading_inside <0|1> blocked <0|1>
arcade ai sensors: fwd <int> right <int> left <int> levels <a,b,c,...>
```

### A9b3 — пять манёвров и `Score*`

**Scope.** `combat_maneuver`, `maneuver_until_tick`, `incoming_threat`,
`TargetBearing/ReverseTargetBearing`, все `Score*`, `ApproachTarget`,
`EvadeCloseTarget`, `FlankTarget`, `ReverseTowardTarget`,
`MatchReversingTarget`; 1-тиковая задержка сохраняется.

**Файлы.** `ai.hpp/.cpp`, `world.cpp` (вызов `ai_think` после `advance`),
`tests/game/arcade/ai_maneuver_tests.cpp`.

**Тесты.** M1 `ScoreApproach` ∈ {0,1,2}; M2 `CloseEvasion` при
`Distance<200,|Δ|<40` = 2; M3 `ReverseTurn` требует `ObstacleLevels[3..5]=0`;
M4 `FollowReverse` требует `TargetShip.Thrust<0`; M5 удержание 100/500
тиков; M6 смена манёвра после `ManeuverUntilTick`; M7 детерминизм при одном
seed (RNG в score).

**Acceptance-логи.**

```text
arcade ai maneuver: <approach|close|flank|reverse|follow_reverse> until <tick>
arcade ai score: approach <n> close <n> flank <n> reverse <n> follow <n>
```

### A9b4 — W01/W02/W05 и веера

**Scope.** `ProjectileKind` + поведенческие ветки, `home_to_nearest_enemy`,
фазовая машина W02, `turn_delta` W05, диспетчер вееров W04/W11–W14,
`explode_ticks`, удаление A8-заглушки, `find_collision` по `team`.

**Файлы.** `projectile.hpp/.cpp` (или `weapon.cpp`), `world.cpp`,
`tests/game/arcade/weapon_behavior_tests.cpp`.

**Тесты.** W1 W01 доворачивает не более 4°/тик к ближайшему врагу; W2 W01
живёт ровно до `tick>ExpireTick`; W3 W02 в фазе 0 игнорирует владельца, в
фазе 1 — нет; W4 W02 после `ArmTick` стоит, затем ищет `<300`; W5 W05
применяет `TurnDelta` после шага; W6 W05 `Disrupt`; W7 веер 7 снарядов,
`Damage/7`, офсеты −15…+15; W8 W14 24 снаряда, `MaxAmmo=10000`; W9
детерминизм порядка снарядов.

**Acceptance-логи.**

```text
arcade projectile: kind <0|1|4> source <i> expire <tick> damage <n> exploding <0|1>
arcade weapon fire: slot <i> kind <n> ammo <n> spawn <n> projectiles <n>
arcade homing: target <i> turn <deg>
```

### A9b5 — боезапас/перезарядка, щит, дружественный огонь, `Disrupt`

**Scope.** `bonus_ticks[8]`, `damage_taken_scale`, `weapon_damage_scale`,
`ammo_recharge_scale`, `disrupt_until_tick`, `reveal_ticks`;
`apply_damage` с `/4`, щитом `*0.4`, `Disrupt` (−2 + замедление),
`DamageScale=1.5` при `abkDamage`; `AmmoMod`-хук; `TabShipAI.ApplyDamage`
(смена цели, `RecentHitCount`).

**Файлы.** `world.hpp/.cpp`, `ai.hpp/.cpp`, `tests/game/arcade/damage_tests.cpp`.

**Тесты.** D1 щит `*0.4`; D2 дружественный `/4` (исключение — своя команда);
D3 `Disrupt` −2 HP и `SpeedScale/TurnSpeedScale`; D4 `AmmoRechargeBonusScale=2`;
D5 `Damage=1.5` при бонусе; D6 `RevealTicks=275` после выстрела; D7
`DisruptUntilTick` кламп 350 у игрока; D8 смерть источника не ломает снаряд.

**Acceptance-логи.**

```text
arcade damage: target <i> amount <n> shield <0|1> friendly <0|1> disrupt <0|1> hp <n>
arcade ammo: slot <i> ammo <n>/<max> recharge <n> bonus <idx>
arcade disrupt: until <tick> speed_scale <f> turn_scale <f>
```

### A9b6 — `repel_overlaps`, стены/барьеры, краевые случаи маркеров

**Scope.** `World::repel_overlaps` на чётных тиках (порог `ZoneRadius`,
стена только `Other`, последний `Other` побеждает); `walls_` из
`Kind=5/6..8`, `build_walls`, `apply_wall_damage`, отключение stop-линий;
offscreen-стрелки и невидимость маркеров; `set_map` сохраняет `zone_links`.

**Файлы.** `world.hpp/.cpp`, `collision.hpp/.cpp`,
`tools/srhd_vita_slice.cpp`, `tests/game/arcade/overlap_wall_tests.cpp`.

**Тесты.** O1 два корабля с `ZoneRadius` суммарно > distance → скорость
`max(1,|v|/2)` от другого, позиции не меняются; O2 нечётный тик — нет
эффекта; O3 стена как `Obj` не двигается, как `Other` при `ZoneRadius>1`
двигает; O4 последний `Other` задаёт направление; O5 `NoticeCollision` →
`random_route`; WAL1 стена `Kind=5` всегда, `Kind=6..8` только с врагами;
WAL2 смерть стены отключает линию и обнуляет гравитацию/урон зоны; WAL3
победа срезает стены до 20; MKR1 offscreen-стрелка при враге вне экрана;
MKR2 невидимка без `RevealTicks` не рисуется/alpha 0.2; MKR3 за горизонтом
не рисуется.

**Acceptance-логи.**

```text
arcade repel: tick <n> overlaps <n> moved <n>
arcade wall: zone <i> kind <n> health <n> lines <n> disabled <0|1>
arcade marker: player <vis> enemies <visible>/<total> offscreen <n>
```

### A9b7 — переходы, награды, кампания, ассеты

**Scope.** `Kind=2..4` → `BeginMapTransition`/`BeginBattleExit`; повторный
спавн `PopulateObjects` по `Danger/TechLevel/Wealth/kill_count`;
`CampaignProfile`-адаптер; награды (`reward_items`, `reward_scale`); GAI
спрайты/звуки/палитры в слайсе; `RecordPlayerResult`, достижения.

**Файлы.** `world.hpp/.cpp` (переход/награда/профиль), `tools/srhd_vita_slice.cpp`
(ассеты), `tests/game/arcade/campaign_reward_tests.cpp`,
возможно `include/srhd/game/arcade/campaign.hpp`.

**Тесты.** T1 вход в `Kind=2` (map) → `D↑`, затем `D↓` нового пространства;
T2 `Kind=2` при `soJumpHole` → `BeginBattleExit`, `HullPoints=Health`; T3
`Danger=0..100` даёт ожидаемое число врагов (таблица
`ab_Space.pas:199-206`) при фиксированном seed; T4 `TechLevel=3..8`
расширяет диапазон `Kind`; T5 награда при `LivingEnemies=0` имеет больший
`RewardScale`, чем при 3; T6 `has_fired_weapon=false` → достижение; T7
`RecordPlayerResult` вызывается один раз при поражении.

**Acceptance-логи.**

```text
arcade transition: from <space> to <space> kind <2..4> tick <n> mode <map|exit>
arcade populate: danger <int> enemies <n> tech <int> weapons <n>
arcade reward: living <n> scale <f> item <name> level <int>
arcade campaign: kills <n> has_fired <0|1> result <victory|defeat>
arcade assets: sprites <n> sounds <n> palettes <n>
```

### Команды приёмки (все подфазы)

```sh
cmake -S port/cpp -B /tmp/srhd-a9b-build
cmake --build /tmp/srhd-a9b-build
ctest --test-dir /tmp/srhd-a9b-build -R arcade --output-on-failure
```

Плюс ASan/UBSan-сборка и нулевые предупреждения `-Wall -Wextra -Wpedantic`.
Vita3K — по `docs/vita3k-slice-test.md`, журнал
`ux0:data/srhd/srhd-slice.log`; обязательные строки — из A9a §6.6 плюс
acceptance-строки подфаз. Критерий закрытия A9b — все тесты зелёные,
камера держит 60 fps на `2Stars` при езде, ИИ проходит маршрут без
застревания, W01/W02/W05 попадают и наносят урон, стены отключаются по
смерти, переход/награда воспроизводятся детерминированно.

## 8. Что A9b не делает

- Не переносит `Keller`-диалоги, скриптовые энкаунтеры, `TabSpace`-граф
  галактики (кроме `BuildSpaceRoute`-подобного next-hop внутри одной карты).
- Не делает заливку полигонов/`.opt`-видимость и z-порядок (A4 §6.4).
- Не добавляет свип снарядов и позиционное расталкивание (сохраняется
  дискретность и импульс натива).
- Не переносит реальную экономику/генерацию предметов в аркадное ядро —
  только хук и headless-модель.
- Не меняет A5–A9a-контракты (`world.hpp:10-62`) без явной миграции тестов.

## 9. Открытые вопросы

1. **Камера и fixed-step.** `CameraFollowStep=14` — на тик; при 3 шагах на
   кадр камера догоняет до 42 units/кадр. Сглаживать по тикам (нативно, план)
   или один раз на кадр для визуальной плавности? Второе расходится с
   replay.
2. **Маршруты.** Реализовать предвычисленный next-hop (нативный
   `BuildAllRoutes`) или динамический A*? План — next-hop, но нужно решить,
   когда перестраивать таблицу при смерти барьера и меняет ли это
   детерминизм.
3. **Застревание ИИ.** Натив не хранит историю маршрута; `FollowRoute` может
   зацикливаться у стены. Добавлять ли таймаут/`RecentHitCount`-эвристику
   сверх натива?
4. **Состав оружия.** Ограничиться W01/W02/W05+веера W04/W11–W14 или закрыть
   все 18 `Kind` в A9b? От этого зависит объём `weapon_behavior_tests`.
5. **Взрыв.** Длительность привязана к кадрам `ab_WorldImage`; эталон
   `explode_ticks` не задан (`docs/a6-arcade-weapons-design.md` Q1). Нужно
   выбрать константу или масштаб от `VisualDiameter`.
6. **Стены и снаряды.** Снаряды бьют стены (стена — `TabHit`). Включать урон
   стенам уже в A9b6 или только навигационное отключение линий? План —
   включать, потому что иначе победа не срезает стены.
7. **Награды.** Делать реальную генерацию предметов через
   `CreateRandomLootItem`/экономику или headless-заглушку с фиксированным
   seed? Второе проще для тестов, но не закрывает кампанию.
8. **Ассеты на Vita.** Укладываются ли `GAI`-спрайты W01/W02/W05 и
   `ArcadeWeaponFirstSounds` в память/бюджет 60 fps? Нужен замер до
   подключения всех 18 типов.
9. **Кампанийный профиль.** Передавать `Danger/TechLevel/Wealth` в
   `WorldConfig` явно (план) или читать `Galaxy` из ядра? Второе нарушает
   headless; нужно подтвердить адаптер.
10. **Детерминизм наград/`Score*`.** Натив использует глобальный `Random`.
    Перевести всё на `World::rng_*` (план) — это меняет последовательность
    по сравнению с оригиналом; допустимо ли расхождение ради replay?
