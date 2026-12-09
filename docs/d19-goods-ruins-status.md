# Пакет D, шаг 19: товары, руины и цель корабля

Дата: 2026-12-09. Продолжение `docs/d18-script-states-status.md`.

## D19 — что сделано

Файлы: `port/cpp/include/srhd/game/script_fun/script_fun.hpp`,
`port/cpp/src/game/script_fun/script_fun.cpp`,
`port/cpp/tests/game/script_fun/script_fun_tests.cpp`.

Оставшиеся после D18 девять заглушек получили настоящую семантику:

| Биндинг | Источник данных в state |
|---|---|
| `GoodsCount(goods[, ship])` | `ShipInfo::cargo_goods` (8 слотов, зеркало `models::CargoGoodsEntry`) |
| `PlanetSetGoods(...)` | `PlanetInfo::goods` / `ScriptFunState::goods_market` |
| `GoodsRuinsForBuy(...)` | `ShipInfo::shop_goods` (`TRuins.ShopGoods`) |
| `DecayGoods(...)` / `UpsurgeGoods(...)` | `PlanetGoodsSlot::scarcity_ticks`/`surplus_ticks` + `price_state` |
| `BuildRuins(...)` / `StarRuins(...)` | `ShipInfo::is_ruins`, `ruins_proxy`, `ruins_saved_docked_to` |
| `GetShipRuins(...)` | тот же ruins-контекст корабля |
| `NoTargetToShip(...)` | `ShipInfo::targeting_restriction` |

Новые типы/поля: `PlanetGoodsSlot`, `CargoGoodsSlot`, `GoodsMarketRow`,
`PlanetInfo`, `k_goods_slot_count = 8`, `ScriptFunState::goods_market`,
`goods_names`, поля планет и корабельных руин. Именованный список трюма
(`ShipInfo::cargo`) сохранён и теперь согласован с индексными слотами
`cargo_goods` — `ItemExist` по-прежнему работает по имени.

Тесты: на каждый биндинг happy path + ошибка (nil-корабль, argc, границы
слотов); integration-тесты `test_ms_begin_turn_goods_and_ruins` и
`test_ms_begin_states_no_target` исполняют реальные коды `MS_Begin`, которые
вызывают эти биндинги, и проверяют эффект в state.

## Проверка

- Host: `-Wall -Wextra -Wpedantic` — 0 warnings, `ctest` **37/37**.
- Vita3K: `verify_vita_run.py --data-root .local/vita-test` → `PASS`
  (60 кадров, frame p50/p95 16 664/16 733 мкс, heap peak 143 960 B).
  Строки лога слайса не изменились: `mission script: … calls 3`,
  `mission states: states 15 executed 13 tips 0 calls 1`.
- VPK: `e247c2bc2ced99d92d3504319287111c653ab1591ffd1f825b2a1826fe862dd1`
  (820 061 B); ZIP:
  `231f7cedce4547fc7376a667b9f9b4faaa79a847787b5fa2397819bdca7beae5`;
  `sha256sum -c` чистый.

## Ограничения

- Таблицы товаров/цен — синтетические (`goods_market`/`goods_names` задаются
  тестом и слайсом), а не из `DATA/Scripts/Goods/*`: в оригинале это отдельные
  `.scr`-контейнеры с ценами по расам/экономике.
- Руины — плоский флаг + proxy-значения, без полноценного `TRuins`
  (список товаров, цена восстановления, связь со звездой).
- `Dialog` и `Name`/`ShortName`/`IdToShip` всё ещё не привязаны; коды
  сообщений `MS_Begin` MSG[0..8] не исполняются.
- Классы и `#include`-библиотеки оригинала вне D19.