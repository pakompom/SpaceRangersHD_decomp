# A7b — план реализации расталкивания перекрытий (`repel_overlaps`)

Код-level план по мотивам `docs/a7b-repel-overlaps-design.md`. В этом
документе только проектирование: `port/cpp` и существующие документы не
меняются. Нумерация нативных строк — по локальному
`source/arcade` (в design-документе приведены номера release-дерева
`ab_Ship.pas:806` и т.п., логика и адрес `$6618AC` те же).

Обозначения: `ab_Ship.pas:804` — строка `source/arcade/ab_Ship.pas`;
`world.cpp:431` — строка `port/cpp/src/game/arcade/world.cpp`.

## 0. Краткая сводка

- Добавить приватный `void World::repel_overlaps();` в `world.hpp` рядом с
  `advance` (`world.hpp:100-101`) и реализовать в `world.cpp` после
  `World::advance` (`world.cpp:182`).
- Условие: оба объекта живы (`alive`, `health > 0`), сумма `zone_radius`
  строго больше сферической дистанции, дистанция строго больше нуля.
- Скорость заменяется на `max(1, |v|/2)` в направлении от `other` к `obj`;
  позиции не меняются, масса не участвует.
- Внутренний цикл без `break`: при нескольких перекрытиях побеждает
  последний `other` в `ships_`, скорость делится на два на каждом попадании.
- Вызов — только при чётном `tick_`, после `advance` и обработки попаданий
  снарядов: `if ((tick_ & 1) == 0) { resolve_projectile_hits();
  repel_overlaps(); }`.
- Тесты — детерминированные, в `arcade_world_tests`
  (`port/cpp/tests/game/arcade/world_tests.cpp`, CMake:453-456), на
  `WorldConfig::low_speed_drag = 0` и `high_speed_drag = 0`.

## 1. Точное условие и формула

### 1.1 Фильтры объектов

Нативный внешний фильтр (`ab_Ship.pas:808`):

```pascal
if (Obj is TabHit) and (TabHit(Obj).Health > 0) and Obj.Active and not (Obj is TabWall) then
```

Нативный внутренний фильтр (`ab_Ship.pas:813-814`):

```pascal
if (Obj <> Other) and (Other is TabHit) and (TabHit(Other).Health > 0)
  and Other.Active and ((not (Other is TabWall)) or (Other.ZoneRadius > 1)) then
```

В порте `ships_` содержит только корабли (`world.hpp:107`), стен и
`Collidable` в списке нет. Поля-аналоги:

| Натив | Порт | Строка порта |
|---|---|---|
| `TabHit` | `Ship` | `world.hpp:42` |
| `Health > 0` | `health > 0.0` | `world.hpp:55` |
| `Active` | `alive` | `world.hpp:65` |
| `ZoneRadius` | `zone_radius` | `world.hpp:58` |
| `Velocity.X/Y` | `velocity_x/y` | `world.hpp:44-45` |
| `State` | `state` | `world.hpp:43` |

Поэтому в порте фильтр сводится к:

```cpp
if (!obj.alive || !(obj.health > 0.0)) continue;
...
if (!other.alive || !(other.health > 0.0)) continue;
```

`Collidable` намеренно не проверяется: в оригинале он влияет только на
`CollidesWith`, а расталкивание использует геометрию зон
(`docs/a7b-repel-overlaps-design.md`, §1.1). `collision_radius` также не
используется — только `zone_radius`.

### 1.2 Дистанция и пеленг

Дистанция в порте — `spherical_distance`
(`sph.hpp:15-16`, реализация `sph.cpp:52-63`). Она эквивалентна нативному
`ComputeSphericalBearingAndDistance` с `SourceBearing = 0`
(`ab_Global.pas:261-272`): та же формула большого круга, тот же
`clamp(-1,1)` и `acos` (`sph.cpp:58-62`).

