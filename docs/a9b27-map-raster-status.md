# A9b27 — аркада: растеризация карты в кэш

## Что сделано

- `rasterize_map(Image&, ArcadeMap, ArcadeCamera, options, stats)`: проекция
  видимых stop-линий (радиус точки или fallback), бэк-куллинг, Брезенхем с
  клиппингом, цвет из `color_buffer` (RGBA→BGRA), `MapRasterStats`.
- `map_raster_tests`: видимая линия, бэк-куллинг, скрытые/битые линии, цвет.
- Слайс: кэш 960×544 перестраивается через `rasterize_map`;
  `arcade raster: segments 1805 culled 2781 pixels 7023`.

## Спеки (параллельно)

- `docs/a9b27-compose-impl-plan.md` — compose-слой GAI (canvas/deltas).
- `docs/a9b27-ship-asset-decode-plan.md` — HSAI/2Ship/HIT/EXPL загрузка.

## Проверка

`arcade raster: segments 1805 culled 2781 pixels 7023`; Vita3K **PASS**;
VPK 1 203 640 B. Release и ASan — **70/70**.

## Отложено

- Заливка полигонов, compose-ассеты, реальные ship-ассеты.
