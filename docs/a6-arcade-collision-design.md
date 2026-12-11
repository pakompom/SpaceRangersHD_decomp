# A6 — аркада: отражение корабля от stop-линий и запросы расстояний

Проектировочный документ, не срез: код порта не менялся, изменён только этот
файл. Исследование по `SRHDW-release-2025-10-13/source/arcade`
(`ab_StopLine.pas`, `ab_Object.pas`, `ab_Global.pas`, `ab_Ship.pas`,
`ab_ShipAI.pas`, `abWall.pas`, `ab_MainForm.pas`, `ab_Hit.pas`, `ab_Item.pas`)
против существующего порта:

- `port/cpp/include/srhd/game/arcade/map.hpp` — `ArcadePoint`, `ArcadeLine`,
  `ArcadeMap`;
- `port/cpp/include/srhd/game/arcade/sph.hpp` — `SphericalState` и сферическая
  математика;
- `port/cpp/src/game/arcade/world.cpp` — текущий `World::advance`;
- библиотека `srhd_game_arcade` (`port/cpp/CMakeLists.txt:252-257`).

Обозначения: `ab_StopLine.pas:413` — строка Pascal; `map.hpp:11` — строка
порта. Углы — градусы; долгота `[0,360)`, полярный угол `0..180`, курс
(`bearing`) — по часовой стрелке, 0 — «вверх» (`ab_Global.pas:29-35`).

## 0. Краткие выводы

- Stop-линия — это **не дуга большого круга**, а прямой 3D-отрезок между
  `First.Position` и `Last.Position`; столкновение считается по его проекции
  на касательную плоскость в точке корабля (ортоксическая look-at-проекция).
- Коллизионный список — только линии с `Collidable=True`, в порядке загрузки
  (`ab_StopLine.pas:389-410`). `Visible` на столкновения не влияет.
- Корабль отражается не «в точке удара», а при близости линии к оси корабля:
  порог `11` — расстояние в мировых единицах касательной плоскости от оси
  корабля до бесконечной прямой линии (`ab_StopLine.pas:476-481`).
- Пересечение ищется между отрезком линии и **отрезком** «корабль → точка
  следующего тика»; параметр вдоль линии `∈ [-0.0001, 1.0001]`, параметр вдоль
  движения `>= 0` (без верхней границы) — линия может быть дальше, чем шаг
  (`ab_StopLine.pas:485-499`).
- Отражение: `M' = 0.8 * (M - 2*(M·N)*N)`, где `N` — единичная нормаль линии
  в касательной плоскости (`ab_StopLine.pas:500-504`). Скорость уменьшается
  примерно на 20 %, но точное значение — `|M'|` от **проекции** хода, а не
  `0.8 * ArcDistance` (`ab_StopLine.pas:513`).
- Запросы `ab_StopLine_GetDistances` возвращают длину дуги до ближайшего
  пересечения луча вперёд/назад; при отсутствии — `1e20`
  (`ab_StopLine.pas:549-550,586-589`).
- `ab_StopLine_IsBlocked` — это `ForwardDistance < Distance` до цели
  (`ab_StopLine.pas:599-601`).

## 1. Данные stop-линий и коллизионный список

`TabStopLine` (`ab_StopLine.pas:28-42`) хранит `First`/`Last` — указатели на
`TabStopPoint`, а также `Collidable` и `Visible`. Флаги читаются из `.map`
независимо друг от друга (`ab_StopLine.pas:625-633`); при создании линии по
умолчанию `Collidable=True`, `Visible=True` (`ab_StopLine.pas:265-267`).

`FirstCollisionLine` собирается функцией `ab_StopLine_BuildCollisionList`
(`ab_StopLine.pas:389-410`):

- обходит `FirstStopLine` в порядке загрузки;
- `ab_StopLine_PrepareCollision` в этой версии пуст (`ab_StopLine.pas:384-388`);
- включает только `Line.Collidable` (`ab_StopLine.pas:401-406`);
- связывает их через `NextCollision`, сохраняя исходный порядок.

Пересборка вызывается после загрузки карты (`ab_MainForm.pas:2287,2411`) и
при изменении барьерных линий стен (`abWall.pas:126`). Порядок важен:
отражение берёт **первую подходящую** линию, а не ближайшую (§2.3).

