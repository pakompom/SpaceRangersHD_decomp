# A9b68 — аркада: HUD по дизайну §3.2

## Что сделано

- Однострочный HUD A9b67 заменён на три строки по `a9-arcade-hud-markers-design.md`
  §3.2: `HP x/max` (белый, 12,12), `HOSTILES n` (красноватый, 12,24) и
  `ACTIVE/VICTORY/EXIT REACHED/DEFEAT` (зелёный/жёлтый/синий/красный, 12,36)
  из `World::objective()`.
- Слайс логирует `arcade hud: hp 200/200 hostiles 3 state ACTIVE` (формат из
  A9 §5.5); порядок хвоста в `verify_vita_run.py` обновлён.
- Состояния objective уже покрыты `ai_tests` (ACTIVE/VICTORY/DEFEAT) и
  `transition_tests` (DEFEAT/EXIT REACHED); полоса HP 120×8 — отложено.

## Проверка

Vita3K **PASS**; VPK 1 242 449 B. Release и ASan — **81/81**.

## Отложено

- Полоса HP 120×8 (фон/заливка/рамка), панели победы/поражения, energy/zv.
