# A6 — аркада: оружие, снаряды, попадания и урон (первый срез)

Проектировочный документ, не срез: файлы `port/cpp` не менялись. Исследование по
`SRHDW-release-2025-10-13/source/arcade` (`ab_W.pas`, `ab_W01.pas`,
`ab_W02.pas`, `ab_W03.pas`, `ab_W05.pas`, `ab_Object.pas`, `ab_Hit.pas`,
`ab_Ship.pas`, `ab_ShipAI.pas`, `ab_MainForm.pas`, `ab_Global.pas`) против
существующего порта:

- `port/cpp/include/srhd/game/arcade/world.hpp:9-52` — `WorldConfig`, `Ship`,
  `World::step`;
- `port/cpp/src/game/arcade/world.cpp:14-87` — `update_state`, `advance`,
  `step`;
- `port/cpp/include/srhd/game/arcade/sph.hpp` — сферическая математика;
- `port/cpp/include/srhd/game/arcade/map.hpp:8-70` — модель `.map`;
- библиотека `srhd_game_arcade` (`port/cpp/CMakeLists.txt:252-259`).

Обозначения: `ab_W.pas:11` — строка Pascal; `world.hpp:18` — строка порта.
Углы — градусы; позиция — `longitude/polar`, курс (`bearing`) — по часовой
стрелке от «вверх»; дистанции и скорость — arc units, один тик — 20 мс
(`ab_MainForm.pas:590`). `SphereRadius` по умолчанию 1000
(`ab_Global.pas:95`).

> Терминологическая оговорка: в `docs/agent-execution-plan.md` метка A6 занята
> вендорингом `okgf`. Здесь A6 — очередь аркадного оружия (как в
> `docs/a5-arcade-world-status.md:20-24`). При сведении планов метки нужно
> развести.

## 1. Модель оружия и выстрел

### 1.1 `TabWeapon`

Запись 0x30 байт (`ab_W.pas:11-23`):

| Поле | Тип | Смысл | Строка |
|---|---|---|---|
| `Kind` | `Byte` | тип аркады 0..17 | `ab_W.pas:12` |
| `ItemType` | `Byte` | кампанийный тип 50..67 | `ab_W.pas:13` |
| `SlotData` | `Cardinal` | слот + флаг вторичного огня | `ab_W.pas:14` |
| `Ammo` | `Integer` | текущий запас (не «патроны» в штуках) | `ab_W.pas:15` |
| `MaxAmmo` | `Integer` | предел запаса | `ab_W.pas:16` |
| `RechargePerTick` | `Integer` | восстановление запаса за тик | `ab_W.pas:17` |
| `AmmoCost` | `Integer` | стоимость выстрела | `ab_W.pas:18` |
| `LastFireTick` | `Integer` | абсолютный тик последнего выстрела | `ab_W.pas:19` |
| `FireIntervalTicks` | `Integer` | минимальный интервал, тики | `ab_W.pas:20` |
| `Damage` | `Integer` | базовый урон | `ab_W.pas:21` |
| `Range` | `Double` | дальность для ИИ, arc units | `ab_W.pas:22` |

`Kind = ItemType - 50`, `ItemType 50..67` — это `t_Weapon1..t_Weapon18`
(`aConst.pas:597-614`); `AddWeapon(Kind)` вызывает
`ab_Weapon_Initialize(..., Kind + 50)` (`ab_Ship.pas:561-568`).
`SlotData` — это `TEquipment.AssignedSlotData`: младшие 7 бит — индекс слота,
бит `$80` — вторичная группа (`aItem.pas:11-12`).

### 1.2 Слоты и выбор группы

У корабля до 5 слотов: `WeaponCount`, `Weapons[0..4]`, `PrimaryWeapon`,
`SecondaryWeapon`, `LastPrimaryWeapon`, `LastPrimaryFireTick`,
`LastSecondaryWeapon`, `LastSecondaryFireTick`, `BonusTicks[0..7]`
(`ab_Ship.pas:20-29`). Группа определяется битом `$80` в `SlotData`:
`EquipmentSecondaryFireFlag = $80` (`aItem.pas:12`).

- Игрок: `SelectWeapon` маршрутизирует слот в `PrimaryWeapon` или
  `SecondaryWeapon` по этому биту (`ab_Ship.pas:511-529`);
  `NormalizeWeaponSelection` выбирает первый primary и первый secondary
  (`ab_MainForm.pas:1468-1498`).
- ИИ: `SelectWeapon` меняет только `PrimaryWeapon`, флаг не учитывает
  (`ab_Ship.pas:527`); ИИ дополнительно может стрелять из
  `SecondaryWeapon` (`ab_ShipAI.pas:638-653`).

### 1.3 Таблица `ab_Weapon_Initialize`

Полная таблица типов (`ab_W.pas:44-265`); урон — базовое поле `Damage`, для
вееров указан множитель на снаряд.

