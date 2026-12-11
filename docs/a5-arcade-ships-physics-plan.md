# A5 — аркада: корабли, физика, столкновения, оружие, ИИ и игровой цикл

Проектировочный документ, не срез: код порта не менялся. Новый файл — только
этот документ. Исследование по `SRHDW-release-2025-10-13/source/arcade`
(`ab_Ship.pas`, `ab_ShipAI.pas`, `abWall.pas`, `ab_StopLine.pas`, `ab_Zone.pas`,
`ab_Object.pas`, `ab_Hit.pas`, `ab_W*.pas`, `ab_MainForm.pas`, `ab_Global.pas`)
против существующего порта `port/cpp`:

- `port/cpp/include/srhd/game/arcade/map.hpp` — модель `.map`;
- `port/cpp/src/game/arcade/map.cpp` — `parse_arcade_map`;
- `port/cpp/tests/game/arcade/map_tests.cpp` — host-тесты;
- `port/cpp/tools/srhd_vita_slice.cpp` — CPU-слайс 960×544 и рендер карты;
- библиотека `srhd_game_arcade` (`port/cpp/CMakeLists.txt:252-257`).

Обозначения: `ab_Ship.pas:573` — строка Pascal; `map.cpp:48` — строка порта.
Все игровые расстояния заданы на сфере радиуса `SphereRadius` из заголовка
`.map` (`ab_MainForm.pas:1609`; значение по умолчанию 1000 —
`ab_Global.pas:95`). Углы — градусы, долгота `[0,360)`, полярный угол
`[0,180]`, курс (`bearing`) — по часовой стрелке от «вверх».

> Терминологическая оговорка: ниже A5/A6/A7 — это очереди аркадного
> геймплея. В `docs/agent-execution-plan.md` те же метки A5–A7 заняты
> пакетным reader, okgf и атрибуцией; при интеграции плана в общий документ
> метки нужно развести (см. «Открытые вопросы»).

## 1. Модель состояния корабля и порядок тика

### 1.1 Иерархия и поля

Нативная иерархия: `TabObject` ($B0) → `TabHit` ($D0) → `TabShip` ($2E0) →
`TabShipAI` ($388). Порт должен повторить разделение, потому что физика живёт
в базовом объекте, здоровье/урон — в `TabHit`, а корабельные подсистемы — в
`TabShip`.

`TabObject` (`ab_Object.pas:10-45`):

| Поле | Тип | Смысл и единицы | Источник |
|---|---|---|---|
| `State` | `TSphericalBearingState` | `longitude/polar/bearing`, градусы | `ab_Object.pas:14` |
| `Mass` | Double | масса; у кораблей 10 | `ab_Object.pas:15`, `ab_Ship.pas:227` |
| `Thrust` | Double | тяга по курсу, «arc units / tick²» | `ab_Object.pas:16` |
| `Velocity` | `TPointF` (Single x/y) | вектор скорости, arc units / tick | `ab_Object.pas:17`, `ab_Object.pas:349-350` |
| `MaxSpeed` | Double | предел модуля скорости, units/tick | `ab_Object.pas:18` |
| `SpeedScale` | Double | безразмерный множитель скорости | `ab_Object.pas:19` |
| `DistanceTravelled` | Double | накопленный путь, units | `ab_Object.pas:20` |
| `CollisionRadius` | Double | радиус круга столкновения, units | `ab_Object.pas:21` |
| `Collidable` | Boolean | участие в `CollidesWith` | `ab_Object.pas:22` |
| `ZoneRadius` | Double | радиус выталкивания из зон/объектов | `ab_Object.pas:23` |
| `WallCollisionEnabled` | Boolean | отражать движение от stop-линий | `ab_Object.pas:25` |
| `GravityEnabled` | Boolean | применять гравитацию зоны | `ab_Object.pas:26` |
| `ZoneDamageEnabled` | Boolean | получать урон/лечение зон | `ab_Object.pas:27` |
| `Active` | Boolean | участвует в тике и выталкивании | `ab_Object.pas:28` |
| `SourceObject` | `TabObject*` | владелец снаряда, не владеющая ссылка | `ab_Object.pas:32` |
| `MovementScale`, `GravityScale` | Single | множители движения/гравитации | `ab_Object.pas:41-42` |
| `AmmoRechargeScale`, `DamageTakenScale`, `WeaponDamageScale` | Single | глобальные множители | `ab_Object.pas:94-99` |

Базовые значения: `MaxSpeed := 5`, `SpeedScale := 1`, `MovementScale := 1`,
`GravityScale := 1`, `Collidable := True`, флаги коллизий/гравитации/зон по
умолчанию `False` (`ab_Object.pas:80-101`). Скорость восстанавливается из
вектора как `vx = sin(travel)*speed`, `vy = -cos(travel)*speed`
(`ab_Object.pas:349-350`).

`TabHit` (`ab_Hit.pas:9-16`): `Health`, `MaxHealth` (по умолчанию 200,
`ab_Ship.pas:101-104`), `DisruptUntilTick`, `TurnSpeedScale`,
`EffectOriginSpread`, `Effects`, `StateCC`. Урон и смерть — в
`TabHit.ApplyDamage` (`ab_Hit.pas:78-190`).

`TabShip` (`ab_Ship.pas:9-60`):

| Поле | Смысл | Источник |
|---|---|---|
| `TurnSpeed` | базовый поворот, градусы/tick; корабль 2, игрок 3.3, затем 2.5…3.8 | `ab_Ship.pas:18`, `ab_Global.pas:102-106` |
| `TurnInput` | вход поворота; игрок ставит ±100, затем клампится | `ab_Ship.pas:19`, `ab_Ship.pas:588-593` |
| `WeaponCount`, `Weapons[0..4]` | до 5 слотов `TabWeapon` | `ab_Ship.pas:20-21` |
| `PrimaryWeapon`, `SecondaryWeapon` | индексы выбранного оружия | `ab_Ship.pas:22-23` |
| `LastPrimaryFireTick`, `LastSecondaryFireTick` | тики последнего выстрела | `ab_Ship.pas:25,27` |
| `BonusTicks[0..7]` | ремонт, скорость, замедление, блок оружия, урон, перезарядка, щит, невидимость | `ab_Ship.pas:28` |
| `RevealTicks` | сколько тиков невидимка ещё видна после выстрела | `ab_Ship.pas:29` |
| `Outer/Middle/InnerAvoidanceDistance` | пороги препятствий | `ab_Ship.pas:30-32` |
| `ObstacleDistances[0..7]`, `ObstacleLevels[0..7]` | 8 направлений (0/45/90/135 вперёд и назад) | `ab_Ship.pas:34-35` |
| `TickCounter` | локальный счётчик по модулю 10000 | `ab_Ship.pas:37` |
| `Team`, `EncounterTag` | принадлежность/сценарий | `ab_Ship.pas:43-44` |

