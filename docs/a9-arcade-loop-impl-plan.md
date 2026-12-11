# A9 — аркада: минимальный играбельный цикл (спавн, ИИ, цель, маркеры)

Проектировочный документ, не срез: код `port/cpp` не меняется. Новый файл —
только этот документ. Исследование по `SRHDW-release-2025-10-13/source/arcade`
(`ab_MainForm.pas`, `ab_ShipAI.pas`, `ab_Ship.pas`, `ab_Space.pas`,
`ab_Zone.pas`, `ab_Global.pas`, `ab_Object.pas`) против существующего порта:

- `port/cpp/include/srhd/game/arcade/world.hpp` — `Ship`, `World`;
- `port/cpp/src/game/arcade/world.cpp` — `World::step`, гравитация/урон зон;
- `port/cpp/include/srhd/game/arcade/map.hpp` — точки/линии/зоны;
- `port/cpp/src/game/arcade/sph.cpp` — сферическая математика;
- `port/cpp/tools/srhd_vita_slice.cpp` — CPU-слайс 960×544, карта и цикл кадров;
- `port/cpp/tests/game/arcade/world_tests.cpp` — host-тесты A5/A6.

Обозначения: `ab_Ship.pas:573` — строка Pascal; `world.cpp:136` — строка порта.
Углы — градусы; долгота `[0,360)`, полярный `0..180`, курс (`bearing`) — по
часовой стрелке от «вверх». Единицы — arc units на сфере радиуса `SphereRadius`
(`ab_Global.pas:95`, по умолчанию 1000).

> Нумерация: A9 — продолжение аркадной линии A1–A6, а не очередь
> `docs/agent-execution-plan.md` (там A5–A7 заняты `.pkg`/okgf/атрибуцией).
> A8 в аркадной линии не определена; A9a/A9b — подфазы этого среза.

## 0. Цель среза и текущее состояние

Цель — довести слайс до замкнутого играбельного цикла без полного оружия и
кампанийных данных:

1. игрок и 3 ИИ-корабля появляются в зонах карты;
2. ИИ выбирает ближайшего врага, идёт на сближение и обходит препятствия;
3. победа — уничтожить всех ИИ **или** войти в зону `Kind=2..4`; поражение —
   гибель игрока;
4. камера следует за игроком в перспективной проекции, поверх карты рисуются
   маркеры кораблей, HUD показывает здоровье и число целей.

Текущее состояние:

- `World::step` уже выполняет порядок «`update_state` всех → `advance` всех»
  (`world.cpp:136-144`), но не принимает ввод, не спавнит корабли, не содержит
  ИИ и целей.
- `Ship` хранит состояние/скорость/здоровье/флаги, но не хранит команду,
  цель или AI-состояние (`world.hpp:19-40`).
- `World` хранит только `ships_` и `zones_` (`world.hpp:42-62`); карты
  (точки/линии) в мире нет.
- Слайс один раз парсит `DATA/ABMap/2Stars.map`, один раз рисует карту и
  создаёт один корабль в зоне `Kind=1`, затем прокручивает 10 тиков на загрузке
  и больше не шагает (`srhd_vita_slice.cpp:2386-2547`).
- Перспективная проекция в слайсе — фиксированная каноническая камера
  `c=(0,0,-1)`, `D=R+1300` (`srhd_vita_slice.cpp:2402-2434`); состояния
  `SphereViewState` и follow-камеры нет.
- HUD-текст рисуется `srhd::ui::draw_text` (`srhd_vita_slice.cpp:2232`),
  примитивы — `srhd::ui::fill_rect` (`srhd_vita_slice.cpp:2254`);
  `renderer.draw` умеет несколько текстур за кадр (`srhd_vita_slice.cpp:2696-2704`).
- CMake: библиотека `srhd_game_arcade` и host-тесты (`CMakeLists.txt:252-257`,
  `431-439`).

## 1. Спавн: игрок, ИИ, количество, команды

### 1.1 Правила оригинала

