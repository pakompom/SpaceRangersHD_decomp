# A9b32 — аркада: compose с базовым изображением

## Что сделано

- `GaiComposeBase` (image + origin относительно GAI bounds) и
  `decode_gai_base(bytes, file, base)` (bounds `0x08..0x14`, `decode_gi`).
- Перегрузка `compose_gai_frame(…, const GaiComposeBase&, …)`: base рисуется
  один раз при reset, затем дельты; смена указателя base вызывает reset.
- `GaiComposeState::base`; старый вызов без base сохранён (пустая base).
- `gai_compose_tests`: base-only, дельта поверх base, смена base сбрасывает.
- Слайс на реальном `mainmenu.pkg:DATA/FormMain3/2GaalShip.{gai,gi}`:
  `arcade compose base: required 1 base 661 x 642 canvas 661 x 642 status 0`.

## Проверка

Vita3K **PASS**; VPK 1 207 473 B. Release и ASan — **72/72**.

## Отложено

- HSAI-декодер, кэш base по ключу пакета, opt-in `SRHD_ARCADE_COMPOSE`,
  painter-сортировка полигонов.
