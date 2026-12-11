# A8 — аркада: оружие и снаряды

## Что сделано

- `Weapon` (ammo/interval/last_fire/damage/speed/lifetime) и `Projectile`
  (state/velocity/damage/source/expire) в `srhd_game_arcade`.
- `Ship.weapons`/`primary_weapon`; `World::fire(index)` (проверка интервала/аммо,
  снаряд копирует состояние, скорость по курсу), `advance_projectiles`,
  `resolve_projectile_hits` (чётные тики, дистанция `collision_radius+3`, урон,
  удаление).
- Порядок `step`: `++tick → update_state → advance ships → advance projectiles →
  (чётный) hits`.
- Слайс: корабль с W03-подобным оружием, один выстрел, 10 тиков → `shots 1`.

## Спеки (параллельно)

- `docs/a9a-arcade-loop-slice-plan.md` — A9a: spawn/AI/objective/camera/markers.
- `docs/a7b-repel-overlaps-design.md` — расталкивание только меняет `Velocity`
  на чётных тиках (`max(1,|v|/2)` по направлению от другого).

## Тесты

`arcade_weapons_tests`: первый выстрел (аммо−1), интервал блокирует повтор,
выстрел после интервала, снаряд попадает и снимает health, удаляется. Release и
ASan — **56/56**.

## Слайс и проверка

`arcade world: tick 10 lon 215 polar 78 speed 2 hp 200 shots 1`; Vita3K **PASS**;
VPK 1 175 015 B.

## Отложено

- Самонаведение/фазы W01/W02/W05, боезапас/перезарядка бонусами, щит/друг-огонь,
  `repel_overlaps`, ИИ/цель/игровой цикл (A9a).
