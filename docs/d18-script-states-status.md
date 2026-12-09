# Пакет D, шаг 18: состояния `.scr` и биндинги состояния корабля

Дата: 2026-12-09. Продолжение `docs/d17-script-fun-status.md`.

## D18 — что сделано

Файлы: `port/cpp/include/srhd/game/script_fun/script_fun.hpp`,
`port/cpp/src/game/script_fun/script_fun.cpp`,
`port/cpp/tests/game/script_fun/script_fun_tests.cpp`,
`port/cpp/tools/srhd_vita_slice.cpp`, `port/cpp/tools/verify_vita_run.py`.

### Шесть заглушек D17 получили настоящую семантику

Новые поля `ShipInfo` (дефолты = «нужное» состояние, старые тесты не меняются):
`type_name`, `cargo`, `fuel`/`fuel_capacity`, `hull_points`/`hull_weight`,
`landing_target`/`landing_absolute`.

| Биндинг | Семантика |
|---|---|
| `ShipType(ship[, key])` | override-имя типа корабля; nil-корабль лоялен (`""`), set-ветка снимает override при совпадении (адаптация `SF_ShipType`) |
| `ItemExist(name)` | поиск предмета в трюме player-корабля (таблицы `TScriptItem` нет) |
| `ShipFuelLow(ship)` | `fuel < fuel_capacity`; дефолт 0/0 = полный бак → 0 |
| `HullDamage(ship)` | `100 - Round(points*100/weight)`, banker's rounding как Delphi `Round`; `weight <= 0` → 0 |
| `OrderLanding(ship, target[, absolute])` | приказ посадки; nil — no-op, как `if Ship <> nil` в Pascal |
| `OrderNone(ship)` | снимает приказ посадки |

Осталось заглушками 9 биндингов (руины/товары/цель): `GoodsCount`,
`PlanetSetGoods`, `BuildRuins`, `StarRuins`, `GetShipRuins`, `GoodsRuinsForBuy`,
`DecayGoods`, `UpsurgeGoods`, `NoTargetToShip` — они по-прежнему пишут имя в
`state.calls`, поэтому строка `mission script: … calls 3` не изменилась.

### Коды состояний `.scr` исполняются

- Тест `test_ms_begin_states`: все 15 состояний `MS_Begin`
  (`states[].entry_code` + `state_code`) в двух прогонах —
  `EndState=0` → `current_state == 9`, `NoTargetToShip == 1`, игрок в космосе;
  `EndState=1` → `current_state == 3`, `NoTargetToShip == 2`, срабатывает
  `ShipOut`. `MS_PB.StateNew` исполняется в `test_ms_pb`.
- Тест `test_ship_state_builtins` (+`_errors`): все шесть новых биндингов,
  включая rounding 12.5 → 12 и nil-ветки.
- Слайс: после turn-кода исполняет коды состояний `MS_Begin` и печатает
  `mission states: states 15 executed 13 tips 0 calls 1` (2 состояния —
  `stNone` и `AsteroidWait` — пустые).
- `verify_vita_run.py`: последовательность логов дополнена строками
  `script variable declared: EndState`/`CurShip` и новой сводкой.

## Проверка

- Host: `-Wall -Wextra -Wpedantic` — 0 warnings, `ctest` **37/37** (ASan/UBSan).
- Vita3K: `verify_vita_run.py --data-root .local/vita-test` → `PASS`
  (60 кадров, frame p50/p95 16 670/16 756 мкс, heap peak 143 960 B).
- VPK: `86291db1007038856a98e4bbd58f1484ac185548838aa452c0ffffc2e25158f9`
  (815 406 B); ZIP:
  `7d4ded0086916ab47216ab059325bd0b01ee79448ebe55371cf335f2806030fa`;
  `sha256sum -c` чистый.

## Ограничения

- `Dialog` не привязан: ветки кодов обходятся флагами `talk`/`partner = 1`.
- `EndState`/`CurShip` — переменные соседних `.scr`, объявляются пустыми.
- Трюм и тип корабля кампанией пока не заполняются; приказ посадки ничего
  не потребляет (нет маршрутов/планетарных очередей).
- 9 заглушек руин/товаров ждут таблицу товаров и ruin-состояний.