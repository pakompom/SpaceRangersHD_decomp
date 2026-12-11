# A9b30 — аркада: ship-ассеты

## Что сделано

- `ShipAssetRole`/`ShipAssetKey`/`select_ship_asset`: player front/back →
  `arcade.pkg W01_F/W01_S`, enemy/ruins → `ships.pkg FighterSwarm.gai`,
  dead → `EXPL0_F`, hit → `HIT00_F`; флаг `compose`.
- `ship_assets_tests`: маппинг ролей и детерминизм.
- Слайс: выбор ассета и реальный `W01_F.GAI` кадр 0 через GAI-кэш,
  `arcade ship sprite: 18 x 16` (блит на MAP-кадр).

## Спеки (параллельно)

- `docs/a9b30-compose-base-impl.md` — compose с base `.gi`.
- `docs/a9b30-polygon-outline-plan.md` — обводка/порядок полигонов.

## Проверка

`arcade ship sprite: 18 x 16`; Vita3K **PASS**; VPK 1 205 772 B.
Release и ASan — **72/72**.

## Отложено

- HSAI (`HS*.hai`) декодер, `2Ship*/2Gaal` compose с base, обводка полигонов.