Геометрия корабля при создании (`ab_Ship.pas:223-232`):
`Mass := 10`, `CollisionRadius := Diameter/2 * 1.1`,
`ZoneRadius := 0.9 * CollisionRadius`. Игрок получает `MaxSpeed := 11`,
`TurnSpeed := PlayerInitialTurnSpeed = 3.3` (`ab_MainForm.pas:442-443`); ИИ —
`MaxSpeed` 5…7 в зависимости от диаметра и `TurnSpeed` 2…4
(`ab_Space.pas:239-242`), с множителями сложности.

`TabShipAI` (`ab_ShipAI.pas:18-48`) добавляет `CurrentZone`,
`InsideCurrentZone`, `TargetShip`, `TargetBearing`, `TargetPathClear`,
`Intent`, `CombatManeuver`, `ManeuverUntilTick`, `AIEnabled` и поля бонусов/
маршрутов. `CombatManeuver` — одно из `amApproach/amCloseEvasion/amFlank/
amReverseTurn/amFollowReverse` (`ab_ShipAI.pas:10-16`).

### 1.2 Единицы и точность

- Один тик — 20 мс; таймер `ScheduleCallbackTimer(20, 20, TimerTakt)`
  (`ab_MainForm.pas:590`).
- Позиция/курс хранятся в `Double`, но `Velocity` — `TPointF` из `Single`.
  Порт должен сохранить это хотя бы на границе объекта: иначе золотые тесты
  разойдутся с нативом. Внутренние вычисления тика — `Double`.
- Длина дуги: `arc_angle = distance / SphereRadius` (рад), обратно
  `distance = arc_angle * SphereRadius` (`ab_Global.pas:200-201`,
  `ab_Object.pas:140-160`).
- `Velocity` — это уже расстояние за тик, а не «единицы в секунду».
  `Thrust` прибавляет `Thrust/Mass` к скорости за тик.
- `BonusTicks`, `ExpireTick`, `LastFireTick`, `NextObstacleScanTick` —
  абсолютные значения `ArcadeTickCount`, а не дельты.

### 1.3 Порядок тика (нативный `TimerTakt`)

Главный цикл (`ab_MainForm.pas:2743-2940`):

1. `Inc(ArcadeTickCount)` (`ab_MainForm.pas:2743`).
2. Ввод игрока (если не автопилот): `StartThrust/StartReverseThrust/
   StopThrust`, `Brake`, `SetTurnInput(±100/0)`, `FirePrimary`,
   `FireSecondary` (`ab_MainForm.pas:2746-2766`).
3. Для всех объектов в порядке списка — `Obj.UpdateState`
   (`ab_MainForm.pas:2772`).
4. Для всех объектов — `Obj.Advance`; при `DeletionPending` объект сразу
   удаляется из списка (`ab_MainForm.pas:2779-2790`).
5. Проверка триггерных зон `Kind in [2..4]` для игрока
   (`ab_MainForm.pas:2791-2806`).
6. Камера, проекция, `UpdateVisuals`, звуки (`ab_MainForm.pas:2816-2940`).
7. `ab_Ship_RepelOverlaps` — только на чётных тиках
   (`ab_MainForm.pas:2940`, `ab_Ship.pas:806`).

`UpdateState` корабля (`ab_Ship.pas:573-602`):

```text
ammo_i = min(ammo_i + round(recharge_i * AmmoRechargeScale
              * (AmmoRechargeBonusScale if bonus[recharge] else 1)), max_ammo_i)
if TurnInput != 0:
    turn = clamp(TurnInput, -TurnSpeed*TurnSpeedScale, +TurnSpeed*TurnSpeedScale)
    bearing = wrap(bearing + turn)
inherited UpdateState            // TabHit: Disrupt -> SpeedScale/TurnSpeedScale
SpeedScale    *= MovementScale * bonus[speed] * bonus[slow]
TurnSpeedScale*= MovementScale * bonus[speed] * bonus[slow]
```

Тонкость: `TurnInput` клампится текущим `TurnSpeedScale` **до** того, как
`inherited UpdateState` пересчитает `TurnSpeedScale` на этот тик; то есть
поворот использует масштаб прошлого тика. Для детерминированных тестов это
нужно воспроизвести явно.

`TabHit.UpdateState` задаёт `SpeedScale/TurnSpeedScale` от `Disrupt`:
игрок 0.7/0.6, остальные 0.5/0.4, иначе 1/1 (`ab_Hit.pas:193-214`).

`Advance` базового объекта (`ab_Object.pas:254-363`):

```text
Force = 0
if Thrust != 0:
    Force += (sin(bearing), -cos(bearing)) * Thrust * MovementScale

if GravityEnabled:
    zone = nearest_enabled_gravity_zone()
    if zone:
        D = spherical_distance(ship, zone)
        Limit = 8 if (ship == player and |Velocity| > 2) else 2
        if zone.GravityStrength < 0:
            q = -min(Limit/2, |G|*Mass / (D*D + 0.1))   // отталкивание
        else:
            q =  min(Limit,   |G|*Mass / (D*D + 0.1))   // притяжение
        Force += direction(ship -> zone) * q * GravityScale

if ZoneDamageEnabled and Health > 0:
    for zone in zones with DamagePerTick != 0:
        if zone.Radius + ZoneRadius + 5 > spherical_distance(zone, ship):
            if DamagePerTick < 0: Health = min(MaxHealth, Health - DamagePerTick)
            else:                 ApplyDamage(DamagePerTick, nil, False)

Velocity += Force / Mass
speed = |Velocity|
speed = min(speed, MaxSpeed * SpeedScale)
speed = max(0, speed - remap_clamped(speed, 0, MaxSpeed,
                                     SphereLowSpeedDrag, SphereHighSpeedDrag))
travel = atan2(Velocity.X, -Velocity.Y)     // градусы от «вверх»
if ship == player:
    TurnSpeed = remap_clamped(speed, 0, MaxSpeed, PlayerSlowTurnSpeed, PlayerFastTurnSpeed)
    travel = clamp_turn_toward_bearing(travel, bearing, PlayerDriftTurnStep)
if WallCollisionEnabled:
    (speed, travel, bearing) = reflect_against_stop_lines(travel, bearing, speed)
if speed > 0:
    State = advance_state_and_travel_bearing(State, travel, speed)
    DistanceTravelled += speed
    Velocity = (sin(travel), -cos(travel)) * speed
else:
    Velocity = 0
```

