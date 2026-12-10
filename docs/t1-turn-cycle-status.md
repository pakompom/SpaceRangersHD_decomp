# T1 — ходовой тик script-галактики

## Что сделано

Первый срез дорожной карты ходового цикла (`docs/grand-systems-roadmap.md`,
«T1..T4»). Добавлен `ScriptFunState::advance_turn()` — один ход над
script-галактикой: инкремент `turn`/`current_turn`/`economy.current_turn`,
`advance_ship_orders()` и поворот орбит планет. Слайс делает два хода,
VPK/verify обновлены.

## Поведение

`advance_turn()`:
- `++turn; ++current_turn; economy.current_turn = current_turn`;
- `advance_ship_orders()` (D53: kMove/kTakeoff/kLand/kFollowShip через
  `travel`);
- для каждой планеты с ненулевой `orbital_velocity`:
  `angle = fmod(angle + velocity, 360)`, отрицательные → +360.

## Слайс и проверка

Блок `advancing turn cycle`: звезда-цель, корабль (`speed=1`, `kMove`,
`dest_x=10`) и планета (`angle=350`, `velocity=20`); два `advance_turn()`;
лог `turn cycle: x 2 angle 30 turn 2`. `verify_vita_run.py` пинует строку.
Vita3K: **PASS**, 60 кадров, frame p50/p95 16 653/16 780 мкс, `heap_peak`
6 953 392 B; VPK 1 095 046 B.

## Тесты

`test_advance_turn` (host): корабль сдвигается 0→1→2; орбита 350→10→30
(перенос через 360); `turn`/`current_turn`/`economy.current_turn` растут; два
хода подряд. Release и ASan — **45/45**.

## Отложено / дальше

- Тонкий runtime-цикл `turn::StarTurnState` (`prepare_star_next_day`)
  по-прежнему отдельный; соединение с script-галактикой — через мост/шину
  (T2+), без инверсии слоёв.
- **T2**: поля `StarInfo::map_diameter`/`generation_seed`, `ShipInfo::seed`/
  `engine`/`jump_range`, `PlanetInfo::radius` (и прокидывание `map_diameter` из
  генератора).
- **T3**: `OrderTakeOff`/`MakeShipEnterStar` (геометрия/RNG); **T4**:
  `ShipCanJump`/`ShipFreeFlight` (двигатель/AI).