Мировая позиция точки считается как
`SphericalToVector3D(HeadingDegreesToRadians(Longitude),
HeadingDegreesToRadians(PolarAngle), Radius)` (`ab_StopLine.pas:155,159`) по
`Point.Radius`; при загрузке радиус берётся из файла (`ab_StopLine.pas:110,
617-621`). То есть используется радиус **точки**, а не глобальный
`SphereRadius` — обычно они совпадают.

В порте уже есть индексы `first`/`last` и флаги
(`map.hpp:11-26`), но нет ни позиций точек, ни коллизионного индекса.
`ArcadeMap::sphere_radius` — глобальный радиус сферы (`map.hpp:53-55`),
он нужен только для перевода расстояния в дугу (§3.1).

## 2. Тест столкновения и отражение (`ab_StopLine_ReflectMovement`)

### 2.1 Место вызова и предусловия

Единственный вызов — в `TabObject.Advance` (`ab_Object.pas:334-350`):

```pascal
if ArcDistance <> 0 then
begin
  if WallCollisionEnabled then
  begin
    if ab_StopLine_ReflectMovement(State,
         AdvanceSphericalStateAlongBearing(State, TravelBearing, ArcDistance),
         HeadingDelta, ReflectedSpeed, UnusedResult) then
    begin
      ArcDistance := ReflectedSpeed;
      TravelBearing := WrapHeadingDegrees(TravelBearing + HeadingDelta);
    end;
    State.BearingDegrees := WrapHeadingDegrees(State.BearingDegrees + UnusedResult);
  end;
  if ArcDistance > 0 then
  begin
    State := AdvanceSphericalStateAndTravelBearing(State, TravelBearing, ArcDistance);
    DistanceTravelled := DistanceTravelled + ArcDistance;
    Velocity.X := Sin(HeadingDegreesToRadians(TravelBearing)) * ArcDistance;
    Velocity.Y := -Cos(HeadingDegreesToRadians(TravelBearing)) * ArcDistance;
  end
  else ...
end;
```

(`ab_Object.pas:334-356`; сигнатура — `ab_StopLine.pas:413`.)

Важно:

- `Target` — это **состояние после предполагаемого хода**
  `AdvanceSphericalStateAlongBearing(State, TravelBearing, ArcDistance)`
  (`ab_Object.pas:338`). Используются только `Target.LongitudeDegrees` и
  `Target.PolarAngleDegrees`; `Target.BearingDegrees` не читается.
- `UnusedResult` в этой версии всегда `0` (устанавливается на
  `ab_StopLine.pas:450` и больше не меняется), поэтому строка
  `State.BearingDegrees += UnusedResult` (`ab_Object.pas:343`) — no-op.
- `WallCollisionEnabled` у корабля включается в конструкторе
  (`ab_Ship.pas:104`), у `TabWall` — тоже (`abWall.pas:46`); у базового
  объекта и предметов по умолчанию `False` (`ab_Object.pas:86`,
  `ab_Item.pas:44`). При смерти/особых сценариях флаг выключается
  (`ab_Hit.pas:298,385`).
- После отражения нативная скорость/курс сохраняются в `Velocity`
  (`ab_Object.pas:349-350`). Текущий `World::advance` пока не пересчитывает
  `velocity_x/y` из `travel`; при интеграции это нужно учесть.

### 2.2 Локальный кадр

`ab_StopLine_ReflectMovement` строит кадр вокруг корабля
(`ab_StopLine.pas:451-460`):

1. `C = SphericalToVector3D(Source.Longitude, Source.Polar,
   SphereCameraDistance)` — «камера» на луче корабля
   (`ab_StopLine.pas:451`). `SphereCameraDistance` по умолчанию `2300`
   (`ab_Global.pas:96`) и меняется зумом (`ab_MainForm.pas:2116,2416`).
2. `F = normalize(-C)` — взгляд в центр сферы (`ab_StopLine.pas:452`,
   `ab_Global.pas:421-441`).
3. `U0 = SphericalToVector3D(Source.Longitude,
   WrapHeadingDegrees(Source.Polar + 90), SphereCameraDistance)`
   (`ab_StopLine.pas:453`) — направление роста полярного угла.
4. `R = normalize(cross(U0, F))`, `Up = normalize(cross(F, R))`
   (`ab_Global.pas:429-441`).
