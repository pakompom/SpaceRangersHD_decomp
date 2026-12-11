# A7b — аркада: расталкивание перекрывающихся кораблей (`RepelOverlaps`)

Проектировочный документ, не срез: код `port/cpp` и существующие документы не
менялись, создан только этот файл. Исследование по
`SRHDW-release-2025-10-13/source/arcade` (`ab_Ship.pas`, `ab_Object.pas`,
`ab_Global.pas`, `ab_Hit.pas`, `abWall.pas`, `ab_MainForm.pas`,
`aMyFunction.pas`) против порта `port/cpp` (`world.hpp`, `world.cpp`,
`sph.hpp`, `sph.cpp`, `arcade_world_tests`).

Обозначения: `ab_Ship.pas:806` — строка Pascal из release-дерева;
`world.cpp:183` — строка порта. Углы — градусы, долгота `[0,360)`, полярный
угол `0..180`, курс (`bearing`) — по часовой стрелке, 0 — «вверх»
(`ab_Global.pas:29-35`). Расстояния — arc units на сфере `SphereRadius`
(по умолчанию 1000, `ab_Global.pas:95`).

> В репозиторном `source/arcade/ab_Ship.pas` та же логика лежит в
> `798-839` с адресом `$6618AC`; ниже цитаты по release-дереву, указанному в
> задаче (`$68A2C0`). Тело функции идентично.

## 0. Краткие выводы

- Расталкивание **не двигает позиции**: оно заменяет `Velocity` объекта
  `Obj`, поэтому эффект виден только на следующем `Advance`.
- Порог перекрытия — сумма **`ZoneRadius`**, а не `CollisionRadius`:
  `Obj.ZoneRadius + Other.ZoneRadius > Distance` (`ab_Ship.pas:824`). У
  корабля `ZoneRadius = 0.9 * CollisionRadius` (`ab_Ship.pas:230-231`,
  `246-247`).
- Учитываются только `TabHit` с `Health > 0` и `Active`; `Collidable` **не
  проверяется** (`ab_Ship.pas:811-819`). Внешний объект не может быть
  `TabWall`; стена может быть только `Other` и только при
  `ZoneRadius > 1` (`ab_Ship.pas:813,819`).
- Новая скорость: `Speed = Max(1, |Velocity| / 2)`, направление — строго от
  `Other` к `Obj` (`ab_Ship.pas:826-829`). Масса не используется.
- Функция выполняется только при чётном `ArcadeTickCount`
  (`ab_Ship.pas:806`), в конце `TimerTakt` после всех `UpdateState`/`Advance`
  (`ab_MainForm.pas:2743,2772-2789,2940`).
- Обход — в порядке связного списка объектов; для одного `Obj` перебираются
  **все** `Other` без `Break`, поэтому при нескольких перекрытиях итоговое
  направление задаёт последний подходящий `Other`, а скорость может
  уменьшаться вдвое несколько раз (`ab_Ship.pas:808-837`).
- Для порта достаточно `World::repel_overlaps()` после цикла `advance` при
  `(tick_ & 1) == 0`; текущая модель `Ship` не содержит стен и `Active`,
  поэтому фильтры пока сводятся к `health > 0`.

## 1. Точное условие и формула

### 1.1 Фильтры объектов

Оригинал (`ab_Ship.pas:806-819`):

```pascal
if (ArcadeTickCount and 1) = 0 then
begin
  Obj := FirstArcadeObject;
  while Obj <> nil do
  begin
    if (Obj is TabHit) and (TabHit(Obj).Health > 0) then
      if Obj.Active then
        if not (Obj is TabWall) then
        begin
          Other := FirstArcadeObject;
          while Other <> nil do
          begin
            if (Obj <> Other) and (Other is TabHit) and (TabHit(Other).Health > 0)
              and Other.Active and ((not (Other is TabWall)) or (Other.ZoneRadius > 1)) then
```

