# A9b2 — аркада: перепроекция карты и health bars

## Что сделано

- MAP-кадр перерисовывается под follow-камеру игрока (`ArcadeCamera`): фон
  `8,10,16`, видимые stop-линии проецируются `project_point` (бэк-полушарие
  отсекается), цвет из буфера.
- Маркеры кораблей + health bars (20×3, синий фон, красная доля
  `health/max_health`), HUD-текст.

## Спеки (параллельно)

- `docs/a9b2-reprojection-plan.md` — стоимость/кэш карты (2 МБ base, dirty
  rebuild), слои маркеров/баров, бюджет памяти.
- `docs/a9b3-homing-weapons-plan.md` — W01 (доворот 4°/тик), W02 (фазы), W05
  (TurnDelta/Disrupt), расширение `Projectile`/World, тесты W1–W18.

## Проверка

Логи прежние (`arcade markers: ships 4 visible 1`); Vita3K **PASS**; VPK
1 180 452 B. Release и ASan — **58/58**.

## Отложено

- Кэш базовой карты и offscreen-маркеры, полигоны в камере, health-бары по
  видимости; навигация/манёвры (A9b2b/A9b3), homing-оружие, `repel_overlaps`.