5. Проекция точки `P`: `ProjectPointByMatrix` с look-at-матрицей
   (`ab_Global.pas:570-...`) даёт **ортоксические** координаты (W=1):

```
x = dot(P - C, R)
y = dot(P - C, Up)
z = dot(P - C, F)
```

Так как `C = Rcam*u`, где `u` — единичный вектор направления корабля, а
`R` и `Up` перпендикулярны `u`, камера сокращается:

```
x = dot(P, R),  y = dot(P, Up)          // не зависят от Rcam
z = Rcam - dot(P, u)
CenterDepth = Rcam                       // z центра сферы (0,0,0)
z < CenterDepth  <=>  dot(P, u) > 0      // ближняя полусфера
```

Поэтому порог `11` — это **мировые единицы касательной плоскости**, а не
пиксели и не градусы, и `SphereCameraDistance` на геометрию столкновения не
влияет, хотя нативно используется. Это позволяет в C++ не строить look-at
матрицу, а брать касательный базис в точке корабля.

По соглашению осей (пример: `Source = {0, 90}`, `u = (0,0,-1)`)
`R = +X`, `Up = +Y`, курс `0` — это `-Up` (`-Y`), курс `90` — `+R`
(`+X`). Поэтому для движения по курсу `B` в локальном кадре:

```
M = (sin B * d, -cos B * d),  heading(M) = atan2(M.x, -M.y)
```

что совпадает с `OriginalHeading` (`ab_StopLine.pas:457`).

`Movement` — проекция `Target` при радиусе `SphereRadius`
(`ab_StopLine.pas:455-456`), а не `Velocity` и не единичный вектор. Для
малого хода `|M| ≈ ArcDistance`; для больших дуг
`|M| = SphereRadius * sin(ArcDistance / SphereRadius)`.

### 2.3 Фильтры и пересечение

Итерация идёт по `FirstCollisionLine` в порядке списка
(`ab_StopLine.pas:461-462`). Для каждой линии:

1. Оба конца проецируются: `A = proj(First.Position)`,
   `B = proj(Last.Position)` (`ab_StopLine.pas:464-465`).
2. **Ближняя полусфера**: требуется
   `A.Z < CenterDepth` **и** `B.Z < CenterDepth`
   (`ab_StopLine.pas:466-470`), то есть `dot(P, u) > 0` для обоих концов.
   Если линия пересекает терминатор, она отбрасывается целиком.
3. `dx = B.x - A.x`, `dy = B.y - A.y`;
   `LengthSquared := dx^2 + dy^2`, `LineLength := Sqrt(LengthSquared)`,
   `InverseLengthSquared := 1 / LengthSquared` — все три имеют тип
   **`Single`** (`ab_StopLine.pas:415-418,471-475`).
4. Расстояние от оси корабля `(0,0)` до **бесконечной прямой** `AB`:
   `Distance = Abs((A.y*dx - A.x*dy) * InverseLengthSquared * LineLength)`
   (`ab_StopLine.pas:476`, `CollisionLineDistance` — `438-444`).
   Если `not (Distance <= 11)` — линия пропускается
   (`ab_StopLine.pas:477-481`). Порог включающий (`11` проходит), `NaN`
   (например, при `LengthSquared = 0`) тоже пропускается.
5. Направление нормализуется: `d = (dx/LengthLength, dy/LengthLength)`
   (`ab_StopLine.pas:482-484`).
6. Пересечение отрезка `AB` с отрезком `C..D`, где `C = (0,0)`,
   `D = Movement` (`ab_StopLine.pas:485`, `IntersectCollisionParameters` —
   `423-435`):

```
denom = dx * M.y - dy * M.x
t = (A.y * M.x - A.x * M.y) / denom   // параметр вдоль A->B
s = (A.y * dx   - A.x * dy)   / denom // параметр вдоль 0->M
```

   `denom = 0` — пропуск. Требуется `t ∈ [-0.0001, 1.0001]` и `s >= 0`
   (`ab_StopLine.pas:490-499`). **Верхней границы у `s` нет**: линия может
   находиться дальше точки `Movement` и всё равно вызвать отражение, если
   она ближе `11` по перпендикуляру.
