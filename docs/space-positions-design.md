# Космическая геометрия: позиции объектов для `Dist` / `Angle` / `Dist2Star`

Проектный документ (read-only исследование, без изменений кода). Задача — описать,
какие позиции объектов нужны `SF_Dist`, `SF_Angle`, `SF_Dist2Star`, что из этого
уже есть в порту, и как добавить чистую геометрию отдельным модулем, не трогая
`script_fun.*`.

## Что уже есть в порту

| Объект | Поле в порту | Координаты | Ссылка |
|---|---|---|---|
| Звезда | `StarInfo::x`, `StarInfo::y` | `int` | `port/cpp/include/srhd/game/script_fun/script_fun.hpp:501` (`x/y` на :505-506) |
| Корабль | `ShipInfo::x`, `ShipInfo::y` | `int` | `script_fun.hpp:337`, поля :405-406 |
| Планета | `PlanetInfo::star` только | позиции нет | `script_fun.hpp:456` |
| Место | `ScriptPlaceInfo::star`, `::radius` | позиции нет | `script_fun.hpp:327`, поля :330-331 |
| Предмет | `ScriptItemObject` без позиции | позиции нет | `script_fun.hpp:249` |
| Предмет (модель) | `models::Item::position_x/y` — `float` | есть, но не в script-fun | `include/srhd/game/models/item.hpp:14-15` |
| Корабль (модель) | `models::Ship::position_x/y` — `float` | есть, но не в script-fun | `include/srhd/game/models/ship.hpp:35-36` |
| Планета (модель) | `models::Planet::orbit_angle_degrees/orbit_radius/orbital_velocity` — `float` | орбита есть, но не в script-fun | `include/srhd/game/models/planet.hpp:55-57` |

Позиции в `ScriptFunState` лежат в отдельных векторах (`script_fun.hpp:571-583`):
`ships`, `planets`, `stars`, `item_objects`, `places`. `ShipInfo::x/y` — `int`,
потому что их ввели под `CoordX`/`CoordY`/`ShipSetCoords`
(`script_fun.cpp:3524-3553`), а `SF_CoordX` возвращает `Round(Position.X)`
(`aScriptFun.pas:7684`). Оригинальный `TShip.Position` — `TPointF`, т.е. `float`
(`aShip.pas:93`).

Уже есть звёздная геометрия:

- `star_distances()` — `Round(sqrt(dx²+dy²))` по целым `StarInfo::x/y`,
  `std::stable_sort` (`script_fun.cpp:622-637`); `delphi_round` — round-half-even
  (`script_fun.cpp:519-522`).
- `DistToNearestEnemySystem` ходит по этому списку (`script_fun.cpp:3803-3827`),
  опираясь только на целые координаты звёзд.
- `StarNearbyStars` / `StarNearbyStarsDist` (D32) используют тот же
  `star_distances`.

В `simulation` уже есть похожая чистая геометрия:
`simulation::Point`, `point_distance`, `point_distance_squared`, `polar_to_point`
(`include/srhd/game/simulation/types.hpp:29-33`,
`src/game/simulation/types.cpp:13-27`). Она не зависит от script-fun, но
покрывает только часть нужного API (нет `point_bearing_degrees`, обёрток угла).

## Модель оригинала

### `TPointF`, `MakePointF`, `PointDistance`

```
TPointF = record            // core/EC_Struct.pas:9-12
  X: Single;
  Y: Single;
end;
```

`MakePointF(X, Y: Single)` просто копирует (`EC_Struct.pas:46-50`),
`RoundPointF` — `Round` покомпонентно (`EC_Struct.pas:71-75`).

```
function PointDistanceSquared(PointA, PointB: TPointF): Single;   // aMyFunction.pas:707
var X, Y: Single;
begin
  X := PointA.X - PointB.X;
  Y := PointA.Y - PointB.Y;
  Result := X * X + Y * Y;
end;

function PointDistance(PointA, PointB: TPointF): Double;          // aMyFunction.pas:717
var X, Y: Single;
begin
  X := PointA.X - PointB.X;
  Y := PointA.Y - PointB.Y;
  Result := Sqrt(X * X + Y * Y);
end;
```

