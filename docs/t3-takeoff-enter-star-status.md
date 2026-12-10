# T3 — OrderTakeOff / MakeShipEnterStar

## Что сделано

Третий срез ходового цикла. Портируются `OrderTakeOff` (`aScriptFun.pas:8219`)
и `MakeShipEnterStar` (`:10117`) с **упрощённой детерминированной геометрией**;
конфликт-цикл и точная формула `GenerationSeed*Seed*Turn` — расхождение
(задокументировано). Добавлены поля `ShipInfo::last_docked_planet`,
`transit_origin_star`, `movement_direction`. Слайс упражняет оба, VPK/verify
обновлены.

## OrderTakeOff

`OrderTakeOff(ship)`:
- `speed<=0` → `OrderNone`;
- если корабль на планете (`ship.planet>=0`): `order=kTakeoff`,
  `last_docked_planet=planet`, позиция = орбита планеты
  (`space::planet_orbit_position`), цель = позиция + `polar_to_point(angle,400)`
  (`trunc`), `movement_direction = point_bearing_degrees(pos,dest)`;
- угол: `seeded_int_range(0,360, planet.random_state * ship.seed * (turn+1))`
  вместо произведения `GenerationSeed*Seed*Turn*(attempt+1)`.
- `AbsoluteScriptOrder` не блокирует (в оригинале SF его временно обнуляет).

Расхождение: нет перебора конфликтов с другими `soTakeoff`-кораблями у той же
планеты.

## MakeShipEnterStar

`MakeShipEnterStar(ship, star, origin, state)`:
- `order=kJump`, `order_data=state`, `in_hyperspace=true`, `star=star`,
  `transit_origin_star=origin`, `planet=-1`, `docked_to=0`, `in_space=true`;
- `movement_direction = point_bearing_degrees(origin.pos, star.pos)`;
- если `last_docked_planet==0` — `home_planet`.

## Слайс и проверка

Блок `running takeoff and enter star`: `order t3: takeoff 5 enter 3 hyper 1`.
`verify_vita_run.py` пинует строку. Vita3K: **PASS**, 60 кадров, frame p50/p95
16 663/17 012 мкс, `heap_peak` 6 953 392 B; VPK 1 098 643 B.

## Тесты

`test_takeoff_and_enter_star` (host): takeoff-ордер, `last_docked_planet`,
направление 0..360, дистанция цели ≈400; enter-star: jump/hyperspace/звезда/
происхождение/state word/сброс планеты/fallback дома. Release и ASan —
**45/45**.

## Дальше

- **T4**: `ShipCanJump`/`ShipFreeFlight` на `engine`/`jump_range`.
- Полный `OrderTakeoff` (конфликты, `Seed`) и `GenerationSeed` планеты — при
  появлении точной модели seed/ростера.