| Объект | Может быть `Obj` | Может быть `Other` | Источник |
|---|---|---|---|
| `TabShip` / `TabShipAI`, `Health > 0`, `Active` | да | да | `ab_Ship.pas:811-819` |
| `TabWall`, `Health > 0`, `Active`, `ZoneRadius > 1` | нет | да | `ab_Ship.pas:813,819` |
| `TabWall` с `ZoneRadius <= 1` | нет | нет | `ab_Ship.pas:819` |
| прочие `TabHit` (не стены) | да | да | `ab_Ship.pas:811-819` |
| `TabItem` (`TabObject`, не `TabHit`) | нет | нет | `ab_Item.pas:10,50-51` |
| снаряды `TabW01..TabW18` (`TabObject`, не `TabHit`) | нет | нет | `ab_W01.pas:10`, `ab_W08.pas:10` |

Важно: фильтр использует `Health`/`Active`/класс, но **не** `Collidable`.
`Collidable` влияет только на `CollidesWith` (`ab_Object.pas:195-214`), то
есть на попадания снарядов, а не на расталкивание. Поэтому «перекрытие» здесь
— это геометрическое перекрытие зон, а не коллизионный круг.

### 1.2 Расстояние и пеленг

Расстояние и направление считает
`ComputeSphericalBearingAndDistance` (`ab_Global.pas:259-281`), вызов —
`ab_Ship.pas:821-823`:

```pascal
ComputeSphericalBearingAndDistance(Bearing, Distance,
  Obj.State.LongitudeDegrees, Obj.State.PolarAngleDegrees, 0,
  Other.State.LongitudeDegrees, Other.State.PolarAngleDegrees, SphereRadius);
```

Пусть \(\lambda_o,\phi_o\) — долгота и полярный угол `Obj`,
\(\lambda_t,\phi_t\) — `Other`, \(R = \text{SphereRadius}\). Тогда:

\[
\Delta\lambda = \operatorname{wrap}_{360}(\lambda_t-\lambda_o),
\qquad
c = \cos\phi_t\cos\phi_o+\sin\phi_t\sin\phi_o\cos\Delta\lambda
\]

\[
c = \operatorname{clamp}(c,-1,1),\qquad
\theta=\arccos c,\qquad
D = R\,\theta
\]

Это длина дуги большого круга. Далее вычисляется начальный пеленг
`Obj -> Other`:

\[
u = \frac{\sin\phi_o\cos\phi_t-\cos\phi_o\sin\phi_t\cos\Delta\lambda}{\sin\theta}
\]

\[
\beta = \arccos(\operatorname{clamp}(u,-1,1))
\]

Если `HeadingDifferenceDegrees(λo, λt) < 0`, то \(\beta\) меняет знак
(`ab_Global.pas:279`). Затем `RadiansToHeadingDegrees` переводит его в
`[0,360)` (`aMyFunction.pas:384-390`). В `ab_Ship.pas` вызов идёт с
`SourceBearingDegrees = 0`, поэтому `Bearing` — это
`HeadingDifferenceDegrees(0, B)`, то есть знаковый кратчайший поворот от
«севера», а не обязательно абсолютный пеленг. Для направления «от `Other`»
это не важно: `WrapHeadingDegrees(Bearing + 180)` даёт то же, что
`wrap_heading(B_abs + 180)`.

### 1.3 Условие перекрытия и изменение скорости

Условие (`ab_Ship.pas:824`):

```pascal
if (Obj.ZoneRadius + Other.ZoneRadius > Distance) and (Distance > 0) then
```

То есть строго `>`; равенство сумме радиусов **не** вызывает расталкивания.
Нулевая дистанция (совпадающие позиции) также пропускается, чтобы не делить
на ноль при вычислении пеленга. Используются именно `ZoneRadius`, не
`CollisionRadius` и не `Collidable`.

Формула (`ab_Ship.pas:826-829`):

```pascal
Speed := Max(1, Sqrt(Sqr(Obj.Velocity.X) + Sqr(Obj.Velocity.Y)) / 2);
Bearing := HeadingDegreesToRadians(WrapHeadingDegrees(Bearing + 180));
Obj.Velocity.X := Sin(Bearing) * Speed;
Obj.Velocity.Y := -Cos(Bearing) * Speed;
```

В нотации:

\[
s = \max\left(1,\frac{\sqrt{v_x^2+v_y^2}}{2}\right),
\qquad
A = \operatorname{wrap}_{360}(B+180^\circ)
\]

\[
v_x' = s\sin(\operatorname{rad}A),\qquad
v_y' = -s\cos(\operatorname{rad}A)
\]

