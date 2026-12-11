# A9b4 — аркада: навигация и repel

## Что сделано

- `arcade::ZoneGraph` — веса связей как сферическая дистанция центров, all-pairs
  next-hop (Floyd-релаксация): `next_hop`, `connected`, `route_distance`.
- `World::repel_overlaps` на чётных тиках: при `alive && health>0` и
  `zone_radius+zone_radius > distance > 0` скорость заменяется на
  `max(1,|v|/2)` по направлению от другого к объекту; без `break` (последний
  «другой» побеждает), как в нативе.
- Слайс строит граф и логирует `arcade nav: zones 118 hop 28`.

## Спеки (параллельно)

- `docs/a9b5-transitions-rewards-impl.md` — `kReachedExit`/`ExitEvent`,
  `kill_ship`, battle exit snapshot, rewards roll/RNG.
- `docs/a7b-repel-impl-plan.md` — условие/формула/чётность расталкивания.

## Тесты

`arcade_nav_tests`: 0→2 через 1, обратно, изолированная зона, сумма дистанций.
`arcade_world_tests`: repel ждёт чётного тика и расталкивает перекрывающиеся
корабли. Release и ASan — **59/59**.

## Проверка

`arcade nav: zones 118 hop 28`; Vita3K **PASS**; VPK 1 183 230 B.

## Отложено

- Полные 5 манёвров/сенсоры (A9b4b), W02/W05, переходы/награды (A9b5), кэш
  карты/offscreen.
