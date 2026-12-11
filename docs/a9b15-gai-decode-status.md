# A9b15 — аркада: декод GAI-кадра

## Что сделано

- `arcade::decode_gai_frame(blob, file, index, Image&)` — берёт каталог-запись,
  разжимает `'ZL'`-zlib или берёт raw, затем `assets::decode_gi`; отсутствующий
  кадр/битые данные → false.
- `srhd_game_arcade` линкует `srhd_assets`/zlib.
- Слайс: `EXPL0_F` кадр 1 → `arcade gai frame: 6 x 8` (совпадает с разбором).

## Спеки (параллельно)

- `docs/a9b15-rewards-economy-checklist.md` — `RewardItem`/`RewardFactory`,
  формулы/гейтинг, мост в script_fun.
- `docs/a9b15-map-cache-checklist.md` — кэш карты и `Renderer::update`.

## Тесты

`arcade_gai_tests` (парсер) плюс путь декода в слайсе; Release и ASan —
**63/63**.

## Проверка

`arcade gai frame: 6 x 8`; Vita3K **PASS**; VPK 1 194 154 B.

## Отложено

- `origin` кадра, LRU-кэш кадров, CPU blit с alpha, реальные спрайты
  кораблей/взрывов, кэш карты, реальные награды.