Константы: `PlayerDriftTurnStep = 1.8`, `PlayerSlowTurnSpeed = 3.8`,
`PlayerFastTurnSpeed = 2.5`, `SphereLowSpeedDrag = 0.007`,
`SphereHighSpeedDrag = 0.18` (`ab_Global.pas:102-108`). `remap_clamped`
линейно интерполирует и клампит по краям (`aMyFunction.pas:737-755`).
Формулы сферического переноса — `ab_Global.pas:188-258`; дистанция —
`ab_Object.pas:140-160`.

`TabShip.Advance` после движения (`ab_Ship.pas:606-649`):

- при `Health = 0` обнуляет `Velocity` и `Thrust`;
- уменьшает положительные `BonusTicks`, лечит от `RegenerationRate` и
  артефактов-дроидов игрока, уменьшает `RevealTicks`;
- `UpdateObstacleSensors` не чаще чем раз в 4 тика
  (`ab_Ship.pas:779-799`);
- если `ArcadeTickCount and $40 = 0` и корабль внутри зоны `Kind=10`, а
  `WallCollisionEnabled`, телепортирует в ближайшую зону `Kind<=1` снаружи
  (`ab_Ship.pas:637-647`, `ab_Zone.pas:505-527`);
- `TickCounter := (TickCounter + 1) mod 10000`.

`TabShipAI.Advance` вызывает `inherited Advance`, затем при `AIEnabled`:
сбрасывает `RecentHitCount` каждые 32 тика, при необходимости меняет оружие,
валидирует цель, считает `TargetBearing`/`ReverseTargetBearing` и
`TargetPathClear` через `ab_StopLine_GetDistances`, затем вызывает
`DecideActions` (`ab_ShipAI.pas:392-436`). Важно: ИИ принимает решение уже
**после** движения этого тика, поэтому его `Thrust/TurnInput` действуют со
следующего тика. Это нативная задержка в 1 тик; порт должен либо сохранить
её, либо явно задокументировать отклонение.

## 2. Столкновения: stop-линии, зоны, стены

### 2.1 Что именно сталкивается

- **Stop-линии** — единственная статическая геометрия, от которой
  отражается корабль. Список коллизий собирается из линий с
  `Collidable=True` (`ab_StopLine.pas:390-411`); `PrepareCollision` в этой
  версии пуст (`ab_StopLine.pas:384-388`).
- **Полигоны `.map` не участвуют в геймплее.** `ab_Polygon` — только
  загрузка/видимость/отрисовка (`ab_Polygon.pas:1-46`); столкновений там нет.
  Порт может рисовать полигоны, но не должен делать их препятствиями.
- **Зоны** — круги на сфере: `Radius := Pi*SphereRadius*RadiusDegrees/180`
  (`ab_Zone.pas:172-175`). Они дают гравитацию, урон/лечение, триггеры,
  границы `Kind=10` и стены-барьеры.
- **Стены-барьеры** — это `TabWall` (`abWall.pas:10-30`), привязанные к
  зонам `Kind=5` (всегда) и `Kind=6..8` (только при наличии врагов)
  (`ab_MainForm.pas:2315-2335`). Стена имеет `CollisionRadius=40` для
  снарядов (`ab_MainForm.pas:2320`) и `ZoneRadius = Zone.Radius` для
  выталкивания (`abWall.pas:79-80`). Между связанными зонами
  (`ZoneLink.BarrierLinkMode=1`) создаются невидимые коллизионные stop-линии
  (`ab_MainForm.pas:2344-2376`, `2379-2410`).
- **Выталкивание перекрытий** — отдельный проход, не физический контакт:
  на чётных тиках объекты-`TabHit` (кроме стен) получают скорость «прочь»,
  если круги `ZoneRadius` пересеклись (`ab_Ship.pas:801-839`).

### 2.2 Отражение от stop-линий

`ab_StopLine_ReflectMovement` (`ab_StopLine.pas:413-518`):

1. Строит локальный look-at кадр вокруг корабля (`SphereCameraDistance`,
   направление на центр сферы) и проецирует туда движение и концы линий.
2. Берёт только линии, у которых оба конца впереди (`A.Z` и `B.Z` меньше
   глубины центра).
3. Отбрасывает линии, у которых расстояние от начала кадра до линии `> 11`.
4. Ищет пересечение отрезка линии с отрезком движения; параметры должны
   попадать в `[0,1]` для линии и `>=0` для движения.
5. Нормаль `N = (-dy, dx)`, отражение
   `M' = (N * (-M·N) * 2 + M) * 0.8`.
6. Возвращает `HeadingDelta = angle(M') - angle(M)`, `Speed = |M'|`;
   `UnusedResult` в этой версии всегда 0.

Порт может заменить камерный кадр на касательную плоскость в точке корабля:
в нативном коде используется только view-матрица (без перспективы), поэтому
локальная ортонормированная 2D-система даёт ту же геометрию при совпадении
соглашений осей. Порог `11` — мировая величина, его не нужно масштабировать.
После отражения `speed` теряет 20% (`*0.8`).

`ab_StopLine_GetDistances` (`ab_StopLine.pas:520-593`) нужен ИИ и
обстакл-сенсорам: в локальном кадре, повёрнутом на `Bearing`, он пускает лучи
вперёд/назад, берёт ближайшее пересечение и переводит его в длину дуги
`asin(d/SphereRadius)*SphereRadius`; при отсутствии — `1e20`.
`ab_StopLine_IsBlocked` — это `ForwardDistance < Distance` до цели
(`ab_StopLine.pas:595-604`).

### 2.3 Зоны, гравитация, урон, `Kind=10`