| Kind | Item | Dmg | Range | Interval | Cost | Recharge | Ammo/Max | Строки |
|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 0 | 50 | 4 | 600 | 8 | 100 | 3 | 1000 | `ab_W.pas:47-58` |
| 1 | 51 | 5 | 400 | 5 | 100 | 2 | 1000 | `ab_W.pas:59-70` |
| 2 | 52 | 12 | 900 | 30 | 200 | 2 | 1000 | `ab_W.pas:71-82` |
| 3 | 53 | 15 | 500 | 30 | 200 | 2 | 1000 | `ab_W.pas:83-94` |
| 4 | 54 | 1400 (÷7 ×7) | 500 | 30 | 300 | 2 | 1000 | `ab_W.pas:95-106` |
| 5 | 55 | 2 | 300 | 2 | 25 | 2 | 1000 | `ab_W.pas:107-118` |
| 6 | 56 | 15 | 700 | 10 | 100 | 1 | 1000 | `ab_W.pas:119-130` |
| 7 | 57 | 50 | 500 | 10 | 300 | 2 | 1000 | `ab_W.pas:131-142` |
| 8 | 58 | 35 | 900 | 20 | 250 | 1 | 1000 | `ab_W.pas:143-154` |
| 9 | 59 | 80 | 900 | 30 | 500 | 2 | 1000 | `ab_W.pas:155-166` |
| 10 | 60 | 80 | 1100 | 30 | 500 | 3 | 1000 | `ab_W.pas:167-178` |
| 11 | 61 | 200 (÷2 ×2) | 500 | 50 | 500 | 2 | 1000 | `ab_W.pas:179-190` |
| 12 | 62 | 80 (×3) | 450 | 40 | 400 | 2 | 1000 | `ab_W.pas:191-202` |
| 13 | 63 | 80 (×24) | 2000 | 50 | 7000 | 10 | 10000 | `ab_W.pas:203-214` |
| 14 | 64 | 100 (×8) | 1000 | 60 | 9000 | 10 | 10000 | `ab_W.pas:215-226` |
| 15 | 65 | 30 | 900 | 20 | 250 | 1 | 1000 | `ab_W.pas:227-238` |
| 16 | 66 | 14 | 900 | 10 | 150 | 2 | 1000 | `ab_W.pas:239-250` |
| 17 | 67 | 20 | 150 | 20 | 200 | 2 | 1000 | `ab_W.pas:251-262` |

`AmmoCost` — это расход «энергии», а не число выстрелов: например Kind 0
тратит 100 из 1000 и восстанавливает 3/тик, поэтому интервал 8 тиков
ограничивает темп только при наличии запаса. Скриптовые встречи могут
предварительно умножить `Weapon.Damage` на `DamageScalePercent`
(`ab_Space.pas:438`), а не на лету.

### 1.4 Порядок тика

`TimerTakt` (`ab_MainForm.pas:2743-2790`):

1. `Inc(ArcadeTickCount)` — `ab_MainForm.pas:2743`;
2. ввод игрока, включая `FirePrimary` / `FireSecondary` —
   `ab_MainForm.pas:2764-2766`;
3. `UpdateState` всех объектов — `ab_MainForm.pas:2772-2776`;
4. `Advance` всех объектов и удаление `DeletionPending` —
   `ab_MainForm.pas:2779-2790`.

Следствие: выстрел происходит **до** `UpdateState/Advance` текущего тика.
Снаряд добавляется в конец списка (`ab_Object_Add`, `ab_Object.pas:397-405`),
поэтому в этом же тике получает `Advance` и делает первый шаг. Он копирует
`State`/`Velocity` владельца на момент выстрела, то есть до поворота и тяги
текущего тика.

### 1.5 `FirePrimary` / `FireSecondary`

`FirePrimary` (`ab_Ship.pas:390-435`), `FireSecondary`
(`ab_Ship.pas:438-483`) — почти одинаковая формула:

```text
if Health <= 0 or WeaponCount <= 0 or BonusTicks[abkWeaponLock] > 0: return
if Self = PlayerArcadeShip:
    if LastPrimaryWeapon <> PrimaryWeapon and
       tick - LastPrimaryFireTick < (WeaponSwitchDelayMs div 20): return
if not CanFireWeapon(slot): return
if BonusTicks[abkInvisibility] > 0:
    RevealTicks := RevealAfterFiringMs div 20          # 275 тиков
LastPrimaryWeapon := PrimaryWeapon
LastPrimaryFireTick := tick
Weapons[slot].LastFireTick := tick
if not (player and AmmoModEnabled):
    Weapons[slot].Ammo -= Weapons[slot].AmmoCost
DamageScale := (BonusTicks[abkDamage] > 0 ? WeaponDamageBonusScale : 1)
DamageScale := DamageScale * WeaponDamageScale          # обычно 1
ab_Weapon_Fire(@Weapons[slot], Self, DamageScale)
# при нехватке запаса — авто-выбор другого слота (стр. 410-431 / 458-480)
HasFiredWeapon := True
```