Ключевая деталь: разности считаются в `Single`, а корень возвращается `Double`.
`PointDistanceSquared` возвращает `Single`.

### `TPolarPoint` и `PolarToPoint`

```
TPolarPoint = record                 // core/aMyFunction.pas:9-12
  AngleDegrees: Double;              // по часовой стрелке от отрицательной оси Y
  Radius: Double;
end;

PolarDegreesToRadians: Single = 0.01745329238474369049;  // aMyFunction.pas:99
```

`PolarToPoint` (`aMyFunction.pas:343-357`, объявление :50) — x87-ассемблер,
по аннотации `@note "X = sin(angle)*radius, Y = -cos(angle)*radius"`:

```
X := Sin(AngleDegrees * PolarDegreesToRadians) * Radius;
Y := -Cos(AngleDegrees * PolarDegreesToRadians) * Radius;
```

То есть угол отсчитывается по часовой стрелке от направления «вверх» (отрицательный
Y), а результат — абсолютная точка в системе координат звезды с центром `(0,0)`.
Важно: `TPlanet.GetPosition` **не** прибавляет `TStar.Position` — это локальные
координаты системы, а не галактической карты.

### Углы и пеленг

```
function RadiansToHeadingDegrees(Angle: Double): Double;   // aMyFunction.pas:384
begin
  Result := Angle * (180 / 3.1415926);
  if Result < 0 then Result := 360 + Result;
end;

function HeadingDegreesToRadians(Angle: Double): Double;   // aMyFunction.pas:392
begin
  if Angle > 180 then Angle := Angle - 360;
  Result := Angle * (3.1415926 / 180);
end;

function PointBearingDegrees(PointA, PointB: TPointF): Double;  // aMyFunction.pas:400
begin
  Result := RadiansToHeadingDegrees(ArcTan2(PointB.X - PointA.X,
                                            -(PointB.Y - PointA.Y)));
end;
```

`PointBearingDegrees` — пеленг из A в B: 0° вверх, рост по часовой стрелке. Обе
функции нормализуют угол только один раз (не полный `mod 360`).

```
function WrapHeadingDegrees(Angle: Single): Single;        // aMyFunction.pas:419
begin
  while Angle >= 360 do Angle := Angle - 360;
  while Angle < 0 do Angle := 360 + Angle;
  Result := Angle;
end;
```

### Орбита планеты и её движение

`TPlanet` (`game/aPlanet.pas:40`) хранит:

```
Orbit: TPolarPoint;          // aPlanet.pas:48, угол +20, радиус +28
OrbitalVelocity: Double;     // aPlanet.pas:52, градусов за один «movement step»
```

`GetPosition` (`aPlanet.pas:3319-3321`) — ровно полярное преобразование орбиты:

```
function TPlanet.GetPosition: TPointF;
begin
  Result := PolarToPoint(Orbit);
end;
```

Генерация задаёт угол `0..359` и скорость
(`aPlanet.pas:351-362`, также :600-609, :697-702, :1068-1073):

```
OrbitalVelocity := (NextRandomIntRange(0, 1, RandomState) * 2 - 1) *
                   (4.5 - Star.Planets.Count / 2);
Orbit.AngleDegrees := NextRandomIntRange(0, 359, RandomState);
Graphic.SetPosition(PolarToPoint(Orbit));
```

Радиус орбиты — расстояние от центра звезды до планеты (первая планета:
`Radius + Star.SystemRadius + 175`, следующие — за предыдущей планетой).

**Угол орбиты меняется по ходам.** Внутри симуляции звезды
`TStar.NextDay(RecordFilm)` (`aGalaxy.pas:11247`) идёт цикл по
`MovementStepCount` шагам (`aGalaxy.pas:11750`), и на каждом шаге вызывается
`Planet.AdvanceOrbitStep` (`aGalaxy.pas:12876`):

```
procedure TPlanet.AdvanceOrbitStep(StepIndex: Integer; RecordFilm: Boolean);
begin
  Orbit.AngleDegrees := CurrentStar.MovementStepScale * OrbitalVelocity +
                        Orbit.AngleDegrees;
  ...
end;
```

