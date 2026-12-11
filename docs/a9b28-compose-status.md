# A9b28 — аркада: compose-слой GAI

## Что сделано

- `gai_requires_compose` (Flags&1), `GaiComposeState`/`GaiComposeStatus`,
  `compose_gai_frame`: canvas из `gai.bounds`, инкрементально дорисовывает дельты
  `last+1..pos`, reset при смене sequence или шаге назад, прозрачный canvas,
  прямой alpha-over.
- Инъектируемый `GaiFrameProvider` (по умолчанию `decode_gai_frame`) для тестов.
- `gai_compose_tests`: накопление/сохранение, reset, no-op на той же позиции,
  guard'ы, Flags, пустой кадр.
- Слайс: `arcade compose: required 0` (`EXPL0_F` не compose-файл).

## Спеки (параллельно)

- `docs/a9b28-ship-asset-loader-plan.md` — `ShipAssetLoader`/HSAI/пакеты.
- `docs/a9b28-polygon-fill-plan.md` — заливка треугольников в `rasterize_map`.

## Проверка

`arcade compose: required 0`; Vita3K **PASS**; VPK 1 204 448 B.
Release и ASan — **71/71**.

## Отложено

- Реальная композиция `2Ship*`/`2Gaal` с base `.gi`, загрузка ship-ассетов,
  заливка полигонов.
