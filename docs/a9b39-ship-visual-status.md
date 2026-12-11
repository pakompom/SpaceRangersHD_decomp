# A9b39 — аркада: ship visual state из мира

## Что сделано

- `ship_visual_state(alive, attacking, disrupted, speed, threshold=0.5)`:
  dead/disrupted → hit; недавний выстрел → attack; скорость > порога →
  thrust; иначе idle (порог строгий).
- `ship_animation_tests`: приоритеты hit > attack > thrust > idle, порог,
  dead→hit.
- Слайс: по кораблям `world.ships()` (скорость из velocity, attack по
  `weapon.last_fire_tick + 10 >= tick`, disrupt по `disrupt_until_tick`):
  `arcade ship visual: idle 0 thrust 0 attack 1 hit 0` (игрок выстрелил).

## Проверка

Vita3K **PASS**; VPK 1 224 621 B. Release и ASan — **77/77**.

## Отложено

- Привязка кадра к рендеру корабля (clip + HSAI-кэш на корабль), depth для
  линий, кэш base, HSAI-палитры.