- Гравитация: выбирается **одна** ближайшая зона с `GravityStrength<>0`
  (`ab_Zone_FindNearestEnabled`, `ab_Zone.pas:530-561`), даже если корабль
  снаружи. Формула — обратный квадрат с клампом (см. §1.3).
- Урон/лечение: перебираются **все** зоны с `DamagePerTick<>0`, проверка
  `Zone.Radius + ZoneRadius + 5 > distance` (`ab_Object.pas:286-309`).
  Отрицательный `DamagePerTick` лечит; положительный вызывает
  `ApplyDamage(..., nil, False)` и уведомляет ИИ
  (`ab_ShipAI.pas:451-455`).
- `Kind=10`: если корабль внутри и бит `ArcadeTickCount and $40 == 0`,
  позиция заменяется на центр ближайшей зоны `Kind<=1`, лежащей снаружи
  (`ab_Ship.pas:637-647`, `ab_Zone.pas:505-527`). Это не плавное
  выталкивание, а телепорт.
- Триггеры перехода — `Kind in [2..4]`: если игрок внутри, главный цикл
  запускает переход карты / выход из боя (`ab_MainForm.pas:2791-2806`).
- `Kind=5` и `Kind=6..8` — стены. Урон стене (`TabHit.ApplyDamage`) при
  смерти отключает связанные stop-линии и обнуляет
  `Zone.DamagePerTick/GravityStrength` (`abWall.pas:97-136`).

### 2.4 Модель столкновений для порта

Рекомендуемая точность:

| Элемент | Порт | Точность |
|---|---|---|
| Сферическое движение | точные формулы `ab_Global` | точная |
| Дистанция | `R*acos(...)` | точная |
| Stop-линия: отражение | касательная 2D-плоскость, тот же порог 11 и `*0.8` | приближение |
| Stop-линия: дистанции | пересечение луча с отрезком в касательной плоскости | приближение |
| Зоны | точные проверки по сферической дистанции | точная |
| Стены | здоровье + отключение линий + `ZoneRadius` | точная, кроме визуала |
| Полигоны | только рендер | не коллизия |
| Перекрытия | импульс скорости на чётных тиках | как в нативе |
| Свип (tunneling) | отсутствует в нативе | сохранить дискретность |

Снаряды летят до 100 units/tick (`ab_W01.pas:36`) при радиусе 1–5, поэтому
нативный `FindCollision` может «проскакивать» цели. Это не баг порта, а
свойство оригинала; свип можно добавить только как явную опцию/отклонение.

## 3. Оружие, снаряды и попадания

### 3.1 `TabWeapon`

Запись `TabWeapon` — 0x30 байт (`ab_W.pas:11-23`): `Kind` (0..17),
`ItemType` (50..67), `SlotData`, `Ammo`, `MaxAmmo`, `RechargePerTick`,
`AmmoCost`, `LastFireTick`, `FireIntervalTicks`, `Damage`, `Range`.
Инициализация — `ab_Weapon_Initialize` (`ab_W.pas:44-266`).
Сводка (Kind/ItemType, урон, дальность, интервал, стоимость, перезарядка):

| Kind | Item | Dmg | Range | Interval | Cost | Recharge |
|---:|---:|---:|---:|---:|---:|---:|
| 0 | 50 | 4 | 600 | 8 | 100 | 3 |
| 1 | 51 | 5 | 400 | 5 | 100 | 2 |
| 2 | 52 | 12 | 900 | 30 | 200 | 2 |
| 3 | 53 | 15 | 500 | 30 | 200 | 2 |
| 4 | 54 | 1400/7×7 | 500 | 30 | 300 | 2 |
| 5 | 55 | 2 | 300 | 2 | 25 | 2 |
| 6 | 56 | 15 | 700 | 10 | 100 | 1 |
| 7 | 57 | 50 | 500 | 10 | 300 | 2 |
| 8 | 58 | 35 | 900 | 20 | 250 | 1 |
| 9 | 59 | 80 | 900 | 30 | 500 | 2 |
| 10 | 60 | 80 | 1100 | 30 | 500 | 3 |
| 11 | 61 | 100×2 | 500 | 50 | 500 | 2 |
| 12 | 62 | 80×3 | 450 | 40 | 400 | 2 |
| 13 | 63 | 80×24 (15°) | 2000 | 50 | 7000 | 10 |
| 14 | 64 | 100×8 (45°) | 1000 | 60 | 9000 | 10 |
| 15 | 65 | 30 | 900 | 20 | 250 | 1 |
| 16 | 66 | 14 | 900 | 10 | 150 | 2 |
| 17 | 67 | 20 | 150 | 20 | 200 | 2 |

`Ammo/MaxAmmo = 1000` везде, кроме Kind 13/14 — 10000
(`ab_W.pas:44-266`). Диапазоны оружия в `Range` — те же arc units, что и
дистанции; `CanFireWeapon` проверяет `AmmoCost <= Ammo` и
`ArcadeTickCount - LastFireTick >= FireIntervalTicks`
(`ab_Ship.pas:532-540`).

### 3.2 Путь выстрела

`FirePrimary/FireSecondary` (`ab_Ship.pas:390-485`):

- проверяют `Health>0`, `WeaponCount>0`, отсутствие `weaponLock`;
- у игрока — задержку смены оружия (`WeaponSwitchDelayMs div 20`);
- `CanFireWeapon`;
- выставляют `RevealTicks`, `Last*Weapon`, `Last*FireTick`,
  `Weapons[...].LastFireTick`;
- списывают `AmmoCost` (кроме ammo-mod игрока);
- считают `DamageScale = WeaponDamageScale * (WeaponDamageBonusScale if
  bonus[damage])`;
- вызывают `ab_Weapon_Fire`;
- при нехватке патронов автоматически выбирают другой слот
  (`ab_Ship.pas:390-435`, `438-484`).

`ab_Weapon_Fire` (`ab_W.pas:267-481`) — диспетчер по `Kind`: создаёт
`TabW01..TabW18`, добавляет в мир и вызывает `Launch` с множителями
(например, Kind 4 — 7 снарядов с боковым смещением, Kind 13 — 24 снаряда по
15°, Kind 14 — 8 по 45°). Звук — `ArcadeWeaponFirstSounds`, без влияния на
геймплей.

### 3.3 Снаряды

