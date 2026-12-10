# D44 — созвездия и сектора

## Что сделано

По `docs/holes-constellations-design.md` (D38-B) и `docs/quest-locations-design.md`
(срез A) добавлен кластер созвездий: записи `ConstellationInfo` и шесть биндингов.
Данные host-seeded — генерации галактики у порта нет. Неизвестных функций
`58 → 53`, биндингов `244 → 250`.

| Функция | Живых вызовов |
|---|---:|
| `StarToCon` | 14 |
| `SectorVisible` | 13 |
| `GalaxySectors` | 8 |
| `ConStars` | 2 |
| `ConStar` | 1 |
| `ConNear` | (в корпусе 0, добавлен парным) |

## Модель

- `ConstellationInfo`: `id`, `handle`, `name`, `visible`, `stars` (handle),
  `adjacent` (handle), `home_distance_tier`.
- `StarInfo::constellation` (`TStar.Constellation`, handle, 0 = не назначено).
- `kConstellation` в `ScriptObjectKind` — handle в общем пространстве объектов.
- Хелперы `AddConstellation`, `AssignStarToConstellation` (двусторонняя связь,
  как `TConstellation.AddStar`), `ConstellationFor`/`FindConstellation`.
- `Name`/`ShortName` для созвездия отвечают его именем (ветка по умолчанию).

## Семантика

- `GalaxySectors([index])` — число созвездий или handle по индексу.
- `StarToCon(star)` — `TStar.Constellation` (только чтение).
- `ConStars(con)` / `ConStar(con, index)` — число звёзд / handle по индексу
  (вне диапазона — 0).
- `SectorVisible(con[, flag])` — `TConstellation.Visible`; `RestoreHiddenForm`
  геометрический и скриптово не наблюдаем, поэтому no-op.
- `ConNear(con, candidate...)` — 1, если любой кандидат входит в `adjacent`
  (проверка членства, не «ближайший»).

## Что показал прогон

- host `ctest` — 40/40 (Release и ASan).
- Корпус: `58 → 53`.
- Vita3K, блок `running constellations` (два созвездия, два члена, одна
  смежность):
  ```
  constellations: count 2 members 2 same 1 near 1
  ```

## Проверка

- `script_fun_tests`: `test_constellations` — `GalaxySectors`, `StarToCon`,
  `ConStars`/`ConStar`, `SectorVisible`, `ConNear` (прямая смежность), `Name`.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- Членство/смежность/видимость host-seeded; в реальном прогоне без генератора
  созвездий нет, поэтому `GalaxySectors` = 0 и прочие деградируют. Это
  подготовка к `docs/galaxy-generation-design.md`.
- `StarToCon`/`ConStars`/`ConNear` при nil в оригинале разыменовывают nil; порт
  отвечает `0`.
- `GetName` в оригинале — локализация по позиции в списке; порт хранит строку.
- `BuildListOfQuestPossibleLocations` (26) всё ещё отложен: нужны
  `Star.Battle` (есть), видимость (есть), `keller_target_star` и `OrderTarget`
  клингонов (см. `docs/quest-locations-design.md`, срез B).