`TStar.RefreshMovementStepParameters` (`aGalaxy.pas:10601-10612`) задаёт
`MovementStepCount = 200`, `MovementStepScale = 1/200` в звёздной системе игрока
и `50`, `1/50` в остальных. Поэтому за один ход суммарно набегает
`MovementStepCount * (1/MovementStepCount) * OrbitalVelocity = OrbitalVelocity`
градусов. После хода `TPlanet.NextDay` нормализует угол:
`Orbit.AngleDegrees := WrapHeadingDegrees(Orbit.AngleDegrees)`
(`aPlanet.pas:2038`, :2051).

`PredictPosition(StepsAhead)` (`aPlanet.pas:2797-2804`) считает будущую точку без
изменения состояния:

```
Polar.Radius := Orbit.Radius;
Polar.AngleDegrees := CurrentStar.MovementStepScale * OrbitalVelocity *
                      StepsAhead + Orbit.AngleDegrees;
Result := PolarToPoint(Polar);
```

### Источники позиций по типам (`SF_Dist`)

`SF_Dist` (`aScriptFun.pas:4326-4369`) кладёт в `av[0]` `0`, затем при обоих
непустых объектах:

```
if Obj is TShip then Point1 := (Obj as TShip).Position
else if Obj is TItem then Point1 := (Obj as TItem).Position
else if Obj is TScriptItem then
begin
  if (Obj as TScriptItem).Item <> nil then Point1 := (Obj as TScriptItem).Item.Position
  else raise Exception.Create('Error.Script Dist 1');
end
else if Obj is TScriptPlace then Point1 := (Obj as TScriptPlace).GetPoint
else if Obj is TPlanet then Point1 := (Obj as TPlanet).GetPosition
else if Obj is TStar then Point1 := (Obj as TStar).Position
else if Obj is TAsteroid then Point1 := (Obj as TAsteroid).Position
else if Obj is TMissile then Point1 := (Obj as TMissile).Position
else raise Exception.Create('Error.Script Dist 2');
...
av[0].SetInt(Round(PointDistance(Point1, Point2)));
```

Отсюда источники:

| Тип | Позиция | Ссылка |
|---|---|---|
| `TShip` | `TShip.Position: TPointF` | `aShip.pas:93` |
| `TItem` | `TItem.Position: TPointF` | `aItem.pas:93` |
| `TScriptItem` | `TScriptItem.Item.Position` (через `TItem`) | `aScript.pas:213` |
| `TScriptPlace` | `TScriptPlace.GetPoint` | `aScript.pas:1693` |
| `TPlanet` | `PolarToPoint(Orbit)` | `aPlanet.pas:3319` |
| `TStar` | `TStar.Position: TPointF` (галактическая карта) | `aGalaxy.pas:620` |
| `TAsteroid` | `TAsteroid.Position: TPointF` | `aAsteroid.pas:13` |
| `TMissile` | `TMissile.Position: TPointF` | `aMissile.pas:21` |

`TScriptPlace.GetPoint` (`aScript.pas:1693-1768`) разветвляется по `PlaceKind`
(`aScript.pas:186`): `spkPolar` — `sin/cos(AngleOffset) * (OriginStar.MapDiameter/2
* DistanceScale)`, `spkPlanetPosition` — `TPlanet(TargetValue).GetPosition`,
`spkDockedPlanet` — `(0,0)`, `spkStarDirection` — пеленг
`OriginStar.Position → TStar(TargetValue).Position`, `spkScriptItem` —
`TScriptItem(TargetValue).Item.Position`, `spkGroupCentroid` — среднее позиций
кораблей группы, `spkCoordinates` — от переданных координат. Для `spkPolar` и
`spkStarDirection` нужны `OriginStar.MapDiameter`, для финальной подгонки —
`OriginStar.SafeRadius`.

### `SF_Angle`

