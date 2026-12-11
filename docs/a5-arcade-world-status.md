# A5 — аркада: сферическая физика и World::step

## Что сделано

- `srhd::game::arcade::sph`: `wrap_heading`, `heading_difference`,
  `remap_clamped`, `spherical_distance`, `advance_along_bearing`,
  `advance_and_travel_bearing` (портированы из `ab_Global.pas`).
- `world`: `Ship` (состояние/скорость/тяга/поворот/масштабы), `World::step`
  (порядок: `update_state` всех → `advance` всех), тяга, кламп `MaxSpeed`, drag,
  игровой дрейф-поворот, сферический перенос.
- Слайс: корабль из зоны `Kind=1`, 10 тиков с поворотом → лог
  `arcade world: tick 10 lon 215 polar 78 speed 2`.

## Тесты

`arcade_world_tests`: wrap/difference/дистанция/перенос к полюсу; `Thrust=2.5,
Mass=10 → 0.25`; кламп поворота; детерминизм двух миров; конечность состояния.
Release и ASan — **54/54**.

## Отложено (A6)

- Гравитация/урон зон, `ZoneDamageEnabled`, `reflect_movement` от stop-линий,
  `repel_overlaps`, оружие/снаряды (`ab_W*`), стены/триггеры, ИИ (A7).
- Рендер маркеров кораблей и игровой цикл в слайсе.