Каждый `TabWxx` — `TabObject` (`Collidable=False`, `CollisionRadius` 1 или 5),
`Launch` копирует `State` и `Velocity` владельца, ставит `SourceObject`,
`Damage`, абсолютный `ExpireTick`, при необходимости сдвигает позицию вбок
через `AdvanceSphericalBearingState` (`ab_W01.pas:68-90`).

Типовой `Advance` (`ab_W01.pas:92-128`, `ab_W03.pas:99-116`,
`ab_W06.pas:84-115`):

1. `inherited Advance` — то же движение, что у корабля (но без ИИ, часто с
   `GravityEnabled=False`, `WallCollisionEnabled=False`);
2. `FindCollision`, игнорируя `SourceObject`;
3. при попадании — `Collision.ApplyDamage(Damage, SourceObject, False)`
   (у W05 — `Disrupt=True`, `ab_W05.pas:103-105`);
4. переход в «взрыв»/удаление по таймеру или по окончании анимации.
   В порту без ассетов заменить на `explosion_ticks`, затем удаление.

Поведенческие семейства (по `ab_W*.pas`):

| Kind | Класс | Поведение |
|---:|---|---|
| 0 | `TabW01` | самонаведение на ближайшего врага, `TurnSpeed=4`, 30 тиков |
| 1 | `TabW02` | фазы: разгон 25 тиков, затем неподвижная/медленная мина |
| 2 | `TabW03` | прямое движение, при попадании замедляет цель и взрывается |
| 3 | `TabW04` | фазовый кластер, дочерние снаряды |
| 4 | `TabW05` | 7 снарядов с боковым смещением, `Disrupt=True` |
| 5 | `TabW06` | самонаведение `TurnSpeed=10` |
| 6 | `TabW07` | самонаведение с торможением после 400 units |
| 7 | `TabW08` | кластер из дочерних W08 |
| 8 | `TabW09` | фазы, дочерние снаряды |
| 9 | `TabW10` | самонаведение, `TurnSpeed` зависит от скорости |
| 10 | `TabW11` | два снаряда (0° и 180°) |
| 11 | `TabW12` | три снаряда |
| 12 | `TabW13` | кластер/фазы |
| 13 | `TabW14` | 24 радиальных снаряда, полёт до половины окружности |
| 14 | `TabW15` | 8 радиальных, случайный дрейф, затем самонаведение |
| 15 | `TabW16` | фазы/дочерние |
| 16 | `TabW17` | пара связанных снарядов |
| 17 | `TabW18` | короткодистанционный, корректирует курс соседей |

Точные формулы и тайминги — в соответствующих `ab_W01.pas`…`ab_W18.pas`; для
плана достаточно зафиксировать, что все они используют общий
`TabObject.Advance` + `FindCollision` и различаются фазовой машиной.

### 3.4 Обнаружение попаданий

`FindCollision` (`ab_Object.pas:218-236`): только на чётных тиках
(`ArcadeTickCount and 1 = 0`), перебирает мир и возвращает первый объект с
`CollidesWith`. `CollidesWith` (`ab_Object.pas:196-216`):

```text
if r1 <= 0 or r2 <= 0: false
if not collidable1 and not collidable2: false
if target is TabHit and target.Health <= 0: false
return r1 + r2 >= distance_on_sphere(a, b)
```

Попадание — дискретное, без свипа и без проверки stop-линий. Стена — тоже
`TabHit`, поэтому снаряд может попасть в неё напрямую. Снаряды между собой
не сталкиваются (`Collidable=False` у обоих).

`TabHit.ApplyDamage` (`ab_Hit.pas:78-190`):

- дружественный урон: если источник — корабль, а цель не в его `Enemies`,
  урон делится на 4 (`ab_Hit.pas:88-92`);
- `Disrupt=True` (W05) не снимает `Amount`, а снимает 2 HP и продлевает
  `DisruptUntilTick` на `Amount` (кламп 350 для игрока)
  (`ab_Hit.pas:101-111`);
- смерть помечает объект `DeletionPending` после эффектов; в headless-порту
  нужно удалять сразу или через короткий `death_ticks`.

### 3.5 Что портировать первым

1. `TabWeapon` + таблицу `ab_Weapon_Initialize` + `CanFireWeapon` +
   `FirePrimary/FireSecondary` (без визуала).
2. Общий `Projectile` с полями `damage`, `source`, `expire_tick`,
   `max_speed`, `turn_speed`, `explode_ticks`.
3. Kind 0 (`TabW01`) как прямой/самонаводящийся базовый случай.
4. Kind 2 (`TabW03`) и Kind 5 (`TabW06`) — проверка взрыва/замедления и
   более сильного самонаведения.
5. Kind 4/11/12/13/14 — веерные/множественные выстрелы (после стабилизации
   базового снаряда).
6. Kind 1/3/7/8/9/10/15/16/17 — фазовые и кластерные, в A7 или отдельным
   срезом, потому что требуют дочерних снарядов и точных таймингов.

## 4. ИИ и цели: минимально жизнеспособный путь

### 4.1 Входные точки

- `TabShipAI.UpdateState` — обновляет `CurrentZone`, `InsideCurrentZone`,
  `HeadingInsideCurrentZone` (`ab_ShipAI.pas:379-390`).
- `TabShipAI.Advance` — после движения: сброс `RecentHitCount`, смена
  оружия, выбор/валидация цели, `TargetBearing`, `TargetPathClear`,
  `DecideActions` (`ab_ShipAI.pas:392-436`).
- `DecideActions` (`ab_ShipAI.pas:472-657`) — маршрут, боевой манёвр по
  очкам (`ScoreApproach`, `ScoreCloseEvasion`, `ScoreFlanking`,
  `ScoreReverseTurn`, `ScoreReverseFollowing`), уклонение, бонусы,
  повреждённые зоны, стрельба.
- `FollowDirectDestination` (`ab_ShipAI.pas:678-688`) — минимальное
  управление: `SetTurnInput(DeltaBearing)`; если `|Delta|<45`,
  `Thrust = remap(|Delta|, 0, 45, 2.5, 0)`, иначе `StopThrust`.
- `AvoidImmediateObstacle` (`ab_ShipAI.pas:690-698`) — если `Thrust>0` и
  `ObstacleLevels[0/1/7] >= 3`, повернуть на ±100 в сторону с меньшим
  уровнем.
- `SetDirectDestination`/`SetRoute`/`FollowRoute` — маршрутизация по зонам и
  проверка `IsBlocked` (`ab_ShipAI.pas:661-761`).
