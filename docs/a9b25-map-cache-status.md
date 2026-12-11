# A9b25 — аркада: CPU map cache

## Что сделано

- `ArcadeMapCache`: hard-ключи (radius, include_polygons, пустая база) и
  soft-камера (longitude/polar, eps 1e-3) запускают `Rebuild`-лямбду;
  `publish` делает upload один раз, затем update; `MapTextureSink` абстрагирует
  GPU; `MapCacheStats`.
- `map_cache_tests`: rebuild/publish, покой без rebuild, камера/радиус/флаги,
  отсутствие базы.
- Слайс: `arcade map cache: rebuilds 1 uploads 1 updates 1 reuse 1`.

## Спеки (параллельно)

- `docs/a9b25-gxm-update-plan.md` — `Renderer::update` + барьер буферов.
- `docs/a9b25-compose-pipeline-plan.md` — compose-слой GAI (canvas/deltas).

## Проверка

`arcade map cache: rebuilds 1 uploads 1 updates 1 reuse 1`; Vita3K **PASS**;
VPK 1 202 592 B. Release и ASan — **69/69**.

## Отложено

- Подключение к `GxmRenderer` (in-place update), реальная растеризация карты в
  кэш, compose-ассеты кораблей.
