# D53 — мост перелётов (ядро) и `OrderJumpHole`

## Что сделано

По `docs/travel-bridge-plan.md` к `ScriptFunState` подключён модуль
`srhd_game_travel` (слой A — пошаговое движение) и добавлен биндинг
`OrderJumpHole`. Неизвестных функций `34 → 33`, строк регистрации биндингов
`265 → 266`.

## advance_ship_orders

`ScriptFunState::advance_ship_orders()` проходит по кораблям и для приказов
`kMove`/`kTakeoff`/`kLand`/`kFollowShip`:

- собирает `travel::ShipTravelState` из `ShipInfo` (позиция, скорость, order,
  order_data, destination, star, fuel);
- резолвит `TravelTarget` из `object_position` цели (звезда/планета/корабль);
- вызывает `travel::advance_ship_order` (`landing_radius = 1`, стыковка по
  достижении точки);
- пишет обратно `x/y` (`delphi_round`), а при завершении приказа очищает
  `order`/`order_target`/`order_absolute`; `docked` снимает `in_space`.

`kJump`/`kJumpHole`/`kTeleport` пока не двигаются — нужен движок звёзд/
транзита (дистанция, топливо, кольцо вылета).

## OrderJumpHole

`OrderJumpHole(ship, hole[, absolute])`: при `Speed > 0` ставит `order =
soJumpHole`, `order_target = hole`, а `OrderDestination`/`OrderStateData` —
`Position1`/`2` в зависимости от того, совпадает ли `ship.star` с `Star1`
(`2` или `$10002`). При нулевой скорости — `OrderNone`.

## Что показал прогон

- host `ctest` — 42/42 (Release и ASan).
- Корпус: `34 → 33`.
- Vita3K, блок `running order advance` (ход на 10 к (30,0), затем прыжок в дыру):
  ```
  order advance: x 30 cleared 1 jump 4 data 2
  ```

## Проверка

- `script_fun_tests`: `test_ship_orders_advance` — ход до прибытия и очистка
  приказа, взлёт за один ход, `follow` двигает и не завершается, `OrderJumpHole`
  (order/target/data/destination).
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- `advance_ship_orders` никто не вызывает в реальном прогоне миссий (у порта нет
  ходового цикла над `ScriptFunState`); инфраструктура готова к подключению в
  `turn`/`galaxy_runtime` (следующий слой плана).
- `kLand` стыкуется при достижении точки (`landing_radius = 1`), а не по
  оригинальному `CanLand`; `soJump`/`soJumpHole`/`soTeleport` не двигаются.
- Оригинальный `TStar.NextDay` строит кривые пути; порт идёт по прямой
  (`movement_speed`, но шаг = `Speed`).
- Дыры/топливо/двигатель не влияют на завершение (нужен D54 с `jump_range`).