где \(B\) — пеленг `Obj -> Other`. `A` направлен от `Other` к `Obj`.
Скорость **заменяется**, а не прибавляется; позиция `State` не меняется.
Масса, импульс и сохранение импульса не участвуют. Демпфирования как
отдельного коэффициента нет: роль демпфера играет множитель `1/2` с полом
`1`. Штатное сопротивление (`SphereLowSpeedDrag`/`SphereHighSpeedDrag`)
применится позже, в следующем `Advance` (`ab_Object.pas:310-315`).

Множитель `1/2` действует на текущую скорость. Если у `Obj` несколько
перекрытий в одном вызове, то в каждом следующем сравнении скорость уже
новая, поэтому она последовательно делится на два, пока не упрётся в `1`
(`ab_Ship.pas:826`).

### 1.4 Точность

`WrapHeadingDegrees` принимает и возвращает `Single`
(`aMyFunction.pas:419-425`), а `Velocity` в `TabObject` — `TPointF` из
`Single` (`ab_Object.pas:17`). Поэтому нативное направление и компоненты
скорости проходят через `Single`. Порт хранит `velocity_x/y` как `double`
(`world.hpp:21-22`). Для обычных тестов это несущественно, но для
бит-в-бит сверки с нативом нужно повторить приведение к `float` на границе
`WrapHeadingDegrees`/`Velocity`.

## 2. Порядок, чётность и взаимодействие с другими коллизиями

### 2.1 Чётность тика

Внутри функции стоит `(ArcadeTickCount and 1) = 0` (`ab_Ship.pas:806`).
`ArcadeTickCount` увеличивается в `TimerTakt` перед `UpdateState`/`Advance`
(`ab_MainForm.pas:2740-2743`), а `ab_Ship_RepelOverlaps` вызывается в самом
конце тика, после `UpdateVisuals` и звуков (`ab_MainForm.pas:2915-2940`).
Следовательно, расталкивание выполняется на тиках, где
`ArcadeTickCount` чётный, уже **после** движения этого тика.

В порте `World::step` делает `++tick_` в начале (`world.cpp:183-190`), так
что после `advance` значение `tick_` равно нативному `ArcadeTickCount`.
Поэтому условие вызова: `if ((tick_ & 1) == 0) repel_overlaps();`. На первом
`step` `tick_ == 1` — расталкивания нет, на втором — есть.

Вызов также защищён `if not SimulationPaused` (`ab_MainForm.pas:2940`);
порт вызывает `World::step` только когда симуляция не на паузе.

### 2.2 Порядок обхода

- Внешний и внутренний циклы идут по `FirstArcadeObject`/`Next`, то есть в
  порядке добавления объектов (`ab_Ship.pas:808-837`, `ab_Object.pas:396-405`).
- Внутренний цикл не прерывается после первого перекрытия. Для одного `Obj`
  проверяются все `Other`; итоговое направление — от **последнего**
  подходящего `Other` в списке, а скорость уменьшается на каждом совпадении.
- `Other` только читается: меняется `Velocity` исключительно у `Obj`.
  Поэтому каждый корабль получает новую скорость ровно один раз за тик — в
  своей итерации внешнего цикла. Позиции всех объектов на этот момент уже
  итоговые после `Advance`, так что для пары кораблей расталкивание
  фактически одновременное, но не через равные и противоположные импульсы.
- `NoticeCollision` вызывается для `Obj`, если это `TabShipAI`
  (`ab_Ship.pas:830`); для игрока он сразу выходит, для ИИ выставляет
  `AvoidanceZone` (`ab_ShipAI.pas:438-447`). На скорость это не влияет.

### 2.3 Другие коллизии

- Отражение от stop-линий выполняется внутри `TabObject.Advance`, до
  интеграции позиции (`ab_Object.pas:336-351`). Расталкивание идёт позже,
  поэтому при совпадении в один тик оно может перезаписать направление,
  полученное от стены, на следующий тик.
- Попадания снарядов используют `FindCollision`, который сам работает только
  на чётных тиках (`ab_Object.pas:217-239`) и вызывается из `Advance`
  снаряда (например, `ab_W01.pas:99-108`). К моменту `RepelOverlaps` эти
  коллизии уже обработаны. Само расталкивание урона не наносит.