| Правило | Значение | Источник |
|---|---|---|
| Зона игрока | случайная `Kind=1`; если таких нет — случайная `Kind=0` | `ab_MainForm.pas:2295-2301` |
| Зона ИИ | случайная `Kind=0` | `ab_MainForm.pas:2302-2305` |
| Позиция в зоне | от центра на случайный `bearing`, дуга `Random*Radius/2 + Radius/4` | `ab_Zone.pas:462-466` |
| Случайная зона | `RandomIntRange(0, CountKind-1)` | `ab_Zone.pas:455-459` |
| Радиус зоны (units) | `Pi*SphereRadius*RadiusDegrees/180` | `ab_Zone.pas:172-175` |
| Количество ИИ | от `Danger`: 0…5; при 0 убийств принудительно 1 | `ab_Space.pas:199-212` |
| Статы игрока | `MaxSpeed=11`, `TurnSpeed=3.3`, `Mass=10`, `Health=200` | `ab_MainForm.pas:442-443`, `ab_Ship.pas:227`, `ab_Ship.pas:101-104` |
| Статы ИИ | `MaxSpeed` 5…7, `TurnSpeed` 2…4, `Health` 150…525 | `ab_Space.pas:239-242`, `ab_Space.pas:234-238` |

Нативные списки врагов — двунаправленные: при входе в пространство игрок и
каждый `TabShipAI` добавляют друг друга (`ab_MainForm.pas:2267-2268`). В
scripted-энкаунтере `Team=1` означает «свой», иначе враг
(`ab_Ship.pas:43`, `ab_Space.pas:450-461`). В обычном populate команда не
используется — все ИИ враждебны игроку; battle-royale включается отдельно по
`GraphKey` (`ab_MainForm.pas:2269-2280`).

### 1.2 Решение для первого среза

- **Команды:** `team=0` — игрок, `team=1` — все ИИ. Враждебность —
  предикат `a.team != b.team`; ИИ против ИИ в A9a не враждует.
- **Количество:** фиксированное `WorldConfig::ai_ship_count = 3`, без
  `Danger`, kill-count, tech-level и богатства. Это осознанное отклонение от
  `ab_Space.pas:199-242`; кампанийные множители отложены в A9b.
- **Статы:** игрок — нативные 11/3.3/200; ИИ — фиксированные
  `max_speed=6`, `turn_speed=2.5`, `health=200`, `mass=10`. Это попадает в
  нативные диапазоны `ab_Space.pas:239-242`, но не воспроизводит конкретный
  `PopulateObjects`.
- **Позиция:** точное повторение `ab_Zone_RandomPosition`
  (`ab_Zone.pas:462-466`): случайный `bearing ∈ [0,360)`, дуга
  `r = radius_units/4 + rand01*radius_units/2`, затем
  `advance_along_bearing(state, bearing, r, R)`. `state.bearing` результата —
  тот же случайный `bearing`.
- **Fallback:** если `Kind=1` нет — берётся `Kind=0`; если нет и `Kind=0` —
  любая зона; если зон нет вообще — центр сферы `(0,90,0)`. Fallback должен
  быть явно залогирован, чтобы не маскировать битую карту.

### 1.3 API и данные

В `world.hpp` добавить к `Ship`:

```cpp
bool alive = true;                 // health > 0, вычисляется в step
int team = 0;                      // 0 — игрок, 1 — ИИ
int target_index = -1;             // индекс в World::ships_, не указатель
bool ai_enabled = false;
int last_primary_fire_tick = -1000;
```

В `WorldConfig` добавить:

```cpp
int ai_ship_count = 3;
std::uint32_t seed = 1;
bool placeholder_fire = false;     // см. §1.4/A9a
```

`camera_follow` — флаг **слайса**, не `World`: ядро остаётся headless.

В `World` добавить (не ломая текущий `World(WorldConfig)`):

```cpp
void set_map(const ArcadeMap& map);        // копирует zones + точки/линии
const std::vector<ArcadeZone>& zones() const noexcept;
std::uint32_t rng_next();                  // xorshift32, без глобалов
int rng_range(int min, int max);           // включительно
double rng_unit();                         // [0,1)
bool spawn_player();                       // true, если корабль создан
int populate_ai(int count);                // возвращает число созданных
```

`spawn_player`/`populate_ai` кладут корабли в конец `ships_` (порядок вставки
сохраняется), используя `rng_*` и `zones_`. Спавн выполняется вне горячего
цикла и не должен аллоцировать в `step`.

> Важно: списки врагов нельзя переносить как указатели. `target_index`
> валидируется по `alive`, `team` и границам вектора **каждый тик**; при
> `erase` мёртвых индексы пересчитываются или поиск цели идёт по `ObjectId`.
> Для A9a достаточно не хранить индексы между тиками: цель пересчитывается
> каждый `ai_think`.

### 1.4 Временный hitscan (только чтобы «уничтожить ИИ» было играбельно)

Полного оружия в A9a нет, а без него ветка победы «уничтожить всех ИИ»
недостижима. Поэтому в A9a добавляется **временный hitscan**, явно помеченный
как заглушка:

- `WorldConfig::placeholder_fire=false` по умолчанию (тесты A5/A6 не меняются);
  слайс включает `true`.