Пеленг `obj -> other` — `bearing_to` (`sph.hpp:19`, реализация
`sph.cpp:65-87`). Он возвращает абсолютный пеленг `[0,360)` и повторяет
нативную ветку `ComputeSphericalBearingAndDistance`:
`acos` от `value` и смену знака по
`HeadingDifferenceDegrees(SourceLongitude, TargetLongitude)`
(`sph.cpp:82-86`, натив `ab_Global.pas:278-283`). Направление «от `other` к
`obj` получается как `wrap_heading(bearing_to(obj, other) + 180.0)`
(`wrap_heading` — `sph.hpp:11`, `sph.cpp:25-31`).

### 1.3 Условие перекрытия

Натив (`ab_Ship.pas:818`):

```pascal
if (Obj.ZoneRadius + Other.ZoneRadius > Distance) and (Distance > 0) then
```

В порте:

```cpp
const double distance =
    spherical_distance(obj.state, other.state, config_.sphere_radius);
if (!(obj.zone_radius + other.zone_radius > distance) ||
    !(distance > 0.0)) {
  continue;
}
```

Существенно:

- сравнение **строгое** `>`: равенство сумме радиусов расталкивания не
  вызывает;
- `distance > 0` защищает от деления на `sin(0)`/неопределённого пеленга
  при совпадающих позициях (`sph.cpp:75-77` возвращает `0`, но условие всё
  равно должно отсечь такой случай);
- используется `config_.sphere_radius` (`world.hpp:11`, по умолчанию `1000`),
  как нативный `SphereRadius` (`ab_Global.pas:92`).

### 1.4 Формула скорости

Натив (`ab_Ship.pas:820-823`):

```pascal
Speed := Max(1, Sqrt(Sqr(Obj.Velocity.X) + Sqr(Obj.Velocity.Y)) / 2);
Bearing := HeadingDegreesToRadians(WrapHeadingDegrees(Bearing + 180));
Obj.Velocity.X := Sin(Bearing) * Speed;
Obj.Velocity.Y := -Cos(Bearing) * Speed;
```

В порте:

```cpp
double speed = std::sqrt(obj.velocity_x * obj.velocity_x +
                         obj.velocity_y * obj.velocity_y) / 2.0;
if (speed < 1.0) {
  speed = 1.0;
}
const double away =
    radians(wrap_heading(bearing_to(obj.state, other.state) + 180.0));
obj.velocity_x = std::sin(away) * speed;
obj.velocity_y = -std::cos(away) * speed;
```

`radians` — локальный помощник в `world.cpp:11`. Соглашение
`vx = sin(bearing) * speed`, `vy = -cos(bearing) * speed` уже используется в
порте при выстреле (`world.cpp:201-203`) и при восстановлении курса из
скорости (`world.cpp:120`), поэтому формула совместима с остальной физикой.

Скорость именно **заменяется**, позиция `state` не меняется. Масса не
участвует. Демпфирование — только множитель `1/2` с полом `1`; штатный drag
применится на следующем `advance` (`world.cpp:100-118`).

## 2. Порядок и чётность

### 2.1 Чётность тика

Натив (`ab_Ship.pas:804`):

```pascal
if (ArcadeTickCount and 1) <> 0 then Exit;
```

`ArcadeTickCount` увеличивается в начале такта, до `UpdateState`/`Advance`
(`ab_MainForm.pas:2716`), а `ab_Ship_RepelOverlaps` вызывается в самом конце
такта (`ab_MainForm.pas:2913`). Значит, расталкивание идёт на чётных тиках
уже после движения этого тика.

В порте `World::step` делает `++tick_` первым действием
(`world.cpp:422`), затем `update_state` (`world.cpp:424-426`) и `advance`
(`world.cpp:427-429`). После `advance` значение `tick_` равно нативному
`ArcadeTickCount`, поэтому условие вызова:

```cpp
if ((tick_ & 1) == 0) {
  ...
}
```

На первом `step` `tick_ == 1` — расталкивания нет; на втором
`tick_ == 2` — есть. Тот же паритет уже используется для попаданий
снарядов (`world.cpp:431`), так что `repel_overlaps()` логично выполнять в
том же чётном блоке после `resolve_projectile_hits()`.

### 2.2 Обход без `break`: «последний `other` побеждает»

Натив обходит `FirstArcadeObject`/`Next` (`ab_Ship.pas:805-831`).
Внутренний цикл **не прерывается** после первого перекрытия
(`ab_Ship.pas:810-828`): для одного `obj` проверяются все `other`, а
`Other := Other.Next` стоит в конце тела (`ab_Ship.pas:827`).

