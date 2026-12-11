# A9b26 — аркада: GXM in-place update кэша

## Что сделано

- `slice::Renderer::update(handle, image)` (дефолт `false`) и
  `GxmRenderer::update`: проверки handle/формата/размера, `sceGxmFinish`, построчная
  копия в существующий `Block` (descriptor/handle сохраняются), хвост строки
  зануляется.
- `Texture` хранит `data/stride/width/height`; `upload` их заполняет.
- Слайс публикует `ArcadeMapCache` через реальный `GxmRenderer`
  (upload → update), лог `arcade map cache: rebuilds 1 uploads 1 updates 1 reuse 1`.

## Спеки (параллельно)

- `docs/a9b26-map-raster-plan.md` — `map_raster` библиотека для `Rebuild`.
- `docs/a9b26-compose-code-plan.md` — compose-слой GAI (canvas/deltas).

## Проверка

Слайс `PASS`; загрузка кэша без новых аллокаций; VPK 1 202 647 B. Release и
ASan — **69/69**.

## Отложено

- Реальная растеризация карты в кэш, compose-ассеты, барьер `wait_all_buffers`.