- Выстрел мгновенный: по курсу корабля, при `|heading_difference(bearing,
  bearing_to(target))| < 5` (`ab_ShipAI.pas:644-645`) и `distance < 400`;
  урон 20, кулдаун 20 тиков, дружественный урон не наносится.
- Игрок стреляет по `CROSS`, ИИ — по тому же правилу в `ai_think`.
- A9b заменяет заглушку на `weapon.hpp`/`Projectile` по
  `docs/a6-arcade-weapons-design.md`; в коде остаётся один `TODO(A9b)`.

Это отклонение от нативной баллистики, но оно минимально и полностью
изолировано конфигом.

## 2. Минимальный ИИ: цель, сближение, обход

### 2.1 Порядок и задержка

Нативный `TabShipAI.Advance` сначала вызывает `inherited Advance` (движение
текущего тика), затем при `AIEnabled` валидирует цель, считает пеленг и
`TargetPathClear`, и только потом `DecideActions`
(`ab_ShipAI.pas:392-436`). То есть решение ИИ действует **со следующего
тика**. A9a сохраняет эту задержку в 1 тик (fidelity); альтернатива
«решать до `advance`» — открытый вопрос §7.

Порядок `World::step` в A9a:

```text
++tick
apply_player_input()            // thrust/turn/brake/fire, §4.1
update_state(s) для всех s      // world.cpp:14-25
advance(s) для всех s           // world.cpp:27-134
resolve_hitscan()               // A9a-заглушка, если включена
ai_think(s) для всех живых ИИ   // пишет turn_input/thrust на следующий тик
update_objective()              // §3, после AI как в ab_MainForm.pas:2791
remove_dead()                   // как ab_MainForm.pas:2779-2790
```

### 2.2 Выбор цели

- Цель — ближайший живой враг: `health >= 1`, `team != self.team`, без
  невидимости (`ab_Ship.pas:277-298`; вызов —
  `ab_ShipAI.pas:416-424`). Невидимость/`RevealTicks` в A9a не моделируются.
- Цель пересчитывается каждый тик; мёртвая или сменившая команду цель
  сбрасывается. Дистанция — `spherical_distance(state, target.state, R)`
  (`sph.cpp:52-63`); пеленг — `bearing_to` (`sph.cpp:65-87`), относительный
  угол — `heading_difference(self.bearing, abs_bearing)` (`sph.cpp:33-43`).

### 2.3 Сближение (`FollowDirectDestination`)

Точное правило оригинала (`ab_ShipAI.pas:678-688`):

```text
if path_clear:
    turn_input = target_bearing_delta
    if |delta| < 45:
        thrust = remap_clamped(|delta|, 0, 45, 2.5, 0)
    else:
        thrust = 0
```

`turn_input` клампится в `update_state` до `±TurnSpeed*TurnSpeedScale`
(`world.cpp:15-21`), поэтому передавать можно сырой `delta` (как нативный
`SetTurnInput`, `ab_Ship.pas:357-360`). `path_clear` для A9a:
`target_distance < clearance(forward)` — прямой аналог
`TargetBearing.Distance < ForwardDistance` (`ab_ShipAI.pas:425-431`).

### 2.4 Обход препятствий

Нативные сенсоры (`ab_Ship.pas:762-797`):

- обновление раз в 4 тика (`ab_Ship.pas:783-785`);
- дистанции вперёд/назад для направлений `0,+45,+90,+135`
  (`ab_Ship.pas:787-790`); `ObstacleLevels[0/1/7]` — это вперёд, +45 и −45;
- пороги: `Outer`, `Middle`, `Inner` (`ab_Ship.pas:762-775`), уровни 0…3
  (`ab_Ship.pas:791-795`).

Ключевой факт: `AvoidImmediateObstacle` реагирует только на **уровень 3**
(`ab_ShipAI.pas:690-698`), а уровень 3 — это дистанция до препятствия
`<= InnerAvoidanceDistance = 60` (`ab_Ship.pas:774`, `791-795`). Внешние
пороги для типичного ИИ (`MaxSpeed=6`, `TurnSpeed=2.5`) получаются ~1375 и
~344 units и в A9a не нужны (они участвуют в `Score*`-манёврах, отложенных
в A9b).

Минимальный алгоритм A9a:

```text
clear_fwd  = clearance(bearing,        60)
clear_r    = clearance(bearing + 45,   60)
clear_l    = clearance(bearing - 45,   60)
if thrust > 0 and (clear_fwd <= 60 or clear_r <= 60 or clear_l <= 60):
    // сторона с большим просветом; при равенстве — вправо
    if clear_r > clear_l: turn_input = +100
    else:                 turn_input = -100
```