Следствия, которые нужно сохранить в порте:

- `other` только читается; меняется `velocity` исключительно у `obj`,
  поэтому каждый корабль получает новую скорость ровно один раз за тик —
  в своей итерации внешнего цикла;
- при нескольких перекрытиях итоговое направление задаёт **последний**
  подходящий `other` в порядке `ships_`;
- так как на каждом совпадении читается уже обновлённая `velocity`,
  скорость последовательно делится на два (с полом `1`), а не вычисляется
  один раз от исходной.

В порте порядок `ships_` — порядок добавления (`std::vector`,
`world.hpp:107`), поэтому поведение детерминировано. Нельзя добавлять
`break` после первого перекрытия, если нужна fidelity с оригиналом.

### 2.3 Место относительно других систем

Нативный порядок в такте:

1. `Inc(ArcadeTickCount)` — `ab_MainForm.pas:2716`;
2. `Obj.UpdateState` для всех — `ab_MainForm.pas:2745`;
3. `Obj.Advance` для всех, с удалением `DeletionPending` —
   `ab_MainForm.pas:2752-2753` и далее;
4. коллизии снарядов — внутри `Advance` снаряда, до конца такта;
5. `ab_Ship_RepelOverlaps` — `ab_MainForm.pas:2913`.

В порте:

1. `++tick_` — `world.cpp:422`;
2. `update_ai()`, затем `update_state` — `world.cpp:423-426`;
3. `advance` — `world.cpp:427-429`;
4. `advance_projectiles()` — `world.cpp:430`;
5. `resolve_projectile_hits()` на чётных тиках — `world.cpp:431-433`;
6. `repel_overlaps()` — сразу после попаданий, в том же чётном блоке.

Если в порте появится удаление мёртвых кораблей, его нужно выполнить до
`repel_overlaps()`: натив удаляет `DeletionPending` в цикле `Advance`
(`ab_MainForm.pas:2753`) и только потом расталкивает. Сейчас роль удаления
частично играет фильтр `health > 0` / `alive`.

## 3. Предлагаемые изменения в порте

### 3.1 `world.hpp`

Добавить объявление рядом с `advance` (`world.hpp:100-101`):

```cpp
 private:
  void update_state(Ship& ship);
  void advance(Ship& ship);
  void repel_overlaps();
  void update_ai();
```

### 3.2 `World::repel_overlaps()` в `world.cpp`

Разместить после тела `World::advance` (перед `World::fire`,
`world.cpp:184`) или рядом с другими приватными методами. Реализация:

```cpp
void World::repel_overlaps() {
  for (Ship& obj : ships_) {
    if (!obj.alive || !(obj.health > 0.0)) {
      continue;
    }
    for (Ship& other : ships_) {
      if (&obj == &other) {
        continue;
      }
      if (!other.alive || !(other.health > 0.0)) {
        continue;
      }
      const double distance =
          spherical_distance(obj.state, other.state, config_.sphere_radius);
      if (!(obj.zone_radius + other.zone_radius > distance) ||
          !(distance > 0.0)) {
        continue;
      }
      double speed = std::sqrt(obj.velocity_x * obj.velocity_x +
                               obj.velocity_y * obj.velocity_y) / 2.0;
      if (speed < 1.0) {
        speed = 1.0;
      }
      const double away =
          radians(wrap_heading(bearing_to(obj.state, other.state) + 180.0));
      obj.velocity_x = std::sin(away) * speed;
      obj.velocity_y = -std::cos(away) * speed;
    }
  }
}
```

`std::sqrt`, `std::sin`, `std::cos` уже доступны через `<cmath>`
(`world.cpp:6`). `spherical_distance`, `bearing_to`, `wrap_heading` уже
подключены через `world.hpp:4` и `sph.hpp`.

### 3.3 Вызов в `World::step`

Изменить конец `World::step` (`world.cpp:421-434`):

