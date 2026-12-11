# A9b8 — аркада: W02/W05

## Что сделано

- `Weapon.kind/arm_ticks/turn_delta`, `Projectile.kind/phase/arm_tick/turn_delta/
  disrupt`; `Ship.disrupt_until_tick`.
- **W02** (kind=2): phase 0 до `tick > arm_tick`, затем phase 1 (скорость 0),
  мгновенный доворот к врагу `<300` со скоростью 2, истечение `tick > expire_tick`;
  владелец исключается только в phase 0, в phase 1 мина может попасть в своего.
- **W05** (kind=3): `TurnDelta` применяется после шага (`offset/5`); попадание
  ставит `disrupt_until_tick` (`+damage`, кламп 350 игроку), `update_state`
  масштабирует скорость/поворот (игрок 0.7/0.6, прочие 0.5/0.4).
- Слайс использует W01 (лог не меняется).

## Спеки (параллельно)

- `docs/a9b8-map-cache-checklist.md` — dirty-camera base map (2 МБ),
  `Renderer::update`/double-buffer риск.
- `docs/a9b8-sensors-maneuvers-checklist.md` — 8 сенсоров, пороги, пять манёвров.

## Тесты

`arcade_weapons_tests`: W02 арм/истечение, W05 TurnDelta (+3°), W05 Disrupt на
цели. Release и ASan — **60/60**.

## Проверка

Логи прежние; Vita3K **PASS**; VPK 1 184 976 B.

## Отложено

- Кэш карты, сенсоры/манёвры, полный zoom/map-travel, ассеты/награды.