`clearance(state, bearing, max_distance)` — подмножество A6
`ab_StopLine_GetDistances` (`docs/a6-arcade-collision-design.md` §2.3):
пересечение луча в касательной плоскости корабля только с `Collidable`-
линиями; при отсутствии пересечения — `1e20`; возвращается длина дуги.
В A9a **не нужны** отражение и `repel_overlaps` — только этот запрос.
Если решено не тянуть A6-геометрию в A9a, допускается более грубая проверка
«отрезок линии пересекает конус ±45° в пределах 60 units», но порог 60 и
правило выбора стороны должны остаться.

Чтобы ИИ не дёргался на границе 60, A9a использует гистерезис: после входа в
`Avoid` он остаётся в нём, пока `min(clear_fwd, clear_r, clear_l) < 80`, и
только затем возвращается в `Approach`. Это документированное отклонение:
натив выбирает манёвр по очкам (`ab_ShipAI.pas:509-551`), а не гистерезисом.

### 2.5 Состояние ИИ

```cpp
enum class AiMode { kApproach, kAvoid };
struct ShipAi {
  int target = -1;
  double target_bearing_delta = 0.0;
  double target_distance = 1e20;
  bool path_clear = false;
  AiMode mode = AiMode::kApproach;
  int avoid_until_tick = 0;      // для гистерезиса/лога
};
```

`ShipAi` хранится рядом с `Ship` (например, `std::vector<ShipAi> ai_` в
`World` с тем же индексом), чтобы не раздувать `Ship` и не ломать A5-тесты,
которые создают `Ship` вручную.

## 3. Цель, переход, победа и поражение

### 3.1 Состояние цели

Одна переменная мира, выставляемая в конце `step`:

```cpp
enum class ObjectiveState {
  kActive,        // бой идёт
  kVictory,       // все враждебные ИИ уничтожены
  kReachedExit,   // игрок вошёл в Kind=2..4
  kDefeat,        // игрок погиб, countdown дошёл до 0
};
```

Дополнительно: `int defeat_ticks_left = 150;` и `bool defeat_started=false;`.
`ObjectiveState` и счётчики — только чтение для слайса.

### 3.2 Триггер `Kind=2..4`

Натив: каждый тик после `Advance`, если игрок жив и
`InsideCurrentZone`, а `CurrentZone.Kind in [2..4]`, запускается переход карты
или выход из боя (`ab_MainForm.pas:2791-2804`). `InsideCurrentZone`
вычисляется через `ab_Zone_FindContainingOrNearest` по `Distance < Zone.Radius`
(`ab_ShipAI.pas:382`, `ab_Zone.pas:469-498`).

Порт A9a:

```text
player_alive = player.health > 0
inside = any(zone.kind in {2,3,4} and
             spherical_distance(player.state, zone, R) < zone_radius_units(zone))
if player_alive and inside and not terminal:
    objective = kReachedExit        // latch, ровно один раз
```

`zone_radius_units = pi*R*zone.radius_degrees/180` (`ab_Zone.pas:172-175`).
В A9a `kReachedExit` — терминальное состояние с надписью в HUD; реальный
переход/повторный спавн — A9b. Событие должно срабатывать **один раз**
(сравнение с предыдущим `inside`, а не уровень).

### 3.3 Победа

Натив: при уничтожении корабля `TabShip.Destroy` проверяет, остались ли в
списке `PlayerArcadeShip.Enemies` живые `TabShipAI`; если нет — игроку
обнуляются `Thrust`/`TurnInput`, ставится `ArcadeEnemiesDefeated`, здоровье
стен срезается до 20 (`ab_Ship.pas:157-181`). Проверка **не** требует, чтобы
игрок был жив.

Порт A9a:

```text
if no alive ship with team != player.team:
    objective = kVictory           // latch
    player.thrust = 0; player.turn_input = 0
```

В A9a стены не моделируются, поэтому срез здоровья стен не нужен; флаг
`ArcadeEnemiesDefeated` заменяется на `ObjectiveState::kVictory`.

### 3.4 Поражение

Натив: `DefeatCountdownTicks` стартует со 150 при входе в бой
(`ab_MainForm.pas:370`); когда `PlayerArcadeShip.Health <= 0`, счётчик
уменьшается каждый тик и на 0 записывается поражение
(`ab_MainForm.pas:2511-2538`). До нуля игрок ещё может видеть бой.

Порт A9a:

```text
if player.health <= 0 and not defeat_started:
    defeat_started = true
    defeat_ticks_left = 150
if defeat_started:
    --defeat_ticks_left
    if defeat_ticks_left <= 0:
        objective = kDefeat
```

`World::step` продолжает тикать в этом состоянии (нужен countdown и
маркеры); ввод игрока и `ai_think` при терминальном состоянии игнорируются.

### 3.5 Порядок и приоритет (детерминированно)

После `advance` и `ai_think`, но **до** удаления мёртвых:

1. если живых враждебных ИИ нет — `kVictory` (latch);
2. иначе если `player.health <= 0` — запуск/продолжение defeat-countdown;
3. иначе если игрок жив и внутри `Kind=2..4` — `kReachedExit` (latch);
4. удалить мёртвых.

Порядок 1→3 отражает натив: победа ловится в `Destroy` во время движения, а
триггер перехода требует `Health > 0`. Случай «игрок и последний враг погибли
в один тик» трактуется как победа — как в `ab_Ship.pas:157-181`; это нужно
закрепить тестом. Если одновременно «все враги мертвы» и «игрок в Kind=2..4»,
побеждает `kVictory`; HUD может показать оба флага, но состояние одно.

## 4. Интеграция в World и CPU-слайс

### 4.1 Ввод на тик

`InputState` (по `ab_MainForm.pas:2744-2767`):

```cpp
struct InputState {
  bool thrust = false;       // UP
  bool reverse = false;      // DOWN
  bool brake = false;        // SQUARE
  bool turn_left = false;    // LEFT
  bool turn_right = false;   // RIGHT
  bool fire_primary = false; // CROSS (A9a-заглушка)
};
```

`apply_player_input` (начало `step`, как в нативе до `UpdateState`):

```text
if thrust:         player.thrust = 2.5      // ab_Ship.pas:362-366
else if reverse:   player.thrust = -1.8     // ab_Ship.pas:376-380
else:              player.thrust = 0        // ab_Ship.pas:369-373
if brake:          brake(player)            // ChangeSpeed(-1), ab_Ship.pas:383-386
if turn_left:      player.turn_input = -100
else if turn_right:player.turn_input = +100
else:              player.turn_input = 0
if fire_primary and placeholder_fire: request_hitscan(player)
```

`brake` — порт `TabObject.ChangeSpeed(-1)` (`ab_Object.pas:182-195`):
уменьшить модуль скорости на 1, сохранив направление; при нуле — no-op. В
`World` добавить приватный `brake(Ship&)` или обработать флаг в
`apply_player_input`.

Частота: нативный таймер — 20 мс (`ab_MainForm.pas:590`). В слайсе добавить
аккумулятор `frame_time` и шагать `World::step(input)` при накоплении
`>= 20000 us`; не более 3 шагов за кадр (защита от спирали смерти). Ввод
читается из `pad.buttons` на кадр; удержание кнопки сохраняется между тиками.
Меню и полёт конфликтуют за D-pad: ввести `bool arcade_active`, переключаемый
`SELECT`; при `arcade_active` D-pad управляет кораблём, иначе — меню
(`apply_menu_key`, `srhd_vita_slice.cpp:2593-2598`). Это UX слайса, не натива.

### 4.2 Камера

Натив каждый кадр строит камеру из `SphereViewState`
(`ab_MainForm.pas:2877-2888`, `ab_Global.pas:309-333`):

```text
D         = R + 1300                 // settled battle; ab_Global.pas:96-97
near      = D - R - 100
far       = D + R + 100
fov       = 88°                      // ab_Global.pas:99
scale     = 960                      // ширина слайса
center    = (480, 272)
cam       = unit(SphericalToVector3D(lon_v, polar_v, 1)) * D
target    = (0,0,0)
up        = unit(SphericalToVector3D(lon_v, polar_v + 90, 1))
view      = look_at(cam, target, up)
roll      = z_rotation(bearing_v)     // ab_MainForm.pas:2883
projection= perspective(near, far, fov, scale)
screen    = (480 + v.x, 272 - v.y)    // после перспективного деления
```

Для A9a:

- после спавна `view = player.state; view.bearing = 0`
  (`ab_MainForm.pas:2414-2416`);
- при `camera_follow=true` (флаг слайса) каждый тик `view.longitude/polar =
  player.state` и
  `view.bearing ≈ 0`; сглаживание `CameraFollowStep=14`
  (`ab_Global.pas:100`, `ab_MainForm.pas:2816-2826`) — A9b;
- при `camera_follow=false` — каноническая камера `lon=0,polar=90,bearing=0`
  для голденов (как текущий слайс, `srhd_vita_slice.cpp:2402-2434`);
