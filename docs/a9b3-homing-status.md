# A9b3 — аркада: homing-оружие (W01)

## Что сделано

- `Weapon.turn_speed` (0 = прямой, 4 = W01) и `Projectile.turn_speed`;
  `fire` копирует.
- `advance_projectiles`: при `turn_speed>0` снаряд находит ближайшего живого
  врага команды источника, доворачивает курс к нему не более чем на
  `turn_speed` за тик (`heading_difference`/`bearing_to`), пересчитывает
  скорость и затем двигается.
- Слайс: оружие с `turn_speed=4` (лог `shots 1`).

## Спеки (параллельно)

- `docs/a9b4-navigation-maneuvers-impl-plan.md` — маршруты зон (next-hop O(1)),
  сенсоры 8 направлений (4 тика, 1e20), пять манёвров, фазы A9b4a/b.
- `docs/a9b5-transitions-rewards-plan.md` — триггер Kind=2..4, map transition/
  battle exit, rewards `GetRewardItem`, `ArcadeJourney`/`ExitEvent`.

## Тесты

`arcade_weapons_tests`: homing-снаряд, запущенный на восток, доворачивает курс к
северной цели (<90°, >0°); прямые тесты без регрессий. Release и ASan —
**58/58**.

## Проверка

Логи прежние; Vita3K **PASS**; VPK 1 181 065 B.

## Отложено

- W02 фазы, W05 TurnDelta/Disrupt, веера, бонусы/перезарядка, щит/друг-огонь.
- Навигация/манёвры (A9b4), переходы/награды (A9b5).
