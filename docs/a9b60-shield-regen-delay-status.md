# A9b60 — аркада: задержка регенерации щита

## Что сделано

- `Ship::shield_regen_delay` (0) и `shield_hit_tick`; `apply_ship_damage`
  принимает `tick` и записывает его при уроне; `shield_regen_ready(ship,
  tick)` = `tick − shield_hit_tick ≥ delay`.
- `World::step` регенерирует только при готовности; попадания снарядов
  передают `tick_`.
- `shield_tests`: готовность до/после попадания, границы задержки, реальная
  последовательность тиков (нет регена в задержке, затем +5/тик).
- Демо: regen 1/тик, delay 5 → `arcade shield sim: 100 delay 5`.

## Проверка

Vita3K **PASS**; VPK 1 239 123 B. Release и ASan — **79/79**.

## Отложено

- Регенерация только вне боя по флагам, энергия, палитры, zv.