7. Первая подходящая линия отражает движение и `Break`
   (`ab_StopLine.pas:505-508`). Это не «ближайшая линия», а первая в
   порядке `FirstCollisionLine`.

### 2.4 Формула отражения

После нормализации `d` (`ab_StopLine.pas:500-504`):

```
N = (-d.y, d.x)                  // единичная нормаль
k = -(M.x*N.x + M.y*N.y)         // = -(M·N)
M'.x = (N.x * k * 2 + M.x) * 0.8
M'.y = (N.y * k * 2 + M.y) * 0.8
```

Эквивалентно `M' = 0.8 * (M - 2*(M·N)*N)`. Знак нормали не важен: `N` и `-N`
дают одинаковый результат.

Выходы (`ab_StopLine.pas:510-514`):

```
HeadingDelta = HeadingDifferenceDegrees(
                 RadiansToHeadingDegrees(atan2(M.x,  -M.y)),
                 RadiansToHeadingDegrees(atan2(M'.x, -M'.y)))
Speed        = sqrt(M'.x^2 + M'.y^2)
```

`HeadingDelta` — знаковый кратчайший поворот
(`aMyFunction.pas:407-417`), `Speed` — модуль **отражённой проекции**.
После этого вызывающий делает `TravelBearing += HeadingDelta`,
`ArcDistance = Speed` (`ab_Object.pas:339-342`) и переносит состояние на
`Speed` вдоль нового курса (`ab_Object.pas:347-350`). Поэтому нативная
скорость после удара — `0.8 * |M|`, а не строго `0.8 * ArcDistance`; при
малом шаге разница пренебрежимо мала.

## 3. Запросы расстояний и блокировки

### 3.1 `ab_StopLine_GetDistances`

Сигнатура: `ab_StopLine.pas:520`. Начальные значения:

```pascal
ForwardDistance := 1e20;
BackwardDistance := 1e20;
```

(`ab_StopLine.pas:549-550`). Если `FirstStopLine = nil`, обе величины
остаются `1e20` (`ab_StopLine.pas:551`).

Кадр строится так же, как в §2.2, но затем **поворачивается на
`Source.BearingDegrees`** (`ab_StopLine.pas:553-558`,
`BuildZAxisRotationMatrix` — `ab_Global.pas:391-402`). После поворота:

- луч «вперёд» — отрицательное направление `Y`;
- луч «назад» — положительное `Y`.

В текущих координатах поворот задаётся как

```
x' =  cos(B)*x + sin(B)*y
y' = -sin(B)*x + cos(B)*y
```

(положительный `B` поворачивает по часовой стрелке в экранных координатах,
`ab_Global.pas:391-402`).

Для каждой линии из `FirstCollisionLine` (`ab_StopLine.pas:562-585`):

1. Оба конца — в ближней полусфере (`A.Z < CenterDepth` и
   `B.Z < CenterDepth`, `ab_StopLine.pas:567-571`).
2. Концы должны лежать по разные стороны от оси `x' = 0` (или на ней):
   `not (((A.X >= 0) or (B.X >= 0)) and ((A.X <= 0) or (B.X <= 0)))` —
   пропуск (`ab_StopLine.pas:572-576`). То есть линия должна пересекать
   бесконечную прямую луча, а не просто быть рядом.
3. Пересечение с прямой `x'=0` (`C = (0,0,0)`, `D = (0,1,0)`) через
   `IntersectCollisionLines` (`ab_StopLine.pas:577-581`, `527-546`).
   Точка `Hit` имеет `Hit.X ≈ 0`; параметры вдоль отрезка линии не
   проверяются отдельно — проверка `x`-знаков уже гарантирует пересечение
   внутри `AB` при `dx != 0`. При `dx = 0` знаменатель нулевой — пропуск.
4. `Hit.Y <= 0` — вперёд, `-Hit.Y` — кандидат в `ForwardDistance`;
   `Hit.Y >= 0` — назад, `Hit.Y` — кандидат в `BackwardDistance`
   (`ab_StopLine.pas:582-583`). Берётся минимум.
5. Пересчёт в длину дуги (`ab_StopLine.pas:586-589`):