`SF_Angle` (`aScriptFun.pas:4372-4415`) использует те же источники позиций, но
возвращает `SetInt(Round(PointBearingDegrees(Point2, Point1)))`
(`aScriptFun.pas:4411`). Обратите внимание на **обратный порядок аргументов**:
`Angle(objA, objB)` — пеленг **из `objB` в `objA`**, а не наоборот.

### `SF_Dist2Star`

`SF_Dist2Star` (`aScriptFun.pas:4418-4425`) требует ровно 3 аргумента
(`High(av) <> 2`) и возвращает `Single`, а не `int`:

```
av[0].SetFloat(PointDistanceSquared(TStar(av[1].GetDword).Position,
                                    TStar(av[2].GetDword).Position));
```

Проверки на `nil` нет — оригинал разыменовывает `TStar`. Это квадрат расстояния
по галактическим координатам звёзд.

## Что нужно для `Dist` / `Angle` / `Dist2Star`

| Тип | Позиция-источник | Порт сегодня | Чего не хватает |
|---|---|---|---|
| Звезда | `TStar.Position` (`float`) | `StarInfo::x/y` (`int`) | достаточно для сгенерированных звёзд; дробные координаты из сейва теряются (риск) |
| Корабль | `TShip.Position` (`float`) | `ShipInfo::x/y` (`int`) | позиция есть, но `int`; для `Dist` нужно `float` (см. дизайн) |
| Планета | `PolarToPoint(Orbit)` | нет | `orbit_angle_degrees`, `orbit_radius` (и `orbital_velocity` для будущего хода) |
| Место | `TScriptPlace.GetPoint` | только `star`, `radius` | `place_kind`, `angle_offset`, `distance_scale`, `target`; у звезды — `MapDiameter`, `SafeRadius` |
| `TItem` | `TItem.Position` | нет | `position_x/y` в `ScriptItemObject` |
| `TScriptItem` | `ScriptItem.Item.Position` | есть `ScriptItemInfo::item` (handle) | разрешить handle и взять позицию `ScriptItemObject` |
| `TAsteroid` | `TAsteroid.Position` | объекта нет | вне области: `Dist` не получит такой handle |
| `TMissile` | `TMissile.Position` | объекта нет | вне области: `Dist` не получит такой handle |

Дополнительно:

- `Dist` при `nil` любом аргументе оставляет `0`; при непустом `TScriptItem` без
  `.Item` — исключение; неизвестный тип — исключение.
- `Angle` использует `PointBearingDegrees(Point2, Point1)` — обратный порядок.
- `Dist2Star` возвращает `float`-квадрат; `nil`-звезда в оригинале падает.

## Предлагаемый дизайн порта

### Отдельный модуль геометрии

Рекомендую новый **лёгкий** модуль (не через тяжёлую `srhd_game_models`, которая
тянет `srhd_resources`/`srhd_game`):

```
include/srhd/game/space/position.hpp
src/game/space/position.cpp
```

Почему `space`, а не `models/space`: это общая геометрия мира, а не
сериализуемая модель; отдельная библиотека `srhd_game_space` (линкует только
`srhd_core` или ничего) позволяет собрать и протестировать её в отрыве от
`script_fun`. Вариант `include/srhd/game/models/space/position.hpp` допустим, но
тогда его нельзя класть в `srhd_game_models` (лишние зависимости) — всё равно
понадобится отдельная цель сборки.

API (простые значения, без знания о script-fun):

```cpp
namespace srhd::game::space {

struct PointF {                    // зеркало TPointF (Single)
  float x = 0.0f;
  float y = 0.0f;
};

inline constexpr float k_polar_degrees_to_radians = 0.01745329238474369049f;

float  point_distance_squared(PointF a, PointF b) noexcept;   // Single
double point_distance(PointF a, PointF b) noexcept;           // float dx/dy, sqrt→double
PointF polar_to_point(double angle_degrees, double radius) noexcept;
double radians_to_heading_degrees(double radians) noexcept;
double heading_degrees_to_radians(double degrees) noexcept;
float  wrap_heading_degrees(float degrees) noexcept;
double point_bearing_degrees(PointF a, PointF b) noexcept;

// Удобный алиас для TPlanet.GetPosition; центр — звезда (0,0), без сдвига на TStar.Position.
PointF planet_orbit_position(double orbit_radius, double orbit_angle_degrees) noexcept;

} // namespace srhd::game::space
```

