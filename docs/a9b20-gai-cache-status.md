# A9b20 — аркада: LRU-кэш GAI-кадров

## Что сделано

- `GaiFrameCache`: LRU по числу кадров и суммарным пиксельным байтам, loader
  инъектируется (лямбда оборачивает `decode_gai_frame`); пустые кадры кэшируются,
  ошибки загрузчика — нет; `Stats{hits,misses,evictions}`.
- `gai_cache_tests`: cold/hit, вытеснение LRU, oversized не кэшируется, пустой
  кадр, сбой загрузчика.
- Слайс: два обращения к `EXPL0_F` кадр 1 → `arcade gai cache: hits 1 misses 1 evict 0`.

## Спеки (параллельно)

- `docs/a9b20-map-cache-final.md` — `Renderer::update`, `ArcadeMapCache`.
- `docs/a9b20-respawn-plan.md` — респавн нового боя через `World::respawn`.

## Проверка

`arcade gai cache: hits 1 misses 1 evict 0`; Vita3K **PASS**; VPK 1 198 246 B.
Release и ASan — **66/66**.

## Отложено

- Кэш карты, реальная выдача наград, респавн нового боя, GAI-кадры анимации.
