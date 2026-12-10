# G2 — генерация галактики: созвездия

## Что сделано

Второй срез генератора (`docs/galaxy-generation-implementation-plan.md`).
`srhd_game_generation` теперь создаёт 20 созвездий: центры, членство,
упрощённое симметричное соседство, `visible`/`home_distance_tier`. Standalone:
`script_fun`/слайс/VPK не менялись, тестов по-прежнему **43**
(`generation_tests` расширены).

## Модель

`GeneratedConstellation{id, center_x, center_y, visible, home_distance_tier,
stars, adjacent}` и `GeneratedGalaxy::constellations`. `GeneratedStar::
constellation` теперь заполняется (0..19).

## Алгоритм

- **Центры**: сетка 5×4 в границах карты (`[8, size_x−8]×[5, size_y−8]`).
- **Членство** (`aGalaxy.pas:6425-6449`): для индекса звезды `I` —
  `I = 70/71 → 19`; `I < 65 → I mod 18`; `65..68 → 18`; `I = 69 → I mod 19`.
  При `I > Stars.Count/1.46` (то есть `I ≥ 51`) с потоком B `< 0.6` звезда
  перераспределяется; прокси «макс. площадь на звезду» — созвездие с наименьшим
  числом звёзд (геометрии у порта нет).
- **Соседство**: у каждого созвездия два ближайших по центру, связь
  симметричная, без дублей и без себя.
- **Tier/visible**: ранжирование центров по расстоянию до середины карты;
  `tier = 0/1/2/3` по полосам ранга, `visible = (tier == 0)` (прокси домашнего
  контура, который в оригинале задаётся `HomePlanet`).

## Проверка

- `generation_tests`: 20 созвездий; каждая звезда ровно в одном (partition),
  совпадает с `star.constellation`; соседство симметрично и без self; tier 0..3,
  `visible == (tier == 0)`; звёзды 70/71 — в скрытом созвездии 19; G1-инварианты
  и детерминизм сохранены.
- host Release и ASan — **43/43**.

## Отложено / дальше

- **G3**: планеты (количество/исключения, владелец/раса, орбиты, наука/экономика)
  и выбор `home_star`/`special_star`; тогда `visible`/tier можно считать точно по
  `HomePlanet`.
- **G4**: мост `apply_generated_galaxy` → `ScriptFunState` (созвездия через
  `AddConstellation`/`AssignStarToConstellation`) + слайс.
- Точные контуры/`SharesOutlineSegment`/`HideSpecialConstellation`,
  перераспределение по площади — позже.
- VPK/`verify_vita_run.py` не менялись: модуль пока не подключён к слайсу.