Точные константы: `WeaponSwitchDelayMs = 1200` → 60 тиков,
`RevealAfterFiringMs = 5500` → 275 тиков, `WeaponDamageBonusScale = 1.5`
(`ab_Global.pas:140-146`); `WeaponDamageScale` по умолчанию 1
(`ab_Object.pas:94`).

`CanFireWeapon` (`ab_Ship.pas:532-539`):

```text
BonusTicks[abkWeaponLock] <= 0
and 0 <= slot < WeaponCount
and Weapons[slot].AmmoCost <= Weapons[slot].Ammo
and tick - Weapons[slot].LastFireTick >= Weapons[slot].FireIntervalTicks
```

`LastFireTick` инициализируется нулём (`ab_W.pas:54`), а тик начинается с 1,
поэтому первый выстрел возможен не раньше тика `FireIntervalTicks` (для
Kind 0 — тик 8). Для игрока при смене слота добавляется задержка 60 тиков от
`Last*FireTick` (`ab_Ship.pas:396-397`).

Перезарядка выполняется в `TabShip.UpdateState`, то есть после выстрела в
порядке тика (`ab_Ship.pas:573-587`):

```text
Ammo := Min(MaxAmmo,
  Ammo + Round(RechargePerTick * AmmoRechargeScale
               * (BonusTicks[abkRecharge] > 0 ? AmmoRechargeBonusScale : 1)))
```

`AmmoRechargeBonusScale = 2` (`ab_Global.pas:141`), `AmmoRechargeScale` по
умолчанию 1 (`ab_Object.pas:95`). `Round` — паскалевское округление к
ближайшему, при равенстве к чётному.

`FirePrimaryAt` / `FireSecondaryAt` проверяют только дистанцию
`<= Weapons[...].Range` и затем вызывают обычный `Fire` (`ab_Ship.pas:486-509`).
Сам `Range` не ограничивает время жизни снаряда.

### 1.6 `ab_Weapon_Fire`: создание снарядов

Диспетчер по `Kind` (`ab_W.pas:267-481`); для каждого снаряда урон передаётся
как `Round(Weapon.Damage * DamageScale)` (`ab_W.pas:305-476`). Сводка:

| Kind | Класс | Снарядов | Урон на снаряд | Строки |
|---:|---|---:|---|---|
| 0 | `TabW01` | 1 | `Damage` | `ab_W.pas:305-311` |
| 1 | `TabW02` | 1 | `Damage` | `ab_W.pas:312-318` |
| 2 | `TabW03` | 1 | `Damage` | `ab_W.pas:319-325` |
| 3 | `TabW04` | 1 | `Damage` | `ab_W.pas:326-332` |
| 4 | `TabW05` | 7 | `Damage/7`, offset −15…+15 | `ab_W.pas:333-363` |
| 5 | `TabW06` | 1 | `Damage` | `ab_W.pas:364-370` |
| 6 | `TabW07` | 1 | `Damage` | `ab_W.pas:371-377` |
| 7 | `TabW08` | 1 | `Damage` | `ab_W.pas:378-384` |
| 8 | `TabW09` | 1 | `Damage` | `ab_W.pas:385-391` |
| 9 | `TabW10` | 1 | `Damage` | `ab_W.pas:392-398` |
| 10 | `TabW11` | 1 | `Damage` | `ab_W.pas:399-405` |
| 11 | `TabW12` | 2 | `Damage/2`, 0° и 180° | `ab_W.pas:406-416` |
| 12 | `TabW13` | 3 | `Damage`, 0°/40°/320° | `ab_W.pas:417-431` |
| 13 | `TabW14` | 24 | `Damage`, шаг 15° | `ab_W.pas:432-445` |
| 14 | `TabW15` | 8 | `Damage`, шаг 45° | `ab_W.pas:446-457` |
| 15 | `TabW16` | 1 | `Damage` | `ab_W.pas:458-464` |
| 16 | `TabW17` | 1 | `Damage` | `ab_W.pas:465-471` |
| 17 | `TabW18` | 1 | `Damage` | `ab_W.pas:472-480` |

Примеры первого среза: Kind 0 (простой/самонаводящийся), Kind 1 (фазовая
мина), Kind 4 (веер из 7 `TabW05` с `Disrupt=True`).

## 2. Снаряд: поля, движение, попадание, время жизни

### 2.1 Общие и частные поля

Общая часть — `TabObject` (`ab_Object.pas:10-45`):