```
d_arc = SphereRadius * asin(d_tangent / SphereRadius)
```

   где `d_tangent = |Hit.Y|`. В коде это записано как
   `RadiansToHeadingDegrees(ArcSin(d / SphereRadius)) *
    (Pi * SphereRadius / 180)`, что алгебраически равно `R*asin(d/R)`.
   Пересчёт выполняется только если `Distance < 1e15` и `Distance <> 0`;
   ноль остаётся нулём. Клампа аргумента `asin` нет.

Особенности:

- Порог `11` **не применяется** в запросах расстояний — учитываются все
  коллизионные линии, пересекающие луч.
- Оба конца линии обязаны быть в ближней полусфере; линия, пересекающая
  терминатор, игнорируется даже если пересекает луч на ближней стороне.
- Луч бесконечен в обе стороны; верхней границы расстояния нет.
- Возвращаются именно **длины дуг** по сфере радиуса `SphereRadius`, а не
  касательные расстояния.

Кто использует:

- сенсоры препятствий корабля: лучи под углами `0`, `+45`, `+90`, `+135`
  от курса, вперёд и назад (`ab_Ship.pas:787-790`);
- проверки пути ИИ (`ab_ShipAI.pas:428,671,892`);
- `ab_StopLine_IsBlocked` (`ab_StopLine.pas:595-604`; вызовы —
  `ab_ShipAI.pas:732,930`, `ab_Zone.pas:741`).

### 3.2 `ab_StopLine_IsBlocked`

```pascal
ComputeSphericalBearingAndDistance(BearingDelta, Distance,
  SourceLongitude, SourcePolarAngle, 0,
  TargetLongitude, TargetPolarAngle, SphereRadius);
ab_StopLine_GetDistances(
  MakeSphericalBearingState(SourceLongitude, SourcePolarAngle, BearingDelta),
  ForwardDistance, BackwardDistance);
Result := ForwardDistance < Distance;
```

(`ab_StopLine.pas:599-601`). Семантика:

- `Distance` — длина дуги до цели (`ComputeSphericalBearingAndDistance`,
  `ab_Global.pas:259-283`);
- `BearingDelta` — абсолютный курс на цель (source bearing = `0`);
- блокировка истинна только если ближайшая **передняя** линия строго
  ближе цели (`ForwardDistance < Distance`);
- задняя линия игнорируется; отсутствие линии (`1e20`) даёт `False`;
- сравнение строгое: при равенстве — `False`.

## 4. Предлагаемые C++ данные и сигнатуры

Стиль — существующий `srhd::game::arcade` (snake_case, `noexcept` для
математики, комментарии `file:line`). Ядро остаётся headless; интерфейс не
зависит от UI/рендера.

### 4.1 Данные

```cpp
// sph.hpp: минимальный вектор для коллизий (можно не выносить в публичный API).
struct Vec3 {
  double x = 0.0;
  double y = 0.0;
  double z = 0.0;
};

// collision.hpp
struct StopLineSegment {
  Vec3 first;  // TabStopLine.First.Position; radius = ArcadePoint::radius
  Vec3 last;   // TabStopLine.Last.Position
};

struct StopLineIndex {
  double sphere_radius = 1000.0;           // ArcadeMap::sphere_radius
  std::vector<StopLineSegment> segments;   // только collidable, порядок map.lines
};
```

`SphereCameraDistance` в индексе не нужен: он сокращается в
`x = dot(P, Right)`, `y = dot(P, Up)`, а проверка глубины эквивалентна
`dot(P, source_dir) > 0` (§2.2). `segments` хранится в порядке
`ArcadeMap::lines`, чтобы воспроизвести «первую подходящую», а не
«ближайшую» линию.

### 4.2 Функции

```cpp
namespace srhd::game::arcade {

StopLineIndex build_collision_lines(const ArcadeMap& map) noexcept;
// Обходит map.lines; добавляет line в порядке загрузки, если line.collidable.
// Позиции точек: spherical_to_vector3d(point.longitude, point.polar_angle,
// point.radius) — по радиусу точки, как ab_StopLine.pas:155,159.
// sphere_radius = map.sphere_radius (fallback 1000).

struct MovementReflection {
  bool hit = false;
  double heading_delta_degrees = 0.0;  // ab_StopLine.pas:512
  double speed = 0.0;                  // |M'|, ab_StopLine.pas:513
};

MovementReflection reflect_movement(const StopLineIndex& index,
                                    const SphericalState& source,
                                    const SphericalState& target) noexcept;
// target — AdvanceSphericalStateAlongBearing(source, travel, arc_distance).
// Возвращает hit=false, если коллизионных линий нет или ни одна не подошла.
// UnusedResult нативного API не нужен: он всегда 0.

struct StopLineDistances {
  double forward = 1e20;
  double backward = 1e20;
};

StopLineDistances get_distances(const StopLineIndex& index,
                                const SphericalState& source) noexcept;
// Длины дуг; при отсутствии пересечений — 1e20 (§3.1).

bool is_blocked(const StopLineIndex& index,
                double source_longitude, double source_polar,
                double target_longitude, double target_polar) noexcept;
// ForwardDistance < Distance до цели; строгое сравнение (§3.2).

} // namespace srhd::game::arcade
```