- `RepelOverlaps` не проверяет `Collidable`, поэтому срабатывает и для
  объектов, которые не участвуют в `CollidesWith`. Это осознанное различие
  между «физическим перекрытием зон» и «попаданием».
- Если объект погиб, `Advance` с `DeletionPending` удаляет его из списка до
  вызова расталкивания (`ab_MainForm.pas:2779-2790`), поэтому мёртвые
  корабли обычно уже отсутствуют; дополнительно стоит фильтр `Health > 0`.

## 3. Предлагаемое изменение порта

### 3.1 `world.hpp`

Добавить приватный метод рядом с `update_state`/`advance`:

```cpp
 private:
  void update_state(Ship& ship);
  void advance(Ship& ship);
  void repel_overlaps();
```

В текущей модели `ships_` — это только корабли (`world.hpp:19-41`), поэтому
стен в списке нет. Если позже появятся статические `TabWall`-объекты, для
них понадобится флаг `is_wall` (внешний объект — никогда, внутренний — только
при `zone_radius > 1`).

### 3.2 `World::repel_overlaps()`

Реализация в `world.cpp` (использует уже существующие
`spherical_distance`, `bearing_to`, `wrap_heading` из `sph.hpp` и локальный
`radians`):

```cpp
void World::repel_overlaps() {
  for (Ship& obj : ships_) {
    if (!(obj.health > 0.0)) {
      continue;  // TabHit.Health > 0
    }
    // Obj.Active и not (Obj is TabWall): в текущей модели Ship стен нет,
    // а отдельного Active пока нет; мёртвые отсекаются health.
    for (Ship& other : ships_) {
      if (&obj == &other) {
        continue;
      }
      if (!(other.health > 0.0)) {
        continue;  // Other.Active; для стен ещё zone_radius > 1
      }
      const double distance =
          spherical_distance(obj.state, other.state, config_.sphere_radius);
      if (obj.zone_radius + other.zone_radius > distance && distance > 0.0) {
        const double bearing = bearing_to(obj.state, other.state);
        double speed = std::sqrt(obj.velocity_x * obj.velocity_x +
                                 obj.velocity_y * obj.velocity_y) / 2.0;
        if (speed < 1.0) {
          speed = 1.0;
        }
        const double away = radians(wrap_heading(bearing + 180.0));
        obj.velocity_x = std::sin(away) * speed;
        obj.velocity_y = -std::cos(away) * speed;
      }
    }
  }
}
```

`bearing_to` возвращает абсолютный пеленг `[0,360)` (`sph.cpp:65-87`), что
эквивалентно `ComputeSphericalBearingAndDistance` с `SourceBearing = 0` после
`wrap_heading(B + 180)`.

### 3.3 Вызов в `World::step`

```cpp
void World::step() {
  ++tick_;
  for (Ship& ship : ships_) {
    update_state(ship);
  }
  for (Ship& ship : ships_) {
    advance(ship);
  }
  if ((tick_ & 1) == 0) {
    repel_overlaps();
  }
}
```

Место вызова соответствует нативному порядку: после всех `UpdateState` и
`Advance` (`ab_MainForm.pas:2772-2789`) и до следующего тика. Если в порт
будет добавлено удаление мёртвых объектов, его нужно выполнить до
`repel_overlaps()`, как в нативном цикле `Advance` с `DeletionPending`
(`ab_MainForm.pas:2779-2790`). Если появится `NoticeCollision`/ИИ, вызов
нужно вставить в момент срабатывания перекрытия для `Obj`, как в
`ab_Ship.pas:830`.

## 4. План тестов

Тесты добавляются в существующий `arcade_world_tests`
(`port/cpp/tests/game/arcade/world_tests.cpp`, цель —
`CMakeLists.txt:437-440`). Для чистоты скорости в тестах удобно выставить
`WorldConfig::low_speed_drag = 0` и `high_speed_drag = 0`.

### 4.1 Чётность и отсутствие движения в момент расталкивания

Два корабля в покое, перекрывающиеся по `zone_radius`, одинаковый полюс:

```text
a.state = {longitude 0,   polar 90, bearing 0}
b.state = {longitude 0.1, polar 90, bearing 0}
a.zone_radius = b.zone_radius = 5.4
```