| Поле | Смысл | Строка |
|---|---|---|
| `State` | `longitude/polar/bearing` | `ab_Object.pas:14` |
| `Mass` | масса, у снарядов 1 | `ab_Object.pas:15` |
| `Thrust` | тяга по курсу за тик² | `ab_Object.pas:16` |
| `Velocity` | `TPointF` (`Single`), units/tick | `ab_Object.pas:17` |
| `MaxSpeed` | предел модуля скорости | `ab_Object.pas:18` |
| `SpeedScale` | множитель предела | `ab_Object.pas:19` |
| `DistanceTravelled` | накопленный путь | `ab_Object.pas:20` |
| `CollisionRadius` | радиус круга | `ab_Object.pas:21` |
| `Collidable` | участие в `CollidesWith` | `ab_Object.pas:22` |
| `DeletionPending` | удалить из списка | `ab_Object.pas:24` |
| `SourceObject` | не владелец, корабль-источник | `ab_Object.pas:32` |

Частные поля:

| Класс | Поля | Строки |
|---|---|---|
| `TabW01` | `Damage`, `Exploding`, `ExpireTick`, `TurnSpeed` (+ trail/visual) | `ab_W01.pas:10-26` |
| `TabW02` | `Damage`, `Phase` (0 запуск / 1 взведён / 2 взрыв), `ExpireTick`, `ArmTick` | `ab_W02.pas:10-20` |
| `TabW05` | `Damage`, `Exploding`, `ExpireTick`, `TurnDelta` | `ab_W05.pas:10-25` |

### 2.2 Создание и `Launch`

| Класс | `MaxSpeed` | `Thrust` | `Mass` | `Radius` | `Collidable` | `ExpireTick` | Прочее |
|---|---:|---:|---:|---:|---|---|---|
| `TabW01` | 100 | 1.2 | 1 | 1 | `False` | `tick+30` | `TurnSpeed=4` |
| `TabW02` | 100 | 1 | 1 | 1 | `False` | `tick+100` | `ArmTick=tick+25`, `Phase=0` |
| `TabW05` | 100 | 1.2 | 1 | 1 | `False` | `tick+25` | `TurnDelta=Offset/5` |

Источники: `ab_W01.pas:33-43,72-77`, `ab_W02.pas:29-36,53-60`,
`ab_W05.pas:30-39,65-75`.

`Launch` во всех трёх копирует `State` и `Velocity` владельца, пишет
`SourceObject` и `Damage`. При `Offset <> 0` позиция сдвигается вбок на
`Offset` вдоль `bearing+90°` через `AdvanceSphericalBearingState`
(`ab_W01.pas:78-84`, `ab_W05.pas:76-82`); для `TabW05` `TurnDelta = Offset/5`
даёт искривление траектории.

### 2.3 Движение за тик

`Advance` снаряда вызывает `inherited TabObject.Advance`
(`ab_W01.pas:97`, `ab_W02.pas:75`, `ab_W05.pas:94`), затем свои проверки.
`TabObject.Advance` (`ab_Object.pas:254-362`):

```text
force = 0
if Thrust != 0:
    force += Thrust * movement_scale * (sin(bearing), -cos(bearing))
# гравитация зон — позже, если GravityEnabled
Velocity += force / Mass
arc = |Velocity|
if arc > MaxSpeed * SpeedScale: arc = MaxSpeed * SpeedScale     # стр. 314
arc = max(0, arc - RemapClamped(arc, 0, MaxSpeed,
                                0.007, 0.18))                  # стр. 315
if arc != 0:
    State = AdvanceSphericalStateAndTravelBearing(State, bearing(Velocity), arc)
    DistanceTravelled += arc
    Velocity = (sin(travel)*arc, -cos(travel)*arc)             # стр. 347-350
else:
    Velocity = 0
```

Важно: кламп использует `MaxSpeed * SpeedScale` (стр. 314), а drag —
`RemapClamped(arc, 0, MaxSpeed, ...)` с **не** масштабированным `MaxSpeed`
(стр. 315). Константы drag — `SphereLowSpeedDrag=0.007`,
`SphereHighSpeedDrag=0.18` (`ab_Global.pas:107-108`).

Поведение наследников:

- `TabW01` (`ab_W01.pas:92-128`): после движения и `FindCollision`, если
  взрыва нет, доворачивает курс к ближайшему врагу не более чем на
  `TurnSpeed=4°` за тик (`ab_W01.pas:113-126`). Доворот влияет на следующий
  тик.
- `TabW02` (`ab_W02.pas:69-119`): фаза 0 — полёт; после `ArmTick`
  (`tick > ArmTick`) переходит в фазу 1, обнуляет `Velocity` и `Thrust`
  (`ab_W02.pas:91-95`). В фазе 1 при враге ближе 300 units доворачивает курс
  на `BearingDelta`, ставит `Thrust=2`, `MaxSpeed=2`; иначе стоит
  (`ab_W02.pas:103-117`). В фазе 2 — взрыв.
