# D49 — список целей квеста (`BuildListOfQuestPossibleLocations`)

## Что сделано

По `docs/quest-locations-design.md` (срез B) перенесён
`BuildListOfQuestPossibleLocations` (26). Поля `battle`, видимость созвездий и
`Ship.OrderTarget` уже были (D44/D39); добавлен `keller_target_star` и тип
клинга. Неизвестных функций `45 → 44`, биндингов `258 → 259`.

## Модель

- `ScriptFunState::keller_target_star` (handle; `TGalaxy.KellerTargetStar`).
- `k_ship_type_kling = 0` (`stKling`).
- Хелпер `ships_in_star` — корабли, чей `star` указывает на звезду (аналог
  `TStar.Ships`).

## Семантика

`BuildListOfQuestPossibleLocations(list, star, min, max[, exclude...])`:

- список очищается (или создаётся локально, если аргумент пуст);
- по `StarDistances` от индекса 1, пока `Distance <= max`, берутся звёзды
  `ControlFaction = sfCoalition`, пустой `CustomFaction`, `Battle = 0`, не
  `KellerTargetStar`, с видимым созвездием и не равные ни одному `exclude`;
- затем выкидываются звёзды, где стоит хоть один клинг (`TypeId = stKling`);
- затем — звёзды, являющиеся `OrderTarget` клинга, сидящего в доминаторской
  звезде;
- `av[0] = count`; при нуле в массив добавляется пустая ячейка.

## Что показал прогон

- host `ctest` — 40/40 (Release и ASan).
- Корпус: `45 → 44`.
- Vita3K, блок `running quest locations`:
  ```
  quest locations: count 2 first 1
  ```

## Проверка

- `script_fun_tests`: `test_quest_locations` — обе коалиционные звезды (ближняя
  первой), исключение аргументом, выпадение при `battle`, выпадение при скрытом
  созвездии.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- Ростер берётся из `ShipInfo::star`, а не `TStar.Ships`; для высадки/гиперпрыжка
  возможны отличия.
- `TypeId` по умолчанию 0 = `stKling` в оригинале, поэтому «не типизированный»
  портовый корабль читается как клинг; тесты задают типы явно. Это известная
  двусмысленность из `docs/quest-locations-design.md`.
- Созвездия/видимость host-seeded; без генерации список обычно пуст (все звёзды
  без созвездия невидимы).
- При пустом аргументе-массиве порт делает локальный массив (счёт верен),
  но исходная переменная не получает элементы (корпус всегда передаёт
  `newarray()`).