При `R = 1000` дистанция `≈ 1.745` (< `10.8`). Проверить:

- после первого `step()` (`tick_ == 1`) скорости обоих остаются `0`, позиции
  не изменились — нечётный тик;
- после второго `step()` (`tick_ == 2`) скорости становятся `≈ (-1, 0)` у
  `a` и `≈ (+1, 0)` у `b`, а позиции всё ещё не изменились самим
  расталкиванием (они изменятся только в следующем `advance`).

### 4.2 Два перекрывающихся корабля расходятся

Продолжить предыдущий сценарий на 20 тиков при нулевом drag. Скорость
каждого на чётных тиках сбрасывается в `1` наружу, на нечётных — движение
происходит. Проверить:

```text
spherical_distance(a.state, b.state, R) > a.zone_radius + b.zone_radius
```

и что расстояние монотонно растёт. Это проверяет, что скорость
переиспользуется следующим `Advance`, а не теряется.

### 4.3 Масса не влияет; равные массы дают симметрию

- Два корабля с одинаковыми начальными скоростями и массами `10` и `10`:
  после чётного тика модули скоростей равны, направления противоположны.
- Повторить с массами `10` и `200` при прочих равных: результат должен
  совпасть с точностью до `1e-12`, потому что `Mass` в формуле не участвует
  (`ab_Ship.pas:826-829`).

### 4.4 Детерминизм

Два независимых `World` с одинаковым набором кораблей (например, три
перекрывающихся корабля в разных долготах) прогнать 100 тиков. Сравнить
`state.longitude`, `state.polar`, `state.bearing`, `velocity_x`,
`velocity_y` с допуском `1e-12`. Ожидается полное совпадение: расталкивание
не использует RNG, а порядок `ships_` детерминирован. Полезно дополнительно
проверить, что перестановка кораблей меняет только выбор «последнего»
перекрытия (см. §2.2), но не ломает конечность/детерминизм.

### 4.5 Границы условия

- **Равенство:** выставить `a.zone_radius = b.zone_radius = D/2`, где `D`
  вычислено тем же `spherical_distance`. При `D == sum` расталкивания быть
  не должно (строгое `>`); после увеличения одного радиуса на `1e-6` —
  должно.
- **Совпадающие позиции:** `distance == 0` при положительных радиусах —
  скорости не меняются (защита `Distance > 0`).
- **Мёртвый объект:** `b.health = 0` — `a` не получает импульс от `b`, и
  сам `b` не двигается.

## 5. Открытые вопросы

- Нужны ли в порте статические «стены» как объекты `Ship`/`TabHit` с
  `ZoneRadius > 1`? Сейчас `World` хранит только корабли, поэтому внутренний
  фильтр стен (`ab_Ship.pas:819`) пока не воспроизводится.
- Как моделировать `Active`, если он появится: отдельным полем или считать
  `health > 0` достаточным? В нативе возможны `Active = False` при
  `Health > 0` (например, переходы смерти/фрагменты, `ab_Hit.pas:298-302`).
- Нужна ли бит-в-бит точность `Single` для `WrapHeadingDegrees` и
  `Velocity`, или допускается `double`-реализация порта? Это влияет на
  golden-тесты.
- Нужно ли портировать побочный эффект `NoticeCollision` (сброс
  `AvoidanceZone` через `ab_Zone_RandomRoute`) для ИИ, или пока ограничиться
  физикой? Эффект требует RNG и таблиц маршрутов зон.
- Оставлять ли нативное «последний `Other` побеждает» и повторное деление
  скорости при нескольких перекрытиях, или для порта сделать агрегацию
  импульсов? Для fidelity рекомендуется оставить как в оригинале.
- Где именно вызывать `repel_overlaps()` после будущих систем: до или после
  удаления мёртвых, ИИ и проверки попаданий? Нативный порядок — после
  `Advance`/удаления и до следующего тика.
- Нужно ли как-то компенсировать то, что расталкивание не меняет позиции и
  для игрока следующий `Advance` ещё и подтягивает курс к `bearing`
  (`ab_Object.pas:317-333`), из-за чего фактическое расхождение чуть
  отличается от чистого «от `Other`»?