Вспомогательные функции (`spherical_to_vector3d`, `dot`, `cross`,
`normalize`, `length`) уже частично есть в `sph.cpp`/`ab_Global.pas`; в порт
их можно добавить рядом с `sph.hpp`, не меняя публичные `ArcadeMap`.

### 4.3 Интеграция с `World`

```cpp
// world.hpp
struct Ship {
  ...
  bool wall_collision_enabled = false;  // у кораблей true, ab_Ship.pas:104
};

class World {
  ...
  StopLineIndex stop_lines_;  // build_collision_lines(map)
};
```

В `World::advance` после расчёта drag/`travel`/`speed` и до
`advance_and_travel_bearing`:

```cpp
if (speed != 0.0 && ship.wall_collision_enabled) {
  const SphericalState target =
      advance_along_bearing(ship.state, travel, speed, config_.sphere_radius);
  const MovementReflection result =
      reflect_movement(stop_lines_, ship.state, target);
  if (result.hit) {
    speed = result.speed;                                        // 0.8*|M|
    travel = wrap_heading(travel + result.heading_delta_degrees);
  }
}
if (speed > 0.0) {
  ship.state = advance_and_travel_bearing(ship.state, travel, speed, R);
  ship.distance_travelled += speed;
  // Как в ab_Object.pas:349-350: скорость должна соответствовать travel.
  ship.velocity_x = std::sin(radians(travel)) * speed;
  ship.velocity_y = -std::cos(radians(travel)) * speed;
}
```

Замечание: текущий `world.cpp` не пересчитывает `velocity_*` из `travel`
после игрового дрейфа; для корректного сохранения отражённого курса на
следующий тик это нужно сделать (нативная строка `ab_Object.pas:349-350`).

## 5. Валидация, краевые случаи, что аппроксимировать

### 5.1 Что воспроизводить точно

- Только `Collidable=True`, в порядке загрузки (`ab_StopLine.pas:401-406`);
  `Visible` не влияет.
- Позиции точек — по `ArcadePoint::radius`, а не по `ArcadeMap::sphere_radius`
  (`ab_StopLine.pas:155,159,617-621`).
- Ближняя полусфера: оба конца `dot(P, source_dir) > 0`
  (`ab_StopLine.pas:466-470,567-571`).
- Порог `Distance <= 11` — включающий, в мировых единицах касательной
  плоскости, не масштабируется радиусом
  (`ab_StopLine.pas:476-481`).
- `M' = 0.8*(M - 2*(M·N)*N)`; `speed = |M'|`; `heading_delta` — знаковая
  разность курсов проекций (`ab_StopLine.pas:500-514`).
- Отражается первая подходящая линия, один раз за тик
  (`ab_StopLine.pas:505-508`).
- Запросы: `1e20` при отсутствии, ноль не пересчитывается, формула
  `R*asin(d/R)`, отсутствие порога `11` (`ab_StopLine.pas:549-550,586-589`).
- `IsBlocked`: строго `ForwardDistance < Distance`, задняя линия не важна
  (`ab_StopLine.pas:599-601`).

### 5.2 Что можно безопасно аппроксимировать

- Не строить look-at-матрицу и не хранить `SphereCameraDistance`: касательный
  базис в точке корабля даёт те же `x`, `y` и ту же проверку глубины
  (алгебра в §2.2).
- Использовать `double` вместо `Single` для `LengthSquared`/`LineLength`/
  `InverseLengthSquared`. Нативно эти три — `Single`
  (`ab_StopLine.pas:415-418`); при побитовой сверке с оригиналом нужно
  округлять до `float`, для геймплея достаточно допуска.