Точность: `polar_to_point` считает `sin/cos` в `double`, но результат
складывает в `float` (как запись в `TPointF`); `point_distance` вычитает в
`float` и берёт `sqrt` в `double`; `point_distance_squared` возвращает `float`.
Всё как в `aMyFunction.pas`. Округление (`Round`) **не** входит в модуль —
`script_fun` вызывает свой `delphi_round`.

Дублирование с `simulation/types.cpp:13-27` осознанное: там `Point`/`polar_to_point`
уже посчитаны в `double`. В рамках D-среза можно не трогать `simulation`, а
позже перевести `simulation::polar_to_point`/`point_distance` на новый модуль
(см. «Порядок интеграции»).

### Новые поля в модели script-fun

- `PlanetInfo` (`script_fun.hpp:456`):
  ```cpp
  double orbit_angle_degrees = 0.0;  // TPlanet.Orbit.AngleDegrees
  double orbit_radius = 0.0;         // TPlanet.Orbit.Radius
  double orbital_velocity = 0.0;     // TPlanet.OrbitalVelocity (для будущего хода)
  ```
  Позиция: `planet_orbit_position(orbit_radius, orbit_angle_degrees)`, **без**
  прибавления координат звезды.

- `ShipInfo` (`script_fun.hpp:337`): сделать `x/y` типа `float` (как
  `TShip.Position`), а `CoordX`/`CoordY` возвращать `delphi_round(x/y)`
  (`aScriptFun.pas:7684`), запись оставить целой. Это сохраняет наблюдаемое
  поведение `CoordX` и даёт точные позиции для `Dist`.

- `ScriptItemObject` (`script_fun.hpp:249`):
  ```cpp
  float position_x = 0.0f;  // TItem.Position.X
  float position_y = 0.0f;  // TItem.Position.Y
  ```

- `ScriptPlaceInfo` (`script_fun.hpp:327`): добавить
  `place_kind`, `angle_offset` (`float`), `distance_scale` (`float`),
  `target` (`uint32_t`), `target2` (X/Y или `float`-пара для `spkCoordinates`).
  Поле `star` уже есть (`OriginStar`).

- `StarInfo` (`script_fun.hpp:501`): для полного `GetPoint` нужны
  `map_diameter` (`int`) и `safe_radius` (`float`); `map_diameter` можно не
  хранить, а считать по `TStar.ComputeMapDiameter` (`aGalaxy.pas:10617-10626`) —
  `(lastPlanet.Orbit.Radius + lastPlanet.Radius + 800) * 2`, иначе
  `(SystemRadius + 800) * 2`. Для минимального среза достаточно поддержать
  `spkPlanetPosition`, `spkDockedPlanet`, `spkScriptItem`, которым эти поля не
  нужны.

- `StarInfo::x/y` оставить `int`: D32 и `DistToNearestEnemySystem` уже считают
  по целым координатам; генерация звёзд в оригинале тоже целочисленная
  (`aGalaxy.pas:6458-6459`), так что для сгенерированной галактики это точно.
  Дробные координаты из сейва (`aGalaxy.pas:4700-4701`, `:4795`) — известное
  расхождение.

### Как биндинги будут вызывать модуль

Внутри `script_fun.cpp` (адаптер, не модуль):

```cpp
// Возвращает позицию объекта или nullopt для неподдерживаемого/nil.
std::optional<space::PointF> object_position(const ScriptFunState& state,
                                             std::uint32_t handle);

// Dist: int Round(PointDistance(p1, p2)); 0 если любой объект nil.
registry.add("Dist", [&state](BuiltinArgumentList& av) {
  // High(av) < 2 -> Error.Script Dist
  av[0] = Value::from_int(0);
  auto p1 = object_position(state, arg_dword(av[1]));
  auto p2 = object_position(state, arg_dword(av[2]));
  if (p1 && p2) {
    av[0] = Value::from_int(delphi_round(space::point_distance(*p1, *p2)));
  }
});

// Angle: обратный порядок, как в оригинале (Point2 -> Point1).
av[0] = Value::from_int(delphi_round(space::point_bearing_degrees(*p2, *p1)));

// Dist2Star: float, ровно 3 аргумента.
av[0] = Value::from_float(
    space::point_distance_squared(star_point(a), star_point(b)));
```

