# A9b29 — аркада: заливка полигонов

## Что сделано

- `rasterize_map` при `include_polygons` проецирует треугольники
  (`ArcadePolygon.points` → `ArcadeMap.points`), куллит по любому невидимому
  углу, заливает через edge-function по bbox (независимо от намотки), цвет из
  `color_offsets[0]`.
- `MapRasterStats` расширен: `polygons/culled_polygons/polygon_pixels` (пиксели
  линий и полигонов считаются раздельно).
- `map_raster_tests`: флаг off/on, покрытие, раздельные счётчики, бэк-куллинг.
- Слайс: `arcade raster polys: 4319 culled 6122 pixels 36218`.

## Спеки (параллельно)

- `docs/a9b29-ship-loader-final.md` — `ShipAssetLoader`/HSAI/пакеты.
- `docs/a9b29-compose-base-plan.md` — compose с base `.gi` (2Ship/2Gaal).

## Проверка

`arcade raster polys: 4319 culled 6122 pixels 36218`; Vita3K **PASS**;
VPK 1 204 864 B. Release и ASan — **71/71**.

## Отложено

- Обводка/сортировка полигонов, ship-ассеты, реальный compose с base.
