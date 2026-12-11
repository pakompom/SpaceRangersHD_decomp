# A9b36 — аркада: анимация корабля по состояниям

## Что сделано

- `make_hsai_range_clip(file, first, count, …)`: клип по непрерывному
  диапазону кадров с клампингом (отрицательный старт → 0, за концом → пусто).
- `ShipVisualState` (`kIdle/kThrust/kAttack/kHit`) → `ShipAnimRange`
  (0/16/32/48, по 16 кадров; idle/thrust loop, attack/hit once) и
  `make_ship_hsai_clip`.
- `ship_animation_tests`: раскладка блоков, непрерывность/покрытие 64,
  one-shot конец, клампинг диапазонов.
- Слайс: `arcade ship states: idle 0 thrust 16 attack 32 hit 48 once -1`.

## Спеки (параллельно)

- `docs/a9b36-zbuffer-plan.md` — per-pixel depth buffer.
- `docs/a9b36-compose-optin-plan.md` — opt-in compose (env/маркер).

## Проверка

Vita3K **PASS**; VPK 1 219 512 B. Release и ASan — **76/76**.

## Отложено

- z-buffer, opt-in compose, HSAI-палитры, привязка состояний к миру.