- Считать `UnusedResult` всегда нулём. В оригинале при `FirstStopLine = nil`
  он формально не инициализирован (`ab_StopLine.pas:448-450`), но на картах
  с линиями всегда `0`.
- Клампить аргумент `asin` в `get_distances` для защиты от `NaN`; нативно
  клампа нет (`ab_StopLine.pas:587`).
- Для `speed` можно использовать `0.8*arc_distance` вместо `0.8*|M|`:
  при `MaxSpeed ≈ 5` и `R = 1000` разница меньше `1e-5`; на больших дугах
  ошибка растёт как `sinc`.

### 5.3 Краевые случаи и риски

| Случай | Поведение оригинала | Что делать в порте |
|---|---|---|
| Нет линий | `Reflect=false`; `GetDistances` → `1e20` | вернуть `hit=false`, `1e20` |
| Нет коллизионных линий, но есть видимые | `Reflect=false` | индекс пуст |
| `First == Last` / `LengthSquared = 0` | `NaN` в `Distance`, условие `<= 11` ложно → пропуск (`ab_StopLine.pas:474-481`); в запросе `denom = 0` → пропуск | явно пропускать `len2 == 0` |
| Линия лежит на луче (`A.X = B.X = 0` в запросе) | `denom = 0` → пропуск (`ab_StopLine.pas:536-541`) | пропускать `dx == 0` |
| Линия пересекает терминатор | отбрасывается целиком | сохранять это поведение |
| `Distance` ровно `11` | проходит (`<=`) | не менять на `<` |
| `s > 1` (линия дальше шага) | **отражение всё равно срабатывает** (`ab_StopLine.pas:495-499`) | сохранить для fidelity; см. вопрос 2 |
| Несколько линий впереди | отражает первая в порядке загрузки, не ближайшая | хранить порядок `map.lines` |
| `Hit.Y = 0` в запросе | и `forward`, и `backward` получают `0`; пересчёт пропускается | сохранить или задокументировать |
| `d/R > 1` в `asin` | `NaN`/исключение | клампить или отбрасывать |
| Радиус точки ≠ `SphereRadius` | позиция по радиусу точки, `asin` по глобальному `R` | сохранять; проверить на реальных картах |
| `NaN` в координатах карты | нативный `GetSingle` заменяет `NaN` на `0` (`EC_Buf.pas:544-567`); `map.cpp` сейчас читает `f32` как есть | добавить нормализацию или отклонить карту |
| `WrapHeadingDegrees` во `Single` | микроразличия на границах | допуск в тестах |

Риск, который стоит проверить на реальном `2Stars.map`: порог `11` — это
абсолютные единицы, а не доля радиуса. На карте с `SphereRadius ≠ 1000`
он может ощущаться слишком маленьким или слишком большим. Кроме того,
из-за `s >= 0` без верхней границы корабль может «отскочить» от линии,
до которой за текущий тик не долетел бы (до ~`11` единиц впереди при
максимальной скорости `5`).

## 6. План тестов

Тесты — headless, без `.map`-файла: собрать `ArcadeMap`/`StopLineIndex`
вручную. Радиус `R = 1000`, корабль `{lon = 0, polar = 90, bearing = 0}`,
`deg(arc) = arc * 180 / (Pi * R)`.

1. **Отражение от линии впереди.**
   - Линия: две точки `lon = -10..+10`, `polar = 90 - deg(3)` (касательное
     расстояние `≈3` впереди), `collidable = true`.
   - `target = advance_along_bearing(source, 0, 5, 1000)`.
   - Ожидание: `hit = true`; `speed ≈ 0.8 * R * sin(5/R) ≈ 3.99998`;
     `heading_delta ≈ 180°`; после `advance_and_travel_bearing` полярный угол
     стал больше `90` (корабль не пересёк линию); `distance_travelled ≈ speed`.
   - Допуск `1e-3` (из-за `Single` в нативном расчёте длины).

2. **Порог `11`.**
   - Та же линия, но `polar = 90 - deg(12)` (12 единиц впереди).
   - `target` на 5 единиц.
   - Ожидание: `hit = false` — линия не проходит `Distance <= 11`
     (`ab_StopLine.pas:477-481`), хотя пересечение луча было бы при
     `s = 12/5 > 1`.
   - Контроль: при `polar = 90 - deg(10.5)` (10.5 < 11) — `hit = true`,
     фиксирует нативное поведение `s > 1`.

