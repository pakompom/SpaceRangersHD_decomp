# A9b67 — аркада: живой HUD-текст игрока

## Что сделано

- Статическая строка `HP 200  HOSTILES 3` (с A9b1) заменена на реальное
  состояние игрока: `HP round(health)` и `HOSTILES hostiles_alive(team)` для
  корабля с `is_player`, отрисовка через `draw_text` на прежнем месте.
- HUD-заряд оружия (A9b66) перенесён в тот же игрок-блок: подложка 12×40 и
  золотое заполнение считаются от основного оружия найденного игрока
  (`weapons.front()`), а не `ships()[0]`; лог прежний —
  `arcade weapon hud: 100%`.
- Слайс логирует текст строки: `arcade hud text: HP 200  HOSTILES 3`;
  порядок хвоста в `verify_vita_run.py` обновлён (hud text → weapon hud →
  offscreen → markers).

## Проверка

Vita3K **PASS**; VPK 1 242 004 B. Release и ASan — **81/81**.

## Отложено

- Отдельные строки/цвета для HP и HOSTILES, `ACTIVE/VICTORY/EXIT/DEFEAT`,
  обновление HUD по кадрам боя, energy/zv.