- Стрельба в `DecideActions`: по каждому врагу, если `|BearingDelta|<5`,
  с исключениями для Kind 1/2/6/8 при `Thrust>1.25` или повороте; Kind
  12/13/14/17 имеют спец-условия (`ab_ShipAI.pas:632-656`).

### 4.2 MVP

Для первого играбельного боя достаточно:

1. Списки врагов: при входе в пространство игрок и ИИ добавляют друг друга
   (`ab_MainForm.pas:2267-2268`); в бою «все против всех» — по
   `Team`/графу (`ab_MainForm.pas:2269-2280`).
2. Каждый тик: цель = ближайший живой враг, не невидимый без `RevealTicks`
   (`ab_Ship.pas:277-300`, `ab_ShipAI.pas:416-419`).
3. Если путь до цели свободен (`TargetPathClear`), идти к ней
   `FollowDirectDestination`; иначе `FollowRoute`/обход.
4. `AvoidImmediateObstacle` по трём передним сенсорам.
5. Стрелять при `|BearingDelta|<5` и выполненных условиях оружия.
6. Не реализовывать точные `Score*`-формулы — заменить на «approach по
   умолчанию + close-evasion при дистанции < N». Полные пять манёвров,
   бонусы, retreat, damaged-zone avoidance — A7.

### 4.3 Цели и население

- Игрок спавнится в случайной зоне `Kind=1`, иначе `Kind=0`
  (`ab_MainForm.pas:2295-2301`); враги — в `Kind=0`
  (`ab_MainForm.pas:2302-2305`). Позиция — `ab_Zone_RandomPosition`
  (`ab_Zone.pas:463-468`).
- Население `TabSpace.PopulateObjects` зависит от `Danger`, числа убийств,
  техуровня и богатства; количество врагов 0…5, оружие 1…5, здоровье/скорость
  масштабируются (`ab_Space.pas:174-278`). Для MVP можно взять
  фиксированное число врагов и параметры из таблицы, без кампанийных
  множителей.
- Победа: при уничтожении последнего ИИ-врага игрока `TabShip.Destroy`
  останавливает игрока, ставит `ArcadeEnemiesDefeated`, срезает здоровье
  стен до 20 и показывает победу (`ab_Ship.pas:157-181`).
- Переход: игрок в зоне `Kind in [2..4]` — переход карты или выход из боя
  (`ab_MainForm.pas:2791-2806`).
- Стены и триггеры появляются в `EnterCurrentSpace` по зонам/связям
  (`ab_MainForm.pas:2315-2411`).

## 5. Фазы A5/A6/A7

### A5 — корабль, движение, stop-линии, каркас цикла

**Scope**

- Перенести сферическую математику `ab_Global.pas:188-303` и
  `RemapClamped/WrapHeadingDegrees/HeadingDifferenceDegrees` в
  `srhd::game::arcade`.
- Ввести `Object/Hit/Ship` с полями §1.1, список объектов с сохранением
  порядка вставки, фиксированный `tick=20ms`, `ArcadeTickCount`.
- Реализовать `Ship::update_state` и `Object::advance` §1.3, включая
  drag, кламп скорости, игровой дрейф, гравитацию/урон зон (зонные формулы
  можно включить сразу — они не зависят от оружия), `UpdateObstacleSensors`.
- Построить `StopLineIndex` из `ArcadeMap.lines` (только `collidable`),
  реализовать `reflect_movement`, `get_distances`, `is_blocked`.
- Реализовать `repel_overlaps` на чётных тиках.
- Создать игрока из зоны `Kind=1/0`, каркас `World::step(input)` с порядком
  §1.3. ИИ пока без манёвров: `Thrust=0`, цель не выбирается. Оружие не
  стреляет.
- Рендер: только маркеры кораблей/линий через существующий слайс; никакой
  зависимости `srhd_game_arcade` от UI/рендера.

**Тесты (детерминированные)**

- Юнит-тесты сферической математики: перенос на 90°/180°, дистанция,
  `wrap`, `remap`, отрицательное расстояние.
- Ускорение: `Thrust=2.5`, `Mass=10` → `Δv=0.25`; сброс тяги → drag;
  кламп `MaxSpeed`; проверка `Velocity`/`DistanceTravelled`.
- Поворот: `TurnInput=100` клампится в `TurnSpeed*TurnSpeedScale`;
  игровой дрейф 1.8°; `TurnSpeed` игрока 3.8→2.5 по скорости.
- Stop-линия: синтетическая линия перед кораблём; после `Advance` корабль
  не пересёк линию, скорость уменьшилась примерно на 20%.
- `get_distances`: луч вперёд/назад, отсутствие линии → `1e20`.
- Детерминизм: один и тот же seed/inputs → одинаковая последовательность
  позиций; проверка порядка «UpdateState всех, затем Advance всех».
- Отсутствие NaN на 10 000 тиков при случайных входах.

### A6 — оружие, снаряды, урон, зоны/барьеры, триггеры

**Scope**

- `Weapon` + таблица `ab_Weapon_Initialize`; `CanFireWeapon`,
  `FirePrimary/FireSecondary`, авто-смена слота, ammo/recharge.
- Общий `Projectile` + поведенческие пресеты Kind 0,2,5; затем веерные
  4/11/12/13/14. Дочерние/фазовые — по возможности.
- `FindCollision`/`CollidesWith` с чётностью тика; `ApplyDamage`
  (дружественный урон /4, `Disrupt`, смерть, `DeletionPending`).
- Зоны: `FindNearestEnabled`, `FindContainingOrNearest`,
  `FindNearestOutside`, `IsInsideKind10`, `RandomPosition`; урон/лечение;
  `Kind=10` телепорт.
- Стены: `Wall` из зон `Kind=5/6..8`, `BarrierHealth`, связи
  `BarrierLinkMode=1` → stop-линии, отключение линий при смерти, обнуление
  эффектов зоны.
- Триггеры `Kind=2..4`: флаг перехода/выхода, без UI-анимации.

**Тесты**

- Точное соответствие таблицы оружия (все 18 Kind: damage/range/interval/
  cost/recharge/ammo).
- Один выстрел: расход патронов, `LastFireTick`, интервал, блокировка
  `weaponLock`, авто-смена при нехватке.