- `TabW05` (`ab_W05.pas:90-111`): после движения добавляет
  `State.Bearing += TurnDelta` (стр. 95), то есть первый тик летит по
  исходному курсу, а искривление начинает действовать со следующего.

### 2.4 Обнаружение попаданий

`FindCollision` (`ab_Object.pas:217-236`):

- работает только на чётных тиках: `(ArcadeTickCount and 1) <> 0` → `nil`
  (`ab_Object.pas:220-224`);
- перебирает `FirstArcadeObject … Next` и возвращает **первый** объект с
  `CollidesWith` (`ab_Object.pas:225-234`);
- вызывается **после** `inherited Advance`, то есть по позиции после шага.

`CollidesWith` (`ab_Object.pas:196-215`):

```text
if CollisionRadius <= 0 or Other.CollisionRadius <= 0: False
if not Collidable and not Other.Collidable: False
if Other is TabHit and Other.Health <= 0: False
return CollisionRadius + Other.CollisionRadius >= DistanceTo(Other)
```

`DistanceTo` — сферическая дистанция `R*acos(cosφ1cosφ2 + sinφ1sinφ2cosΔλ)`
(`ab_Object.pas:140-152`).

Следствия:

- снаряды не сталкиваются друг с другом (`Collidable=False` у обоих);
- снаряд может попасть в стену/барьер (`TabWall` — наследник `TabHit`,
  `abWall.pas:9,96-105`);
- собственный владелец исключается вручную: W01/W05 — всегда
  (`ab_W01.pas:102-103`, `ab_W05.pas:100-101`), W02 — только в фазе 0
  (`ab_W02.pas:80-81`), W03 — пока `DistanceTravelled < 500`
  (`ab_W03.pas:104-105`);
- исключение владельца не ищет следующую цель: если `FindCollision` первым
  вернул `SourceObject`, `Collision := nil` и другие перекрытия в этом тике
  игнорируются (`ab_W01.pas:102-103`);
- sweep-а нет: снаряд летит до 100 units/tick при радиусе 1–5, поэтому
  «проскок» цели — свойство оригинала.

### 2.5 Время жизни и удаление

- W01: `ExpireTick = tick + 30` (`ab_W01.pas:77`); взрыв при
  `ArcadeTickCount > ExpireTick` **или** попадании (`ab_W01.pas:105-112`).
- W02: `ExpireTick = tick + 100`, `ArmTick = tick + 25`
  (`ab_W02.pas:59-60`); переход в фазу 2 по `tick > ExpireTick`
  (`ab_W02.pas:97-99`).
- W05: `ExpireTick = tick + 25` (`ab_W05.pas:74`).
- W03 не имеет `ExpireTick` и живёт до попадания (`ab_W03.pas:94-116`).
- Сравнение строгое `>`: на тике `ExpireTick` снаряд ещё жив, взрыв — на
  следующем.
- После взрыва `DeletionPending := Image.Finished` (`ab_W01.pas:128`,
  `ab_W02.pas:119`, `ab_W05.pas:111`): длительность задаётся анимацией, а не
  тиками. Для headless-порта нужен явный `explode_ticks`; точного числа в
  Pascal нет.
- `TabObject.Destroy` обнуляет `SourceObject` у всех объектов, ссылавшихся на
  удаляемый (`ab_Object.pas:105-119`), поэтому снаряд после смерти владельца
  не должен разыменовывать источник.

## 3. Урон

### 3.1 Цепочка `ApplyDamage`

Снаряд вызывает `Collision.ApplyDamage(Damage, SourceObject, Disrupt)`
(`ab_W01.pas:107`, `ab_W02.pas:85`, `ab_W05.pas:105`). Цепочка:

1. `TabShipAI.ApplyDamage` → `inherited`, затем `LastDamageTick`,
   `RecentHitCount` (`ab_ShipAI.pas:207-238`).
2. `TabShip.ApplyDamage` (`ab_Ship.pas:344-351`):

```text
if BonusTicks[abkShield] > 0:
    inherited ApplyDamage(Round(Amount * ShieldDamageScale * DamageTakenScale), ...)
else:
    inherited ApplyDamage(Round(Amount * DamageTakenScale), ...)
```

`ShieldDamageScale = 0.4` (`ab_Global.pas:142`), `DamageTakenScale` по
умолчанию 1 (`ab_Object.pas:99`). Отдельной «брони» нет: урон идёт напрямую в
`Health`.

3. `TabHit.ApplyDamage` (`ab_Hit.pas:78-190`):
   - `GodMod` для игрока (`ab_Hit.pas:87`);
   - дружественный огонь: если источник и цель — `TabShip`, и цели нет в
     `Source.Enemies`, урон делится на 4 (`ab_Hit.pas:88-92`);
   - для игрока при автопилоте `*0.7`, затем сложность
     (`ab_Hit.pas:93-99`);
   - `Disrupt=True`: не вычитает `Amount`, а вычитает 2 HP и продлевает
     `DisruptUntilTick` на `Amount` (кламп 350 для игрока)
     (`ab_Hit.pas:101-111`); `Disrupt` замедляет через `UpdateState`
     (`SpeedScale` 0.7/0.5, `TurnSpeedScale` 0.6/0.4, `ab_Hit.pas:193-212`);
   - обычный урон: `Health := Max(0, Health - Amount)` (`ab_Hit.pas:112`).