- переход `D=21000 → 2300` (`ab_Global.pas:98`,
  `docs/a4-arcade-projection-design.md` §3.2) в A9a не нужен: стартуем сразу
  с 2300.

Реализация — небольшой `ArcadeCamera` в слайсе (не в `srhd_game_arcade`):
`project(SphericalState)` возвращает `{x,y,depth,visible}`. Golden-тест:
при канонической камере новый `project` обязан совпасть с текущей формулой
`srhd_vita_slice.cpp:2413-2434` на таблице
`docs/a4-arcade-projection-design.md` §6.2 (`max|Δ| < 1e-6`), а игрок в
`Sph(0,90)` — в `(480,272)`.

### 4.3 Маркеры кораблей

- Для каждого живого `Ship` (включая игрока) взять `state`, спроецировать
  камерой; отбросить `!visible`/за near/за горизонтом.
- Игрок при follow-камере всегда в центре; рисовать его маркер даже при
  округлении (5×5 px).
- ИИ: квадрат 3×3 или 5×5 px, цвет `{255,80,80,255}`; игрок —
  `{255,220,80,255}`. Размер можно масштабировать
  `clamp(round(6 * 2300 / (D + wz)), 2, 8)`, но для A9a достаточно 4×4.
- Маркеры рисовать **после** карты. Основной путь — не перекомпоновывать
  весь кадр: держать две маленькие текстуры-маркера (игрок/враг, 8×8),
  загруженные один раз, и вызывать `renderer.draw` в экранных координатах
  (как `art_texture`/`button_art`, `srhd_vita_slice.cpp:2698-2703`).
- Задняя полусфера и объекты вне near/far не рисуются. Offscreen-стрелки и
  подписи — A9b.

### 4.4 HUD

- Здоровье: текст `HP 200/200` и полоса 120×8 px
  (`srhd::ui::draw_text` / `fill_rect`, `srhd_vita_slice.cpp:2232,2254`).
- Цели: `HOSTILES 3`; при `kVictory` — `VICTORY`, при `kReachedExit` —
  `EXIT REACHED`, при `kDefeat` — `DEFEAT`.
- HUD-изображение 240×48 перерисовывать только при изменении `health`,
  числа живых ИИ или `ObjectiveState`, и загружать в текстуру по требованию;
  маркеры при этом рисуются каждый тик. Это дешевле полной перекомпоновки
  960×544.
- Карта: если `camera_follow=true`, карту нужно перепроецировать на каждом
  тике (камера едет). Это возвращает A4-нагрузку `13k` точек + `4.8k` линий
  (`docs/a4-arcade-projection-design.md` §6.5 п.6) на тик; при 20 тиках/с это
  допустимо, но требует замера в слайсе. Быстрый fallback A9a —
  `camera_follow=false`: карта запекается один раз
  (`srhd_vita_slice.cpp:2402-2510`), маркеры едут по ней; follow включается в
  A9b после профилирования.

Снимок для рендера: `World` не зависит от `srhd::ui`/`srhd::render`; слайс
читает `ships()`, `objective()`, `tick()` и рисует. Никаких вызовов
`UpdateVisuals` из ядра.

### 4.5 Удаление старого демо-кода

Блок `srhd_vita_slice.cpp:2512-2547` (один корабль, 10 тиков на загрузке)
заменить на:

```cpp
world.set_map(arcade_map);
world.spawn_player();
world.populate_ai(world.config().ai_ship_count);
```

и шагать `world` в цикле кадров. Лог `arcade world: tick ...` сохранить как
диагностику.

## 5. Фазы A9a/A9b

### A9a — играбельный минимум

**Scope**

1. `World`: `set_map`, RNG, `spawn_player`, `populate_ai`, `InputState`,
   `step(input)`, `brake`, `ObjectiveState`, defeat-countdown, `ai_`.
2. `sph`: без изменений (всё нужное уже есть).
3. `collision` (минимум): `clearance(state, bearing, max_distance)` по
   `Collidable`-линиям; без отражения.
4. ИИ: цель, `FollowDirectDestination`, `AvoidImmediateObstacle` с порогом
   60 и гистерезисом 80.
5. Цель/победа/поражение по §3.
6. Временный hitscan (config-gated) для достижимости «уничтожить ИИ».
7. Слайс: fixed-step 20 мс, ввод, follow-камера (или canonical fallback),
   маркеры, HUD; удалить 10-тиковое демо.
8. CMake: `src/game/arcade/ai.cpp` (если выделяется),
   `tests/game/arcade/loop_tests.cpp`.

