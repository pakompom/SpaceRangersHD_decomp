# A6 — аркада: гравитация и урон зон

## Что сделано

- `sph::bearing_to` — абсолютный пеленг источник→цель (для силы гравитации).
- `World` принимает зоны (`set_zones`) и в `advance` применяет:
  - гравитацию ближайшей зоны с `GravityStrength != 0`:
    `q = ±min(Limit, |G|·Mass/(D²+0.1))`, `Limit = 8` игроку при `|v|>2`, иначе
    `2`; отталкивание при `G<0` ограничено `Limit/2`;
  - урон/лечение зон с `DamagePerTick != 0` при
    `zone.Radius + ZoneRadius + 5 > distance`.
- `Ship`: `health/max_health`, `collision_radius`, `zone_radius`,
  `gravity_enabled`, `zone_damage_enabled`, `gravity_scale`.
- Слайс включает зоны и логирует `hp`.

## Спеки (параллельно)

- `docs/a6-arcade-collision-design.md` — касательная-плоскость, порог 11,
  отражение `M' = 0.8(M − 2(M·N)N)`, `GetDistances` (1e20), `IsBlocked`.
- `docs/a6-arcade-weapons-design.md` — `TabWeapon`, интервалы/амуниция, снаряды
  W01/W02/W05, коллизия на чётных тиках, урон/щит.

## Тесты

`arcade_world_tests`: гравитация тянет к зоне (polar уменьшается, скорость
меняется); зона урона снижает health 200→190. Release и ASan — **54/54**.

## Слайс и проверка

`arcade world: tick 10 lon 215 polar 78 speed 2 hp 200`; Vita3K **PASS**; VPK
1 174 630 B.

## Отложено

- Отражение от stop-линий/`repel_overlaps` (по a6-collision).
- Оружие/снаряды/урон (по a6-weapons); затем ИИ/игровой цикл (A7).
