# A9b14 — аркада: GAI-парсер

## Что сделано

- `arcade::parse_gai` — заголовок `0x30` (magic `'gai\0'`, version, bounds,
  frame_count, flags, sequence_table_offset/size), каталог кадров
  (`offset/size`, 0 = нет кадра), sequence-таблица (`count`, directory
  `reserved/block_rel`, блок `frame_count + {source,delay}`).
- Слайс читает `DATA/AB/EXPL0_F.GAI` из `arcade.pkg`: `arcade gai: frames 35
  seq 1` (совпадает с разбором).

## Спеки (параллельно)

- `docs/a9b13-rewards-economy-impl.md` — маппинг наград на реальные
  weapon/hull/equipment через фабрику, формулы/гейтинг.
- `docs/a9b12-zoom-maptravel-impl.md` — фазы zoom/travel, `ExitEvent`,
  `ArcadeJourney` (реализован A9b13).

## Тесты

`arcade_gai_tests`: синтетический заголовок/каталог/sequence, короткий ввод.
Release и ASan — **63/63**.

## Проверка

`arcade gai: frames 35 seq 1`; Vita3K **PASS**; VPK 1 191 894 B.

## Отложено

- Декод кадров (raw/ZL → `decode_gi`), `origin`, CPU blit/alpha, LRU-кэш,
  реальные спрайты кораблей/взрывов.
