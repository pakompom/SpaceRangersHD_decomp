# D39 — приказы корабля (дешёвый набор)

## Что сделано

Готовый дизайн (`docs/orders-travel-design.md`) разделил кластер приказов на
дешёвые сеттеры/геттеры полей и исполнение хода. D39 берёт дешёвую часть.
Неизвестных функций `74 → 67`, биндингов `227 → 235`.

| Функция | Живых вызовов |
|---|---:|
| `ShipIsTakeoff` | 28 |
| `ShipOrderObj` | 19 |
| `OrderFollowShip` | 17 |
| `OrderMove` (координатная форма) | 31 |
| `ShipOrder` | 7 |
| `ShipOrderData1` | 7 |
| `ShipOrderData2`, `ShipTurnBeforeEndOrder` | парные/4 |

## Модель

`ShipInfo` получил общие поля приказа: `order` (`TShipOrder`: none 0…teleport 7,
совпадает с `simulation::ShipOrder`), `order_target` (handle, 0 = nil),
`order_data` (`OrderStateData`, два слова), `order_destination_x/y` (`Single`),
`order_absolute`. Константы `k_order_*` повторяют enum. D18-поля
`landing_target`/`landing_absolute` оставлены и синхронизированы: `OrderLanding`
теперь ставит ещё `order = kOrderLand`/`order_target`/`order_absolute`, а
`OrderNone` их чистит (`order_none`).

## Семантика

- `ShipIsTakeoff(ship)` = `order = soTakeoff` (ровно 1 аргумент).
- `OrderFollowShip(ship, target[, mode, absolute])` — `OrderNone(False)`, затем
  `order = soFollowShip`, `order_target = target`, `order_data = mode`, флаг;
  нулевой ship/target — no-op.
- `ShipOrder(ship[, value | 'X'|'Y'[, v]])` — сырой `order` (int) или координата
  `OrderDestination` (`float`); `'X'`/`'Y'` при неизвестном ключе — ошибка.
- `ShipOrderData1/2` — младшее/старшее слово `order_data`, запись сохраняет
  вторую половину.
- `ShipOrderObj` — `order_target`.
- `OrderMove(ship, x, y[, absolute])` — `if Speed > 0` (иначе `OrderNone`) ставит
  `soMove`, `OrderDestination=(x,y)`, флаг, `OrderTarget=0`. Place-форму
  (`OrderMove(ship, place)`) порт не поддерживает (нужна геометрия
  `TScriptPlace`); в корпусе её нет, поэтому — `ScriptError`.
- `ShipTurnBeforeEndOrder` = `EstimateOrderTravelTurns`:
  `Round(dist/(Speed+1)) + 1` для move/jump/jumpHole (до `OrderDestination`) и
  land/followShip (до позиции цели), иначе `0`.

Сеттеры не трогают `AbsoluteScriptOrder`: оригинал временно обнуляет и
восстанавливает его, то есть `OrderLock` их не блокирует.

## Что показал прогон

- host `ctest` — 39/39 (Release и ASan).
- Корпус: `74 → 67`.
- Vita3K, блок `running ship orders` (корабли в `(0,0)`, `speed = 9`):
  ```
  ship orders: takeoff 1 follow 6 target 2 move 1 x 30 turn 6
  ```

## Проверка

- `script_fun_tests`: `test_ship_orders` — `ShipIsTakeoff`, `ShipOrder(5)`,
  `OrderFollowShip` (order/target/mode), `ShipOrder` X/Y, `OrderMove` до
  `(30,40)`, `ShipTurnBeforeEndOrder = 6`, `OrderNone` очищает.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- Приказы не исполняются: ходовой симуляции (`NextDay`/`PrepareTurnMovement`/
  `TransferToStar`) у порта нет, поэтому `order` остаётся до смены скриптом.
- `ShipOrder`/`ShipOrderObj` для игрока с `PendingPlayerFollowTarget` в
  оригинале дают `-1`/pending-цель; поля в порту нет, читается `order`.
- Place-форма `OrderMove` не перенесена (нужны `PlaceKind`/`MapDiameter`/
  `SafeRadius`/seed).
- Отложены: `OrderTakeOff` (27, геометрия/RNG), `MakeShipEnterStar` (27),
  `OrderJumpHole` (2, нужен `THole`), `OrderForsage` (4), `ShipCanJump` (14,
  движок/топливо), `ShipFreeFlight` (23, симуляция).