3. **`get_distances` вперёд/назад.**
   - Линия на дуге `50` впереди (`polar = 90 - deg(50)`), симметричные
     долготы.
   - Ожидание: `forward ≈ 50`, `backward = 1e20` (формула `R*asin(d/R)`
     обратна проекции `d = R*sin(50/R)`).
   - Линия позади (`polar = 90 + deg(50)`) → `backward ≈ 50`,
     `forward = 1e20`.
   - Нет линий → `{1e20, 1e20}`.

4. **`is_blocked`.**
   - Линия на дуге `50` впереди, цель на дуге `100` → `true`.
   - Цель на дуге `30` → `false` (`50 < 30` ложно).
   - Линия только позади → `false`.
   - Цель ровно на `50` → `false` (строгое `<`).

5. **Порядок и множественность.**
   - Две линии впереди, на дугах `3` и `7`; в `map.lines` первой идёт `7`.
   - `reflect_movement` отражает от `7` (первая в списке), а
     `get_distances` возвращает `3` (ближайшая). Это фиксирует разницу
     семантик.

6. **Краевые случаи.**
   - Линия с обоими концами в дальней полусфере (`polar` около `0`/`180`
     по другую сторону) — игнорируется.
   - `First == Last` — не падает и не отражает.
   - Линия через ось луча (`dx = 0` в запросе) — не даёт пересечения.
   - `get_distances` на `10 000` случайных линиях/состояниях не возвращает
     `NaN` (с клампом `asin`).

7. **Интеграция `World::step`.**
   - Корабль с `thrust`, летящий в линию, несколько тиков; проверить, что
     на тике удара `speed` падает примерно на 20 %, `travel` меняется на
     `heading_delta`, `velocity_x/y` соответствуют `travel` и скорость не
     растёт скачком.
   - Детерминизм: два прогона с одинаковыми входами дают одинаковую
     последовательность состояний; `10 000` тиков без `NaN`.
   - Регистрация теста — по образцу `arcade_world_tests`
     (`port/cpp/CMakeLists.txt:429-432`), файл
     `tests/game/arcade/collision_tests.cpp`.

## 7. Открытые вопросы

1. **Порог `11`** — это задуманный «радиус близости» стены в мировых
   единицах? На карте с `SphereRadius ≠ 1000` он не масштабируется; нужно
   подтвердить на реальных картах, что ощущение совпадает.
2. **`s >= 0` без верхней границы** (`ab_StopLine.pas:495-499`): отражение
   возможно до фактического касания (линия до `11` единиц впереди при шаге
   до `5`). Это баг или намеренная «мягкая» стена? Для fidelity сохранять,
   но проверить геймплей.
3. **Точность FP**: нужна ли побитовая сверка (`Single` для
   `LengthSquared`/`LineLength`/`WrapHeadingDegrees`) или достаточно
   допуска `1e-3…1e-4`?
4. **`speed = |M'|` против `0.8*ArcDistance`**: нативно скорость считается
   по проекции хода (`ab_StopLine.pas:513`); при малых шагах это
   эквивалентно. Оставлять точную проекцию или упростить?
5. **`UnusedResult` при отсутствии stop-линий**: нативно формально
   неинициализирован (`ab_StopLine.pas:448-450`); в порте считать нулём —
   подтвердить, что это не влияет на карты без линий.
6. **Динамические линии барьеров**: `ab_StopLine_BuildCollisionList`
   пересобирается при изменении стен (`abWall.pas:126`). В порте
   `StopLineIndex` нужно перестраивать после добавления/удаления барьерных
   линий, иначе столкновения будут устаревшими.
7. **`SphereRadius` против `ArcadePoint::radius`**: использовать радиус
   точки для позиции (как в нативе) или глобальный радиус карты? На
   стандартных картах они совпадают; на повреждённых — нет.
8. **`NaN` в `.map`**: нативный `GetSingle` заменяет `NaN` на `0`
   (`EC_Buf.pas:544-567`), текущий `map.cpp` — нет. Нужна ли нормализация
   для аркадных точек/линий?
