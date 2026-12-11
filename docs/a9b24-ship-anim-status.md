# A9b24 — аркада: анимация на корабль

## Что сделано

- `ShipAnimState { asset, start_tick, mode }` и `ship_anim_frame(...)` поверх
  `gai_anim_source_frame`: у каждого корабля свой старт/ассет/режим.
- `gai_anim_tests`: изоляция двух кораблей, разные start_tick, `kOnce` на
  корабль.
- Слайс: `arcade ship anim: 1 1 0 0` (четыре старта 0..3 при мире-тике 5).

## Спеки (параллельно)

- `docs/a9b24-map-cache-final.md` — финальный план `ArcadeMapCache`.
- `docs/a9b24-ship-assets-plan.md` — реальные GAI-ассеты (HSAI/2Ship/EXPL/HIT).

## Проверка

`arcade ship anim: 1 1 0 0`; Vita3K **PASS**; VPK 1 201 007 B.
Release и ASan — **68/68**.

## Отложено

- Кэш карты, загрузка реальных ship-ассетов/compose, idle/thrust/hit состояния.