`object_position` по виду handle (через `ObjectAt`, `script_fun.hpp:76`):
`kShip` → `ShipInfo::x/y`; `kPlanet` → `planet_orbit_position`; `kStar` →
`StarInfo::x/y`; `kPhysicalItem` → `ScriptItemObject::position_x/y`; `kItem` →
`ScriptItemInfo::item` → позиция `ScriptItemObject`; место — по `place_kind`
(минимум три простых вида). `kNone`/`nullptr` → `nullopt` (для `Dist` это `0`).
`TAsteroid`/`TMissile` в порту не представлены и таких handle не бывает.

## План тестов

Сначала — изолированные юнит-тесты модуля (новый `space_position_tests`,
линкует только `srhd_game_space`):

- `polar_to_point`: `radius=100`:
  - `angle=0`   → `(0, -100)`;
  - `angle=90`  → `(100, ~0)` (Y — малая отрицательная погрешность `cos`);
  - `angle=180` → `(~0, 100)`;
  - `angle=270` → `(-100, ~0)`.
  Сравнение с `epsilon` для нулевых компонент, точное — для знаковых.
- `point_distance`: `(0,0)-(3,4) = 5`; `(0,0)-(-3,-4) = 5`; `(0,0)-(0,0)=0`.
- `point_distance_squared`: `(0,0)-(30,40) = 2500` (тип `float`).
- `point_bearing_degrees`: из `(0,0)` в `(0,-10) = 0`; в `(10,0) = 90`;
  в `(0,10) = 180`; в `(-10,0) = 270`.
- `wrap_heading_degrees`: `370 → 10`, `-10 → 350`, `360 → 0`; многократный
  оборот `720 → 0`.
- `planet_orbit_position`: те же четыре угла, что для `polar_to_point`
  (и радиус орбиты).
- Округление: отдельно проверить `delphi_round(2.5)=2`, `delphi_round(3.5)=4`
  (round-half-even), чтобы `Dist`/`Angle` совпадали с `System.Round`.

Затем — интеграция в `tests/game/script_fun/script_fun_tests.cpp` (после
появления биндингов):

- Построить состояние с `AddStar`/`AddPlanet`/`AddPlace`/`AddItemObject`
  (`script_fun.cpp:2047`, `:2078`, `:2099`, `:2210`), задать позиции.
- `Dist(star0, star1)` на `(0,0)`/`(30,40)` → `50`.
- `Dist2Star(star0, star1)` → `2500.0` (float).
- `Dist(planet, star)` и `Dist(place, item)` — проверка локальной системы
  координат планеты/места.
- `Angle(a, b)` — проверить именно обратный порядок: `Angle(obj в (0,0),
  obj в (0,-10))` = `180`, а не `0`.
- `Dist(nil, x) = 0`.
- Согласованность: `Dist2Star(s0,s1)` должен давать квадрат того же числа, что
  `StarNearbyStarsDist`/`DistToNearestEnemySystem` (там `Round(sqrt(...))`),
  чтобы новый модуль не разошёлся с D32.

## Известные расхождения / риски

- **Угол орбиты движется по ходам, а симуляции хода звёзд в порту нет.** В
  оригинале `AdvanceOrbitStep` вызывается `MovementStepCount` раз за ход и в
  сумме даёт `+OrbitalVelocity` градусов (`aPlanet.pas:2771-2778`,
  `aGalaxy.pas:12876`, `aPlanet.pas:2051`). Порт хранит только счётчик `turn`
  (`script_fun.hpp:570`) и не двигает орбиты. Поэтому `orbit_angle_degrees`
  будет «заморожен» на значении из создания/загрузки, и `Dist`/`Angle` с
  планетами совпадут с оригиналом только на ходе создания/загрузки.
  Рекомендация — **faithful subset**: фиксированный угол (загруженный/0), явно
  задокументировать расхождение до появления звёздной симуляции. Когда она
  появится, добавлять по ходу ровно `OrbitalVelocity` с `WrapHeadingDegrees`;
  учесть, что оригинал копит по шагам в `Single`, поэтому побитовое совпадение
  потребует цикла из `MovementStepCount` шагов.