4. Смерть: при `Health <= 0` создаётся эффект взрыва, а удаление происходит
   после его завершения (`ab_Hit.pas:124-158`, `ExplosionComplete` —
   `ab_Hit.pas:334-341`). В headless-порту проще удалить/пометить сразу.

Таким образом, фактический урон на попадание:

```text
damage_on_fire = Round(Weapon.Damage * DamageScale)     # на выстреле
damage_on_hit  = Round(damage_on_fire * DamageTakenScale
                       * (shield ? 0.4 : 1))            # на цели
# затем дружественный /4, автопилот, сложность; Disrupt особый
```

`DamageScalePercent` скриптовых врагов уже входит в `Weapon.Damage` при
создании (`ab_Space.pas:438`), повторно его применять нельзя.

### 3.2 Что упростить в первом срезе

| Аспект | Первый срез | Отложено |
|---|---|---|
| Оружие | Kind 0 (item 50), опционально Kind 1/4 | все 18 |
| Снаряд | один прямой/самонаводящийся без визуала | фазы, кластеры, дочерние |
| Попадание | корабль-цель, `SourceObject` исключён | стены, зоны, снаряды |
| Урон | `Health -= damage`, кламп 0 | щит, дружественный /4, автопилот, сложность |
| `Disrupt` | только Kind 4/5, замедление — позже | полная модель |
| Взрыв | `explode_ticks` (константа порта) | анимации/звук/трейлы |
| Время жизни | `ExpireTick` + `explode_ticks` | визуальные кадры |
| Источник | индекс/`ObjectId`, не указатель | — |

## 4. Предлагаемые C++ структуры и функции

Соглашения порта: `snake_case`, `pragma once`, `namespace
srhd::game::arcade`, `Double` внутри тика, `float` только на границе
`Velocity` (в нативе `TPointF` — `Single`, `ab_Object.pas:17`).

### 4.1 Файлы

| Файл | Содержимое |
|---|---|
| `include/srhd/game/arcade/weapon.hpp` | `Weapon`, `WeaponSpec`, `initialize_weapon`, `can_fire_weapon` |
| `include/srhd/game/arcade/projectile.hpp` | `Projectile`, `ProjectileKind`, `spawn_projectile`, `advance_projectile` |
| `src/game/arcade/weapon.cpp` | таблица `ab_Weapon_Initialize`, `ab_Weapon_Fire` |
| `src/game/arcade/projectile.cpp` | движение, коллизия, время жизни |
| `include/srhd/game/arcade/world.hpp` + `src/.../world.cpp` | расширение `Ship`, `World::step`, запросы огня, контейнер снарядов |
| `tests/game/arcade/weapon_tests.cpp` | A6 |

`weapon.cpp`/`projectile.cpp` добавить в `srhd_game_arcade`
(`port/cpp/CMakeLists.txt:252-259`), тест — по образцу
`arcade_world_tests` (`port/cpp/CMakeLists.txt:431-434`).

### 4.2 `Weapon` и `Ship`

```cpp
struct Weapon {
  std::uint8_t kind = 0;
  std::uint8_t item_type = 0;
  std::uint32_t slot_data = 0;
  int ammo = 0, max_ammo = 0, recharge_per_tick = 0, ammo_cost = 0;
  int last_fire_tick = 0, fire_interval_ticks = 0, damage = 0;
  double range = 0.0;
};

void initialize_weapon(Weapon&, std::uint8_t item_type);   // 50..67
bool can_fire_weapon(const Ship&, int index, int tick);
```

В `Ship` (`world.hpp:18-32`) добавить, не меняя существующие поля движения:

```cpp
std::array<Weapon, 5> weapons{};
int weapon_count = 0;
int primary_weapon = -1, secondary_weapon = -1;
int last_primary_weapon = -1, last_primary_fire_tick = 0;
int last_secondary_weapon = -1, last_secondary_fire_tick = 0;
std::array<int, 8> bonus_ticks{};
int health = 200, max_health = 200;
double damage_taken_scale = 1.0;
double weapon_damage_scale = 1.0;
double ammo_recharge_scale = 1.0;
bool collidable = true;
double collision_radius = 0.0;
```

### 4.3 `Projectile`