**Файлы (предложение)**

| Файл | Содержимое |
|---|---|
| `include/srhd/game/arcade/world.hpp` | `InputState`, `ObjectiveState`, новые поля `Ship`/`WorldConfig`, `set_map`, `spawn_*`, `objective()` |
| `src/game/arcade/world.cpp` | `step(InputState)`, спавн, ввод, цель, countdown, удаление мёртвых |
| `include/srhd/game/arcade/ai.hpp` + `src/game/arcade/ai.cpp` | `ShipAi`, `ai_think`, `follow_direct_destination`, `avoid_immediate_obstacle` |
| `include/srhd/game/arcade/collision.hpp` + `src/game/arcade/collision.cpp` | `StopLineIndex::clearance` (минимум A6) |
| `tools/srhd_vita_slice.cpp` | камера, маркеры, HUD, ввод, fixed-step |
| `tests/game/arcade/loop_tests.cpp` | детерминированные тесты §5.1 |

### A9b — после играбельного минимума

- Сглаживание камеры `CameraFollowStep=14` и переход `D=21000→2300`
  (`ab_Global.pas:98-101`, `ab_MainForm.pas:2698-2725`); профилирование
  перепроекции карты; при необходимости — упрощение полигонов/линий.
- `Kind=2..4` → реальный переход/повторный спавн вместо latch; `BeginMapTransition`
  / `BeginBattleExit` (`ab_MainForm.pas:2791-2804`).
- Полный набор манёвров и `ScoreApproach/CloseEvasion/Flanking/ReverseTurn/
  FollowReverse` (`ab_ShipAI.pas:509-551`, `779-883`); маршруты `FollowRoute`
  (`ab_ShipAI.pas:719-761`); `TargetPathClear`/`IsBlocked`.
- Полное оружие: `weapon.hpp`, `Projectile`, W01–W18 по
  `docs/a6-arcade-weapons-design.md`; удалить hitscan-заглушку.
- Стены/барьеры, `repel_overlaps`, отражение от stop-линий
  (`docs/a6-arcade-collision-design.md`).
- Награды, `TabItem`, бонусы, retreat, damaged-zone avoidance
  (`ab_ShipAI.pas:559-630`).
- Offscreen-маркеры/подписи, спрайты `GAI`, звуки, палитры, `WorldImage`
  (см. `docs/a5-arcade-ships-physics-plan.md` §5 «Что не моделируется»).
- Кампанийный профиль: `Danger`, kill-count, tech-level, богатство,
  `GetPlayer` вместо фиксированных статов (`ab_Space.pas:199-242`).

## 5.1 Детерминированные тесты A9a

Все тесты — host, без GOG-файлов; миры создаются с явным `seed`. Случайность
только в `World::rng_*`; `step` не читает время.

**Спавн**

- Игрок всегда в зоне `Kind=1`, если она есть; иначе в `Kind=0`; иначе в
  центре — проверить все три ветки на синтетической карте.
- 3 ИИ имеют `team=1`, `ai_enabled=true`, игрок — `team=0`.
- Позиция каждого корабля внутри радиуса своей зоны:
  `spherical_distance <= radius_units + eps`.
- Два мира с одним seed дают одинаковые `state` после спавна; с разными —
  различаются.
- `populate_ai(0)` не добавляет кораблей; `spawn_player` при пустых зонах
  ставит `(0,90)`.

**ИИ**

- Цель — ближайший живой враг; при убийстве цели выбирается следующий.
- Для сконструированной геометрии `delta=0` → `thrust=2.5`;
  `|delta|=45` → `thrust≈0`; `|delta|=90` → `thrust=0`.
- `turn_input` не превышает `±turn_speed` после `step` (кламп
  `world.cpp:15-21`).
- Обход: линия на расстоянии 50 впереди → включается `Avoid`, знак поворота
  в сторону большего просвета; линия на 61 → `Approach`.
- Гистерезис: после ухода препятствия на 70 `Avoid` сохраняется, на 81 —
  сбрасывается.
- Задержка 1 тик: после `spawn` первый `step` с `ai_think` не меняет
  `velocity` ИИ от его решения (решение применяется на следующем тике).
- ИИ не проходит сквозь линию за N тиков на синтетической карте (если
  `clearance` подключён).

**Цель/победа/поражение**

- Вход в `Kind=2..4` даёт `kReachedExit` ровно один раз; повторный тик внутри
  зоны состояние не меняет.
- Уничтожение последнего ИИ (вручную `health=0`) → `kVictory`; `thrust` и
  `turn_input` игрока обнулены.