```cpp
void World::step() {
  ++tick_;
  update_ai();
  for (Ship& ship : ships_) {
    update_state(ship);
  }
  for (Ship& ship : ships_) {
    advance(ship);
  }
  advance_projectiles();
  if ((tick_ & 1) == 0) {
    resolve_projectile_hits();
    repel_overlaps();
  }
}
```

Это сохраняет нативный порядок: после всех `UpdateState`/`Advance` и после
обработки попаданий, но до следующего такта. Мёртвые после
`resolve_projectile_hits()` корабли (`world.cpp:406-409`) уже не попадут в
расталкивание.

## 4. Детерминированные тесты

### 4.1 Куда добавлять

Файл: `port/cpp/tests/game/arcade/world_tests.cpp`. Цель уже собрана и
зарегистрирована в `port/cpp/CMakeLists.txt:453-456`. Использовать
существующие `check`/`check_near` (`world_tests.cpp:9-16`) и стиль
`test_world` (`world_tests.cpp:36-151`). Новую функцию
`test_repel_overlaps()` вызвать из `main` после `test_world()`
(`world_tests.cpp:155-160`).

Во всех тестах:

```cpp
WorldConfig config;
config.low_speed_drag = 0.0;
config.high_speed_drag = 0.0;
```

Корабли — не `is_player`, без `ai_enabled`, без `thrust`/`turn_input`, чтобы
`advance` не добавлял сил и не менял курс. `max_speed` по умолчанию `5.0`
(`world.hpp:50`); если тесту нужна скорость больше, её надо поднять явно.

### 4.2 Чётность и отсутствие движения при расталкивании

Два корабля в покое, одинаковый полюс:

```text
a.state = {longitude 0.0,   polar 90, bearing 0}
b.state = {longitude 0.1,   polar 90, bearing 0}
a.zone_radius = b.zone_radius = 5.4
```

При `R = 1000` дистанция `≈ 1.745`, что меньше `10.8`.

Проверки:

- после первого `step()`: `tick() == 1`, `a.velocity_x/y == 0`,
  `b.velocity_x/y == 0`, состояния равны начальным с точностью `1e-12`;
- после второго `step()`: `tick() == 2`, `a.velocity ≈ (-1, 0)`,
  `b.velocity ≈ (+1, 0)` (допуск `1e-9`), состояния всё ещё равны начальным:
  расталкивание меняет только скорость.

Направления: `bearing_to(a,b) = 90°`, `away = 270°`; `bearing_to(b,a) = 270°`,
`away = 90°`.

### 4.3 Равные и разные радиусы

- **Равные радиусы.** Продолжить сценарий §4.2 на 20–40 тиков. Проверить,
  что в конце
  `spherical_distance(a.state, b.state, R) > a.zone_radius + b.zone_radius`,
  состояния конечны, а на чётных тиках скорости направлены наружу.
- **Разные радиусы.** Отдельные миры с одинаковыми позициями:
  `a.zone_radius = 8.0`, `b.zone_radius = 1.0` (сумма `9.0 > 1.745`) и
  `a.zone_radius = b.zone_radius = 5.4`. После второго `step()` скорости
  должны совпасть с точностью `1e-12`: радиусы влияют только на порог, но не
  на величину `max(1, |v|/2)` и не на направление.
- **Порог по сумме.** При `a.zone_radius = 1.0`, `b.zone_radius = 1.0` и
  дистанции `1.745` (`2.0 < 1.745` неверно, поэтому перекрытия нет) скорости
  остаются нулевыми после двух `step()`. Лучше взять заведомо
  неперекрывающуюся пару: `longitude 0` и `longitude 1.0` при
  `polar = 90` дают `≈ 17.45`, суммы `2.0` недостаточно.

### 4.4 No-op: равенство, нулевая дистанция, мёртвый объект

- **Равенство сумме.** Вычислить `D = spherical_distance(a.state, b.state, R)`
  тем же вызовом, что и `World`. Поставить
  `a.zone_radius = b.zone_radius = D / 2.0 - 1e-6` — расталкивания быть не
  должно (сумма меньше `D`). В свежем мире с
  `a.zone_radius = D / 2.0 + 1e-6` — должно быть. Из-за округления `r + r`
  проверять «равенство» через `±1e-6`, а не полагаться на точное
  представление.
