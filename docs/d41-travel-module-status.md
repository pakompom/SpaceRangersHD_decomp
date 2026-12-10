# D41 — автономный модуль перелётов (`srhd_game_travel`)

## Что сделано

По `docs/travel-simulation-design.md` собран **отдельный** модуль движения/приказов,
не трогающий `script_fun`, `turn` и слайс. Это первый шаг к честному исполнению
приказов (`OrderTakeOff`, `MakeShipEnterStar`, `OrderJumpHole`, `ShipFreeFlight`).
Пока модуль standalone: биндингов и корпусных функций не добавлено
(`61 → 61`), VPK не меняется (модуль не линкуется в слайс), тестов стало
**40** (`travel_simulation_tests`).

## Модуль

`include/srhd/game/travel/travel.hpp` + `src/game/travel/travel.cpp`, библиотека
`srhd_game_travel` (линкует `srhd_game_space` и `srhd_game_simulation`). Чистый
код без глобального состояния.

- `ShipTravelState` — POD: позиция/скорость, поля приказа D39
  (`order`/`order_data`/`order_destination`), `in_hyperspace`/`docked`/
  `on_planet`, счётчик прыжка, `current_star`, `jump_range`, `fuel`.
- `TravelTarget` — уже разрешённая цель (точка + индекс звезды для прыжка).
- `TravelStepContext` — радиус стыковки для `kLand`.
- `advance_ship_order(ship, target, context)` — один ход:
  - `kMove`: идёт на `Speed` единиц к `OrderDestination`, на достижении —
    `kNone`;
  - `kJump`: при первой атаке платит `Round(dist)` топлива (если
    `dist > Min(jump_range, fuel)` — отмена), ставит
    `days = Max(2, Round(dist*0.1)+1)`, входит в гиперпространство; по нулю
    счётчика — прибытие, `current_star = target.star_index`;
  - `kTakeoff`: завершается за один ход;
  - `kLand`: идёт к точке цели, в радиусе стыкуется (`docked`/`on_planet`);
  - `kFollowShip`: идёт к цели, сам не завершается.
- Хелперы: `movement_speed(Speed)=Speed*0.005`,
  `calculate_jump_travel_days` (`aShip.pas:9904`),
  `fuel_limited_jump_range`, `estimate_travel_turns` (`aShip.pas:3362`).

## Формулы (из оригинала)

- `MovementSpeed = Speed * 0.005` (`aShip.pas:162`); на прямой за ход корабль
  проходит примерно `Speed` единиц (`MovementSpeed*200*scale`).
- `CalculateJumpTravelDays = Max(2, Round(dist*0.1)+1)` (`aShip.pas:9904`).
- Прыжок списывает `Fuel -= Round(dist)`; диапазон ограничен
  `Min(GetJumpRange, Fuel)`.

## Проверка

- `travel_simulation_tests` (новый ctest): хелперы, `kMove` (10+10+10 →
  прибытие), `kTakeoff`, `kLand` (стыковка в радиусе), `kJump`
  (топливо/отсчёт/прибытие/звезда и отмена при нехватке топлива),
  `kFollowShip`. host Release и ASan — **40/40**.

## Отложено / не смоделировано

- `kJumpHole` (два слова `OrderStateData`: счётчик + направление) и `kTeleport`.
- Кривые пути/повороты (`MovementStepScale`/`TurnRate`) — порт использует прямую.
- Привязка к `script_fun`/`turn` (мост `order → advance_ship_order → script`),
  по-звёздные ростеры, `TransferToStar`, топливо/движок из оборудования,
  chaotic RNG, save/load.
- VPK/`verify_vita_run.py` не менялись: модуль пока не подключён к слайсу.
