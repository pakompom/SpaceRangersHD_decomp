# A9b51 — аркада: второй HSAI и ключ кэша по ассету

## Что сделано

- `select_ship_hsai(role)`: player/dead/hit → `ships.pkg DATA/Ship/x0.hai`,
  enemy → `x1.hai`, ruins → `x2.hai`.
- `ship_assets_tests`: маппинг ролей на листы и пакет.
- Общий `HsaiFrameCache` в слайсе теперь ключуется по имени ассета и
  диспетчеризует loader (`x0.hai`/`x1.hai`); читаются оба листа.
- Слайс декодирует кадр врага: `arcade ship hsai x1: 128 x 128`; общий кэш
  `hits 1 misses 5 evict 0`.
- Пакет извлекает `x0.hai` и `x1.hai` (по 1.1 MB).

## Проверка

Vita3K **PASS**; VPK 1 236 171 B. Release и ASan — **78/78**.

## Отложено

- `x2.hai`/прочие листы, z-buffer спрайтов, HSAI-палитры, нормализация zv.