- `player.health=0` → `defeat_started`, ровно через 150 `step` →
  `kDefeat`; до этого `kActive`.
- Игрок и последний ИИ мертвы в один тик → `kVictory` (нативное поведение
  `ab_Ship.pas:157-181`).
- Игрок в `Kind=2..4` в тик смерти → не `kReachedExit` (нужен `health>0`,
  `ab_MainForm.pas:2791-2792`).

**Рендер/камера (host-проверки без GPU)**

- Каноническая камера: проекция совпадает с текущей формулой
  `srhd_vita_slice.cpp:2413-2434` на таблице A4 §6.2; игрок `Sph(0,90)` →
  `(480,272)`.
- Follow-камера: после спавна и `view=player.state` игрок проецируется в
  центр `(480,272)`; маркер ближайшего ИИ на экране.
- Игрок за камерой/на задней полусфере → `visible=false`.
- HUD-снимок: `HOSTILES` убывает после смерти ИИ; `HP` меняется после урона.

**Детерминизм/производительность**

- Replay: 1000 тиков фиксированного `InputState` (например, «вперёд и
  влево») с одним seed → хеш `(state, velocity, health, objective, tick)`
  совпадает у двух миров.
- 10 000 тиков со случайными входами → нет NaN/Inf, все координаты
  конечны.
- 100 ИИ × 10 000 тиков — без аллокаций в горячем цикле (кроме спавна/
  удаления); замер `step` на host.

## 6. Отложено (явно вне A9a)

- Полный набор из пяти боевых манёвров и `Score*` (`ab_ShipAI.pas:509-551`).
- `FollowRoute`, `IsBlocked`, маршруты по зонам (`ab_ShipAI.pas:660-761`).
- Полное оружие/снаряды/ammo/recharge/`Disrupt` — `docs/a6-arcade-weapons-design.md`.
- Стены `Kind=5/6..8`, здоровье барьеров, `repel_overlaps`, отражение от
  stop-линий (`docs/a6-arcade-collision-design.md`).
- Бонусы, `TabItem`, retreat, damaged-zone avoidance, not-invisible
  (`ab_ShipAI.pas:559-630`).
- Награды, достижения, `TabSpace.PopulateObjects` с `Danger`
  (`ab_Space.pas:188-278`).
- Кампанийные статы игрока/ИИ, `GalaxyDifficultyTuning`, артефакты.
- Переход карты, `BeginBattleExit`, повторный спавн (A9b).
- GAI-спрайты, хвосты, звуки, offscreen-маркеры, подписи, палитры,
  `WorldImage`.
- Сглаживание камеры и переход `D=21000→2300` (A9b).

## 7. Открытые вопросы

1. **A6 collision в A9a.** Тянуть минимальный `clearance` в A9a (нужен для
   обхода) или оставить ИИ без обхода до A6? План предполагает первое;
   иначе «obstacle avoidance threshold» тестируется только на синтетике.
2. **Формат команд.** Достаточно ли `team=0/1` и «все ИИ против игрока» для
   первого среза, или нужен battle-royale `ab_MainForm.pas:2269-2280` уже в
   A9a? Второе усложняет выбор цели и победу.
3. **Камера в A9a.** Включать follow сразу (перепроекция карты каждый тик)
   или стартовать с канонической камеры и включить follow в A9b? Нужен замер
   `13k` точек + `4.8k` линий на Vita3K.
4. **Задержка ИИ.** Сохранять нативные 1 тик (`ab_ShipAI.pas:397-433`) или
   решать до `advance` для отзывчивости? План сохраняет 1 тик.
5. **Поражение.** Реализовывать countdown 150 тиков
   (`ab_MainForm.pas:370,2511-2538`) или немедленный `kDefeat`? План —
   countdown, чтобы был тест и время на маркеры.
6. **Приоритет при одновременном событии.** «Все враги мертвы» + «игрок в
   Kind=2..4» → `kVictory` (по нативу). Подтвердить, что это ожидаемое
   поведение слайса.
7. **Hitscan-заглушка.** Оставлять её в A9a (иначе «уничтожить ИИ» не
   играбельно) или считать, что победа достижима только через `Kind=2..4`, а
   уничтожение ИИ проверять тестом? План — заглушка, config-gated.
8. **Карта для среза.** `2Stars.map` содержит нужные `Kind=1/0/2..4` зоны?
   Если нет — нужен fallback/другая карта или синтетические зоны в тестах.
9. **Метки.** Подтвердить, что аркадные подфазы называются A9a/A9b и не
   конфликтуют с `docs/agent-execution-plan.md` (там A5–A7 — другие задачи).