- **Нулевая дистанция.** `b.state = a.state`, `a.zone_radius = b.zone_radius =
  5.4`. После двух `step()` скорости обоих остаются `0` (защита
  `distance > 0`, `ab_Ship.pas:818`).
- **Мёртвый `other`.** Позиции перекрываются, но `b.health = 0.0` (или
  `b.alive = false`). После двух `step()` скорости `a` и `b` остаются `0`:
  `b` не участвует ни как `obj`, ни как `other`.
- **Мёртвый `obj`.** `a.health = 0.0`, `b` живой и перекрывается. Скорости
  обоих остаются `0`: `a` пропускается внешним фильтром, `b` не видит `a`
  внутренним.

### 4.5 Порядок: последний `other` и повторное деление скорости

Три корабля в порядке `a, b, c`:

```text
a.state = {longitude 0.0,  polar 90}; a.velocity_x = 8.0; a.max_speed = 100.0
b.state = {longitude 0.1,  polar 90}
c.state = {longitude 359.9, polar 90}
a.zone_radius = b.zone_radius = c.zone_radius = 100.0
```

`b` находится восточнее `a`, `c` — западнее. На первом `step()` `a`
продвигается на `8` единиц на восток, но при радиусах `100` перекрытие с
`b` и `c` сохраняется. На втором `step()`:

- для `a` перебираются `b`, затем `c`; побеждает последний — `c`, поэтому
  направление «от `c`» — на восток, `a.velocity_x > 0`;
- скорость `a` делится дважды: `8 / 2 / 2 = 2.0`
  (допуск `1e-9`);
- проверка `a.velocity_x > 0` отличает «последний побеждает» от варианта с
  `break` после `b`, где `a` ушёл бы на запад.

Если радиусы `100` неудобны, можно уменьшить начальную скорость до `4.0` и
взять радиусы `50.0`; важно, чтобы после первого `advance` перекрытие с
обоими `other` ещё существовало.

### 4.6 Детерминизм

Два независимых `World` с одинаковым набором из трёх перекрывающихся
кораблей (например, долготы `0`, `0.1`, `359.9`, `polar = 90`,
`zone_radius = 5.4`). Прогнать по `100` тиков. Сравнить
`state.longitude`, `state.polar`, `state.bearing`, `velocity_x`,
`velocity_y` с допуском `1e-12`. Ожидается полное совпадение:
`repel_overlaps()` не использует RNG, а порядок `ships_` детерминирован.
Дополнительно проверить, что перестановка кораблей меняет выбор
«последнего» перекрытия (см. §4.5), но не ломает конечность и детерминизм.

### 4.7 Сборка и запуск

```sh
cmake --build <build-dir> --target arcade_world_tests
ctest --test-dir <build-dir> -R arcade_world_tests --output-on-failure
```

## 5. Открытые вопросы

- `alive` или `health > 0` как основной фильтр? Сейчас в порте они
  согласованы (смерть выставляет `alive = false` при `health <= 0`,
  `world.cpp:406-409`), но нативный `Active` может быть `False` при
  `Health > 0`; для fidelity стоит оставить оба условия.
- Нужны ли статические «стены» как объекты с `zone_radius > 1`? В порте
  `ships_` хранит только корабли, поэтому внутреннее исключение стен
  (`ab_Ship.pas:813-814`) пока не воспроизводится.
- Нужна ли бит-в-бит точность `Single` для `WrapHeadingDegrees`/`Velocity`?
  Порт хранит `double` (`world.hpp:44-45`); для golden-тестов это может
  потребовать приведения на границе.
- Портировать ли побочный эффект `NoticeCollision`
  (`ab_Ship.pas:824`) для ИИ? Он требует `AvoidanceZone`/RNG и не влияет на
  физику; в текущем плане не реализуется.
- Оставить ли нативное «последний `other` побеждает» и повторное деление
  скорости, или для порта делать агрегацию импульсов? Для fidelity —
  оставить как в оригинале.
- Где вызывать `repel_overlaps()` после будущих систем (удаление мёртвых,
  ИИ, проверка попаданий)? Нативный порядок — после `Advance`/удаления и
  после коллизий снарядов, в конце такта.
