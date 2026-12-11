# A9b42 — аркада: кэш базовых изображений

## Что сделано

- `GaiBaseCache`: LRU по ключу (пакет/путь + границы GAI), лимиты count и
  pixel-bytes, `Stats {hits, misses, evictions}`, инъектируемый
  `Loader(key, GaiComposeBase&)`.
- `gai_base_cache_tests`: miss/hit/повторная загрузка, capacity/evictions,
  bytes, отсутствие loader.
- Слайс: default-путь `2GaalShip` грузит base через кэш и повторно читает
  его же: `arcade compose cache: hits 1 misses 1 evict 0` (base 661×642,
  композит по-прежнему `status 0`).

## Проверка

Vita3K **PASS**; VPK 1 228 156 B. Release и ASan — **78/78**.

## Отложено

- Ключ с data_size/версией, общий кэш для opt-in `2Ship*`, HSAI-палитры,
  нормализация zv, размер/ориентация спрайтов.