```cpp
enum class ProjectileKind : std::uint8_t { kW01 = 0, kW02 = 1, kW05 = 4 };

struct Projectile {
  ProjectileKind kind = ProjectileKind::kW01;
  SphericalState state;
  float velocity_x = 0.0f;          // TPointF, Single
  float velocity_y = 0.0f;
  double mass = 1.0;
  double thrust = 0.0;
  double max_speed = 100.0;
  double speed_scale = 1.0;
  double movement_scale = 1.0;
  double distance_travelled = 0.0;
  double collision_radius = 1.0;
  bool collidable = false;
  bool exploding = false;
  bool deletion_pending = false;
  std::optional<std::size_t> source;  // индекс корабля, не указатель
  int damage = 0;
  int expire_tick = 0;
  int explode_ticks = 0;              // замена Image.Finished
  // W02:
  int phase = 0, arm_tick = 0;
  // W01/W05:
  double turn_speed = 4.0;            // W01
  double turn_delta = 0.0;            // W05
};
```

### 4.4 `World`: огонь и порядок `step`

Сохранить `void step()` и добавить очередь запросов, чтобы не менять
существующие тесты:

```cpp
struct FireRequest { std::size_t ship; bool secondary; };

void World::request_fire_primary(std::size_t ship);
void World::request_fire_secondary(std::size_t ship);
```

`World::step` (`world.cpp:77-87`) расширить в нативном порядке:

```cpp
void World::step() {
  ++tick_;
  consume_fire_requests();          // аналог ввода до UpdateState
  for (Ship& ship : ships_) update_state(ship);   // перезарядка, поворот
  for (Ship& ship : ships_) advance(ship);        // движение кораблей
  for (Projectile& p : projectiles_) advance_projectile(p);  // порядок спавна
  remove_pending();                 // сначала снаряды, затем мёртвые корабли
}
```

`consume_fire_requests` вызывает `fire_primary/fire_secondary` и
`spawn_projectile` в очередь `projectiles_`. Снаряд, добавленный здесь,
получает `advance_projectile` в этом же тике — как в нативе. `update_state`
корабля дополнить формулой перезарядки из §1.5. `advance_projectile`:

```cpp
void advance_projectile(Projectile& p) {
  advance_body(p);                 // формулы TabObject.Advance, §2.3
  if (p.exploding) { if (--p.explode_ticks <= 0) p.deletion_pending = true; return; }
  if (p.kind == ProjectileKind::kW05)
    p.state.bearing = wrap_heading(p.state.bearing + p.turn_delta);
  if (p.kind == ProjectileKind::kW01) home_to_nearest_enemy(p);  // опционально
  const auto hit = find_collision(p);        // только чётные тики
  if (hit || tick_ > p.expire_tick) {
    if (hit) apply_damage(*hit, p.damage, p.source,
                          p.kind == ProjectileKind::kW05);
    p.exploding = true;
    p.explode_ticks = config_.projectile_explosion_ticks;
  }
}
```

`find_collision` перебирает корабли в порядке добавления и возвращает первый
подходящий (стены/зоны — позже); `apply_damage` сначала только
`health = max(0, health - amount)`, с полями под расширение.

Коллизию и дистанцию брать из `sph.hpp`:
`spherical_distance(a.state, b.state, sphere_radius)` и
`advance_and_travel_bearing`, не дублировать формулы.

## 5. Валидация, детерминизм, план тестов

### 5.1 Краевые случаи

| Случай | Ожидание | Источник |
|---|---|---|
| Нечётный тик | попаданий нет | `ab_Object.pas:220-224` |
| Снаряд в владельце | игнорируется | `ab_W01.pas:102-103` |
| Цель `Health <= 0` | не попадает | `ab_Object.pas:208-212` |
| Радиус ≤ 0 | не попадает | `ab_Object.pas:198-202` |
| Оба `Collidable=False` | не попадают | `ab_Object.pas:203-207` |
| `tick == ExpireTick` | снаряд ещё жив | `ab_W01.pas:105` |
| Первый выстрел | не раньше `FireIntervalTicks` | `ab_W.pas:54`, `ab_Ship.pas:537` |
| Смена слота игроком | 60 тиков | `ab_Ship.pas:397`, `ab_Global.pas:146` |
| Нет запаса | `CanFireWeapon=False` | `ab_Ship.pas:536` |
| Перезарядка | кламп `MaxAmmo` | `ab_Ship.pas:581-586` |
| Дружественный огонь | `Amount div 4` | `ab_Hit.pas:88-92` |
| `Disrupt` | −2 HP + замедление | `ab_Hit.pas:101-111` |
| Смерть источника | `SourceObject=nil` | `ab_Object.pas:105-119` |
| W03 без попадания | живёт бесконечно | `ab_W03.pas:94-116` |
| W02 до `ArmTick` | игнорирует владельца | `ab_W02.pas:80-81` |
| W05 `TurnDelta` | применяется после шага | `ab_W05.pas:95` |
| Проскок цели | возможен, sweep нет | §2.4 |

