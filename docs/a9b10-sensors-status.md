# A9b10 — аркада: сенсоры и обход

## Что сделано

- `World::clearance_in_direction` — минимальная дистанция до collidable stop-линий
  в направлении пеленга (проекция в локальную (right,forward) плоскость,
  пересечение луча с отрезком), иначе `1e20`.
- `Ship.obstacle_forward/left/right`; в `update_ai` после манёвра считается
  forward/left(−45)/right(+45); при `forward<60` `turn_input` переопределяется в
  сторону большей из left/right.
- Слайс: `arcade avoid: fwd -1 left -1 right -1` (рядом стен нет → значение
  «бесконечно» отображается как -1).

## Спеки (параллельно)

- `docs/a9b10-zoom-maptravel-impl-checklist.md` — фазы zoom/travel,
  `CameraTransition`, `ArcadeJourney`.
- `docs/a9b10-assets-rewards-impl-checklist.md` — GAI/GI спрайты из `arcade.pkg`,
  CPU/GXM рендер, reward resolver.

## Тесты

`arcade_ai_tests`: стена впереди в 40 units → `obstacle_forward<60`, поворот
переопределён; близкая/боковая/дальняя цели по-прежнему выбирают манёвры.
Release и ASan — **60/60**.

## Проверка

`arcade avoid: fwd -1 left -1 right -1`; Vita3K **PASS**; VPK 1 186 572 B.

## Отложено

- Полные 8 сенсоров с шагом 4 тика и уровнями 0..3, zoom/map-travel, GAI-ассеты,
  reward resolver.
