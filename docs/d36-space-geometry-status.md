# D36 — космическая геометрия (`Dist` / `Angle` / `Dist2Star`)

## Что сделано

Делегированный дизайн (`docs/space-positions-design.md`) показал, что позиции
звёзд и кораблей у порта уже есть (целые координаты), планетам нужна только
орбита, а формулы малы. D36 строит отдельный модуль геометрии и переносит три
биндинга. Неизвестных функций `91 → 90`; в корпусе реально вызывается только
`Dist` (83), `Angle` и `Dist2Star` в данных не встречаются (добавлены для
полноты). Биндингов `203 → 206`.

| Функция | Живых вызовов |
|---|---:|
| `Dist` | 83 |
| `Angle` | 0 |
| `Dist2Star` | 0 |

## Новый модуль

`include/srhd/game/space/position.hpp` + `src/game/space/position.cpp`, отдельная
цель `srhd_game_space` (линкует только `<cmath>`; `srhd_game_script_fun` теперь
зависит от неё). Точные формулы оригинала:

- `point_distance_squared` — разность в `Single`, результат `Single`
  (`PointDistanceSquared`, `aMyFunction.pas:707`);
- `point_distance` — разность в `Single`, корень в `Double`
  (`PointDistance`, `aMyFunction.pas:717`);
- `polar_to_point` — `X=sin(θ·k)·r`, `Y=−cos(θ·k)·r`, `k=0.01745329238474369049`
  (`PolarToPoint`, `aMyFunction.pas:343`), угол по часовой от «вверх»;
- `radians_to_heading_degrees`/`heading_degrees_to_radians`/`wrap_heading_degrees`
  (`aMyFunction.pas:384/392/419`);
- `point_bearing_degrees` — `atan2(dx,−dy)`, 0° вверх, по часовой
  (`aMyFunction.pas:400`);
- `planet_orbit_position` — `PolarToPoint(Orbit)`, **без** прибавления позиции
  звезды (`TPlanet.GetPosition`, `aPlanet.pas:3319`).

Модуль покрыт отдельным юнит-тестом `space_position_tests` (треугольник 3-4-5,
полярные 0/90/180°, пеленги 0/90/180/270°, wrap, орбита) — всего тестов в ctest
стало 39.

## Модель и биндинги

- `PlanetInfo` получил `orbit_radius`, `orbit_angle_degrees`, `orbital_velocity`
  (`TPlanet.Orbit`/`OrbitalVelocity`); позиция планеты — `planet_orbit_position`.
- `ScriptItemObject` получил `position_x/position_y` (`TItem.Position`).
- Адаптер `object_position(state, handle)` в `script_fun.cpp`: корабль/звезда →
  целые `x/y`, планета → орбита, физический предмет и `TScriptItem` → позиция
  предмета, место/nil/неизвестное → `nullopt`.
- `Dist(a,b)` = `Round(PointDistance)`, `0` при `nullopt`; `Angle(a,b)` =
  `Round(PointBearingDegrees(b,a))` — обратный порядок; `Dist2Star(a,b)` —
  `float`-квадрат по галактическим координатам звёзд, ровно 2 аргумента.

## Что показал прогон

- host `ctest` — 39/39 (Release и ASan).
- Корпус: `91 → 90`.
- Vita3K, блок `running space distances` (корабли `(0,0)`/`(30,40)`, планета
  на орбите 100 под 90°):
  ```
  space distances: ship 50 planet 100 stars 2500
  ```

## Проверка

- `space_position_tests` — формулы модуля.
- `script_fun_tests`: `test_space_distances` — `Dist` 50, `Angle` 90 (обратный
  порядок), `Dist2Star` 2500, `Dist` до планеты на орбите 100, `Dist` с nil = 0.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- `PlanetInfo::orbit_*` не выставляется ни одним перенесённым биндингом — планета
  стоит в `(0,0)` локальной системы, пока создатель/загрузка не задаст орбиту;
  так `Dist(ship, planet)` — расстояние до центра системы, а не до реальной
  орбиты.
- Орбита в оригинале движется по ходам (`AdvanceOrbitStep`, `OrbitalVelocity`°/
  ход); симуляции хода звёзд у порта нет, угол фиксирован.
- `ShipInfo::x/y` и `StarInfo::x/y` остаются `int` (скрипты задают их через
  `CoordX`/`ShipSetCoords` целыми; D21/D32-тесты не ломаются). Дробные
  координаты из сейва-оригинала теряются.
- `Dist`/`Angle` для `TScriptItem` без `.Item` в оригинале бросают исключение;
  порт отвечает `0` (`nullopt`). Места (`TScriptPlace`) не являются `TObject` в
  порту и тоже дают `0`; `CreatePlace` в корпусе не встречается.