### 5.2 Детерминизм и точность

- В первом срезе нет RNG: веера Kind 4/11/12/13/14 заданы углами, W02
  `afmRandomStart` — только визуал. Самонаведение W01 зависит от порядка
  `Enemies` и `FindNearestEnemy` (`ab_Ship.pas:277`), поэтому для
  детерминированного теста лучше отключить его или задать одного врага.
- Порядок обхода — порядок вставки; удаление только после всех `Advance`,
  стабильно, без инвалидации индексов. `SourceObject` — индекс/`ObjectId`, а
  не указатель.
- `Velocity` в нативе — `Single`; текущий порт хранит `double`
  (`world.cpp:18-19`). Для побитового совпадения хранить `float` или
  округлять на границе; иначе допуск золотых тестов `1e-3…1e-4`.
- Паскалевский `Round` — к чётному при равенстве; в C++ использовать
  `std::nearbyint`/`std::rint` (режим `FE_TONEAREST`), а не `lround`, для
  `Damage*DamageScale` и делений `/7`, `/2`.
- `ArcadeTickCount` — поле `World` (`tick_`), а не глобал; чётность влияет на
  коллизию, поэтому она обязана быть воспроизводимой.

### 5.3 Пофазный план тестов

| Фаза | Проверки |
|---|---|
| P0 таблица | `initialize_weapon` для 50..67: `kind/item/damage/range/interval/cost/recharge/max_ammo`; `AddWeapon`; `Kind = ItemType-50` |
| P1 огонь | `can_fire_weapon`: интервал, запас, lock, неверный индекс; первый выстрел на тике `interval`; списание `AmmoCost`; `LastFireTick`; `DamageScale` (1 и 1.5) |
| P2 снаряд | прямой полёт с drag; `DistanceTravelled` растёт; строгий `ExpireTick`; взрыв без урона при истечении; `deletion_pending` |
| P3 попадание | статичная цель на чётном тике в радиусе → ровно один `ApplyDamage`; на нечётном — ноль; владелец игнорируется; цель с `Health=0` игнорируется; урон 4 для Kind 0 |
| P4 урон | `DamageTakenScale`, щит `*0.4`, дружественный `/4`, `Disrupt` (−2 + `SpeedScale`), кламп 0 |
| P5 веера | Kind 4: 7 снарядов, offset −15…+15, `Damage/7`; Kind 1: фазы `ArmTick`/`ExpireTick`; Kind 11/12: число и углы |
| P6 детерминизм | два `World` с одинаковым запросом огня и шагами: совпадение `state`, `health`, `tick`, порядка удаления; повторяемость при пересборке |
| P7 интеграция | слайс: игрок стреляет, снаряд рисуется как маркер, попадание уменьшает HP, снаряд исчезает; CPU-рендер без ассетов |

Критерий приёмки первого среза: детерминированный сценарий «игрок → один
Kind 0 → неподвижная цель на прямой» даёт на первом валидном чётном тике
попадания `Health` цели ровно `200 - 4 = 196`, повторный урон не наносится,
снаряд удаляется после `explode_ticks`.

## 6. Открытые вопросы

1. **Длительность взрыва.** В Pascal удаление привязано к кадрам
   `ab_WorldImage` (`ab_W01.pas:128`); фиксированного числа тиков нет. Какое
   значение `projectile_explosion_ticks` считать эталоном среза?
2. **Точность FP.** Оставлять `double` в `Ship::velocity` (текущий порт) или
   перейти на `float` ради совпадения с `TPointF`? От этого зависит
   допустимый допуск золотых тестов.
3. **Первый Kind.** W01 самонаводится и требует списка врагов; W03 —
   прямой и без `ExpireTick`. Что брать базой первого среза: W01 с
   отключённым самонаведением, W01 с одной целью или W03?
4. **Границы урона.** Включать ли сразу щит/дружественный огонь/автопилот
   или ограничиться `Health -= damage` с полями под расширение?
5. **Идентичность источника.** Индекс корабля в `std::vector` ломается при
   удалении; нужен ли `ObjectId` уже в первом срезе или достаточно
   стабильного порядка и отложенного удаления?
6. **Метка A6.** В `agent-execution-plan.md` A6 — `okgf`; переименовать
   аркадные фазы (например, G5/G6/G7) или оставить как в
   `a5-arcade-world-status.md`?
7. **Ammo-мод.** `Galaxy.AmmoModEnabled` отключает списание только у игрока
   (`ab_Ship.pas:404-405`); нужен ли он в headless-срезе или это
   кампанийная интеграция?
8. **Порядок огня ИИ.** ИИ стреляет внутри своего `Advance`
   (`ab_ShipAI.pas:638-653`), поэтому его снаряды могут получить `Advance` в
   том же тике позже по списку. Сохранять ли это в A7 или стрелять ИИ в
   фазе ввода, как игрок?
