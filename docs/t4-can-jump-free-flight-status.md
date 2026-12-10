# T4 — ShipCanJump / ShipFreeFlight

## Что сделано

Последний срез ходового цикла. `ShipCanJump` проверяет пары звёзд по
`ShipInfo::jump_range` (и топливу), `ShipFreeFlight` — записанный no-op (AI не
портирован). Слайс упражняет оба, VPK/verify обновлены. Добавление имён снизило
missing до **24**; ходовой цикл T1–T4 закрыт.

## ShipCanJump

`ShipCanJump(ship, star1, star2, …, [, 1])` (`aScriptFun.pas:1841`):
- `require_min_argc(…, 3)`, `av[0]=0`;
- замыкающий `1` (при `>=4` аргументах) включает проверку топлива;
- `range = ship.jump_range`, при проверке `range = min(range, ship.fuel)`;
- для каждой пары `(av[i], av[i+1])` — `Round(distance(star.pos))`; если
  `> range` → 0; иначе 1.
- Позиции — `StarInfo::x/y` (галактические координаты); точный `GetJumpRange`
  (двигатель/артефакты) отложен — используется кэш `jump_range`.

## ShipFreeFlight

`ShipFreeFlight(ship[, mode])` (`:12743`): `NextDayLogic` и шесть AI-режимов не
моделируются — вызов записывается, `require_ship` проверяет `nil`.

## Слайс и проверка

Блок `running jump check and free flight`: звёзды 0/10/30, `jump_range=15`,
`fuel=12`; `jump t4: a 1 b 0 c 1 d 0`. `verify_vita_run.py` пинует строку.
Vita3K: **PASS**, 60 кадров, frame p50/p95 16 655/16 982 мкс, `heap_peak`
6 953 392 B; VPK 1 100 913 B.

## Тесты

`test_can_jump_and_free_flight` (host): в пределах/вне дальности, топливо выше/
ниже дистанции, `ShipFreeFlight` записывает вызовы. Release и ASan — **45/45**.

## Итог цикла

T1 `advance_turn` (ордера+орбиты), T2 поля, T3 `OrderTakeOff`/
`MakeShipEnterStar`, T4 `ShipCanJump`/`ShipFreeFlight`. Отложено: точный
`GetJumpRange`/двигатель, конфликты takeoff, AI (`NextDayLogic`).