- Снаряд Kind 0: спавн, движение, `ExpireTick`, попадание, урон, удаление.
- Kind 2: замедление цели и взрыв; Kind 5: `Disrupt`, продление
  `DisruptUntilTick`, −2 HP.
- Дружественный урон /4; попадание в стену; попадание в мёртвую цель
  невозможно.
- Зона гравитации: притяжение/отталкивание, кламп, выбор ближайшей зоны.
- Зона урона: положительный/отрицательный `DamagePerTick`, порог
  `Radius+ZoneRadius+5`.
- `Kind=10`: телепорт только при `tick & 0x40 == 0` и `WallCollisionEnabled`.
- Стена: смерть → связанная stop-линия больше не отражает; зона теряет
  гравитацию/урон.
- Триггер: игрок в `Kind=2..4` → флаг перехода.

### A7 — ИИ, население, цели, победа/переход, интеграция

**Scope**

- ИИ: `UpdateState/Advance/DecideActions`, цель, `FollowDirectDestination`,
  `AvoidImmediateObstacle`, `FollowRoute`, затем полные пять манёвров и
  `Score*`.
- `PopulateObjects`: количество/параметры врагов от `Danger/Seed` (упрощённо,
  без кампанийных множителей); вражеские списки.
- Победа/поражение: удаление последнего врага, `ArcadeEnemiesDefeated`,
  срез здоровья стен, флаг победы; поражение игрока.
- Переходы `Kind=2..4`, карта/следующее пространство (минимум — флаг и
  повторный спавн).
- Интеграция в слайс: `World::step` вызывается из `TimerTakt`-аналога;
  рендер берёт снимок состояний, не живой мир.
- Рендер-адаптер: маркеры/спрайты при наличии ассетов; без ассетов —
  цветные примитивы.
- Бонусы/предметы `TabItem` — только если есть модель предмета; иначе
  отложить.

**Тесты**

- Детерминированный replay: 1000 тиков фиксированного боя, тот же seed →
  хеш состояния (позиции/здоровье/тик).
- ИИ не проходит сквозь stop-линию за N тиков; при застрявании срабатывает
  `AvoidImmediateObstacle`.
- Цель выбирается как ближайший живой враг; мёртвая/невидимая цель
  сбрасывается.
- Победа при уничтожении всех ИИ; поражение при `Health=0`.
- Триггер перехода срабатывает ровно один раз.
- Население: для фиксированного seed — ожидаемое число врагов и суммарное
  здоровье.
- Производительность: 100 объектов, 10 000 тиков — без аллокаций в горячем
  цикле (кроме спавна/удаления).

### Что не моделируется без ассетов/данных

- GAI-спрайты кораблей, `TShip2SE` (хвосты), `TRuinsSE`, `WorldImage`,
  взрывы/хиты (`Bm.AB.*`, `Bm.Weapon.*`), offscreen-маркеры и подписи.
- Палитра/варианты цветов карты, `.opt`-видимость, анимационные кадры.
- Звуки `Sound.ab_*`, музыка, `ArcadeWeaponLoopSounds`.
- Кампанийные данные: `GetPlayer`, корпус/вес/здоровье, оружие из
  оборудования, сложность `GalaxyDifficultyTuning`, артефакты, ammo-mod,
  god-mod, награды, достижения.
- Keller-энкаунтер, скриптовые/дырные энкаунтеры, диалоги, `TabItem` и
  груз, маршруты пространств и `TabSpace.Populate*`.
- Нативное сглаживание визуала/камеры (`SphereProjectionMatrix`,
  `UpdateVisuals`) не влияет на геймплейную логику и не должно попадать в
  детерминированный мир.

## 6. Предложение по файлам и интерфейсам

Стиль — существующий `srhd::game::arcade`, snake_case, `noexcept` для
математики, комментарии с `file:line`. Ядро остаётся headless: без GAI,
UI, `okgf`, `srhd_game_space` (или с минимальной зависимостью только на
`space/point.hpp`, если решено переиспользовать `PointF`).

Добавить в `port/cpp` (не в этом срезе):

| Файл | Содержимое |
|---|---|
| `include/srhd/game/arcade/sphere.hpp` + `src/game/arcade/sphere.cpp` | `Vec2`, `SphericalState`, `wrap_heading_degrees`, `heading_difference_degrees`, `remap_clamped`, `advance_spherical_*`, `compute_spherical_*`, `distance_on_sphere` |
| `include/srhd/game/arcade/object.hpp` + `src/game/arcade/object.cpp` | `ObjectId`, `ObjectKind`, `Object`, `HitObject`, RNG `RandomRange`, `advance_object` |
| `include/srhd/game/arcade/ship.hpp` + `src/game/arcade/ship.cpp` | `Ship`, `Weapon`, `Ship::update_state`, `Ship::advance`, `fire_primary/secondary`, `can_fire_weapon`, `update_obstacle_sensors` |
| `include/srhd/game/arcade/ship_ai.hpp` + `src/game/arcade/ship_ai.cpp` | `ShipAi`, `decide_actions`, `follow_direct_destination`, `avoid_immediate_obstacle`, `follow_route`, `score_*` |
| `include/srhd/game/arcade/collision.hpp` + `src/game/arcade/collision.cpp` | `StopLineIndex`, `build_collision_lines`, `reflect_movement`, `get_distances`, `is_blocked`, `collides_with`, `find_collision` |
| `include/srhd/game/arcade/zone.hpp` + `src/game/arcade/zone.cpp` | `ZoneRuntime`, `Wall`, `find_nearest_enabled`, `find_nearest_outside`, `is_inside_kind10`, `random_position`, `bind_wall`, `apply_wall_damage` |
| `include/srhd/game/arcade/weapon.hpp` + `src/game/arcade/weapon.cpp` | `WeaponSpec`, `initialize_weapon(ItemType)`, `fire_weapon`, `Projectile`, фазы W01..W18 |
| `include/srhd/game/arcade/world.hpp` + `src/game/arcade/world.cpp` | `World` (map, zones, stop lines, objects, tick, seed), `step(InputState)`, `spawn_player`, `populate`, `victory/transition` |
| `tests/game/arcade/ship_physics_tests.cpp` | A5 |
| `tests/game/arcade/collision_tests.cpp` | A5/A6 |
| `tests/game/arcade/weapon_tests.cpp` | A6 |
| `tests/game/arcade/zone_tests.cpp` | A6 |
| `tests/game/arcade/ai_tests.cpp` | A7 |
| `tests/game/arcade/loop_tests.cpp` | A5/A7 (детерминированный replay) |