- **Разные системы координат.** `TStar.Position` — галактическая карта, а
  планеты/корабли/предметы/места — локальные координаты системы (центр `(0,0)`
  — звезда). Оригинальный `SF_Dist` при сравнении звезды с планетой просто
  смешивает числа; порт должен **повторять** это, а не «исправлять».
- **`StarInfo::x/y` — `int`, `TStar.Position` — `Single`.** Для сгенерированной
  галактики координаты целые (`aGalaxy.pas:6458-6459`), но сейв хранит `Single`
  (`aGalaxy.pas:4700-4701`, `:4795`), так что дробные координаты потеряются.
  D32 уже работает с `int`; новый код должен использовать ту же конверсию,
  иначе `Dist2Star` разойдётся с `star_distances`.
- **`ShipInfo::x/y` — `int`.** `TShip.Position` дробная; для `Dist` предлагается
  перевести на `float` и оставить `CoordX` округляющим на чтение, иначе
  расстояния до кораблей будут смещены до ±0.5 на координату.
- **Места (`TScriptPlace.GetPoint`) требуют больше данных.** Для `spkPolar`,
  `spkStarDirection`, `spkGroupCentroid` нужны `MapDiameter`/`SafeRadius`, а для
  групп — список кораблей. Рекомендуется сначала поддержать простые виды
  (`spkPlanetPosition`, `spkDockedPlanet`, `spkScriptItem`), а полный `GetPoint`
  вынести в отдельный срез.
- **Астероиды и ракеты не смоделированы.** `Dist`/`Angle` для них в порту
  недостижимы, пока нет их объектной модели.
- **Дублирование геометрии.** `simulation::point_distance`/`polar_to_point`
  (`src/game/simulation/types.cpp:13-27`) считают в `double` и не имеют
  `point_bearing_degrees`. Два источника истины — риск расхождения; позже
  нужно свести `simulation` на новый модуль.
- **`Angle` переставляет аргументы**, а `Dist2Star` не проверяет `nil` (в
  оригинале — AV). Порт может вернуть `0` для `nil`-звезды, но это осознанное
  отклонение, которое нужно задокументировать.
- **`Dist` возвращает `int`, `Dist2Star` — `float`.** Нельзя приводить
  `Dist2Star` к `int`: скрипты видят квадрат расстояния как вещественное.

## Порядок интеграции

1. Добавить `include/srhd/game/space/position.hpp` +
   `src/game/space/position.cpp`, цель `srhd_game_space` (линкует только
   `srhd_core`) и `space_position_tests` в `CMakeLists.txt`. Это не трогает
   `script_fun.*`.
2. Добавить поля в модели script-fun: `PlanetInfo` (орбита),
   `ScriptItemObject` (позиция), `ScriptItemObject`/`ShipInfo` (тип `float`),
   `ScriptPlaceInfo` (`place_kind` и т.д.). Дополнить загрузку/мост из
   `models::Planet/Ship/Item` там, где он появится.
3. В одном D-срезе: добавить адаптер `object_position` и биндинги `Dist`,
   `Angle`, `Dist2Star` в `script_fun.cpp`, используя новый модуль и
   `delphi_round`.
4. Расширить `tests/game/script_fun/script_fun_tests.cpp` интеграционными
   тестами (см. «План тестов»).
5. Позже: при появлении звёздной симуляции хода — `advance_planet_orbits`
   (`+OrbitalVelocity` за ход, `WrapHeadingDegrees`); при желании — свести
   `simulation::point_distance`/`polar_to_point` на новый модуль.
6. Отдельной задачей (не в этом read-only проходе) — обновить
   `docs/acceptance-status.md` и добавить статус-док следующего D-среза.