Эскиз структур/сигнатур:

```cpp
namespace srhd::game::arcade {

using ObjectId = std::uint32_t;

struct SphericalState {
  double longitude_deg = 0.0;
  double polar_deg = 0.0;
  double bearing_deg = 0.0;
};

struct Vec2 { float x = 0.0f; float y = 0.0f; };  // TPointF, Single

struct Object {
  ObjectId id = 0;
  ObjectKind kind = ObjectKind::kObject;
  SphericalState state;
  double mass = 10.0;
  double thrust = 0.0;
  Vec2 velocity;
  double max_speed = 5.0;
  double speed_scale = 1.0;
  double distance_travelled = 0.0;
  double collision_radius = 0.0;
  double zone_radius = 0.0;
  bool collidable = true;
  bool wall_collision_enabled = false;
  bool gravity_enabled = false;
  bool zone_damage_enabled = false;
  bool active = true;
  ObjectId source_object = 0;
  std::uint32_t random_state = 0;
  double movement_scale = 1.0;
  double gravity_scale = 1.0;
  double regeneration_rate = 0.0;
  double damage_taken_scale = 1.0;
  double weapon_damage_scale = 1.0;
  double ammo_recharge_scale = 1.0;
  int health = 200;
  int max_health = 200;
  int disrupt_until_tick = 0;
};

struct Weapon {
  std::uint8_t kind = 0;
  std::uint8_t item_type = 0;
  std::uint32_t slot_data = 0;
  int ammo = 0, max_ammo = 0, recharge_per_tick = 0, ammo_cost = 0;
  int last_fire_tick = 0, fire_interval_ticks = 0, damage = 0;
  double range = 0.0;
};

struct Ship : Object {
  double turn_speed = 2.0;
  double turn_input = 0.0;
  double turn_speed_scale = 1.0;
  std::array<Weapon, 5> weapons{};
  int weapon_count = 0;
  int primary_weapon = -1, secondary_weapon = -1;
  int last_primary_fire_tick = 0, last_secondary_fire_tick = 0;
  std::array<int, 8> bonus_ticks{};
  int reveal_ticks = 0;
  double outer_avoidance_distance = 30.0;
  double middle_avoidance_distance = 30.0;
  double inner_avoidance_distance = 30.0;
  int next_obstacle_scan_tick = 0;
  std::array<double, 8> obstacle_distances{};
  std::array<int, 8> obstacle_levels{};
  int tick_counter = 0;
};

struct InputState {
  bool thrust = false, reverse = false, brake = false;
  bool turn_left = false, turn_right = false;
  bool fire_primary = false, fire_secondary = false;
};

class World {
 public:
  World(const ArcadeMap& map, std::uint32_t seed);
  void step(const InputState& input);
  // ... observers for render/tests: objects(), tick(), player_id()
};

} // namespace srhd::game::arcade
```

Соглашения:

- Идентификаторы вместо сырых указателей: нативный `SourceObject` и списки
  `Enemies` нельзя переносить как владеющие указатели; используйте
  `ObjectId` + поиск/индекс, либо `std::vector` с индексами и отдельным
  `alive`-флагом.
- Порядок объектов — порядок вставки; удаление — сдвиг/`erase` в конце
  `step`, как в `ab_MainForm.pas:2779-2790`.
- `World::step` — единственная точка недетерминизма (RNG/время); всё
  остальное чистое. `ArcadeTickCount` — поле мира, а не глобал.
- Рендер-адаптер в слайсе читает снимок (`state`, `health`, `kind`), а не
  вызывает `UpdateVisuals` из ядра. Это позволяет тестировать `step()` без
  GAI и сохранить текущий CPU-рендер.
- CMake: добавить новые `.cpp` в `srhd_game_arcade` и отдельные
  `arcade_*_tests` по образцу `arcade_map_tests`
  (`port/cpp/CMakeLists.txt:429-432`).

## Открытые вопросы

1. **Метки A5/A6/A7.** В `docs/agent-execution-plan.md` A5–A7 — это
   `.pkg`/okgf/атрибуция. Нужно подтвердить, что аркадные фазы называются
   так же, или переименовать (например, G5/G6/G7), чтобы не ломать
   существующие ссылки.
2. **Точность FP.** Цель — побитовое совпадение с нативом или допуск
   `1e-3…1e-4`? `Velocity` — `Single`, `State` — `Double`; без фиксации
   этого золотые тесты будут хрупкими.
3. **Задержка ИИ.** Сохранять нативную задержку в 1 тик (решение после
   движения) или принимать решение до `Advance` для более отзывчивого
   управления? Первое — fidelity, второе — удобство.
4. **Геометрия stop-линий.** Делать точный камерный кадр
   `ab_StopLine_ReflectMovement` или касательную аппроксимацию? Нужно
   проверить на реальном `2Stars.map`, что порог 11 и знаки осей совпадают.
5. **`Tick and $40` для `Kind=10`.** Это действительно бит 6 (64 тика
   «включено», 64 «выключено»), а не `mod 64`? Поведение выглядит странным;
   перед портом стоит подтвердить по дизассемблеру/нативу.
6. **Перекрытия.** Оставлять нативный импульс «прочь» после движения или
   добавить позиционное расталкивание? Первое сохраняет возможные
   пересечения, второе устойчивее, но меняет ощущение.
7. **Полигоны.** Подтвердить, что они остаются только декором; если в
   будущих картах нужны коллизии, это отдельный формат/срез.
8. **Состав A6.** Ограничиться Kind 0/2/5 + веерными 4/11/12/13/14 или
   сразу все 18? Полные 18 требуют дочерних снарядов и фазовых таймеров.
9. **Ассеты.** Чем заменять корабли/снаряды до извлечения GAI: цветные
   маркеры, процедурные примитивы или заглушки-спрайты? Это влияет на
   критерии приёмки слайса.
10. **Кампанийный профиль.** Откуда в слайсе брать `MaxSpeed/TurnSpeed/
    Health/Weapons` игрока и врагов: фиксированный тестовый профиль,
    `GetPlayer`-подобная структура или таблицы `ab_Space`? Без этого A5–A7
    будут тестировать только синтетику.
