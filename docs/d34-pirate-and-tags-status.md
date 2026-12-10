# D34 — пиратский статус и текстовые теги

## Что сделано

Разбор отложенных показал, что часть «неизвестных» не требует новой модели:
у корабля уже есть `pirate_rank` (D21), а `DeleteTags` — чистая строковая
функция. D34 берёт этот дешёвый набор. Неизвестных функций `101 → 97`, биндингов
`193 → 197`.

| Функция | Живых вызовов |
|---|---:|
| `RaisePirateRank` | 45 |
| `DeleteTags` | 28 |
| `ShipInPirateClan` | 22 |
| `ShipInFear` | 17 |

## Биндинги

- `RaisePirateRank(ship[, rank])` — пишет `TNormalShip.PirateRank` явно или
  поднимает на единицу до семи (потолок только у автоинкремента, явная запись
  не клампится, как в оригинале). `GetPlayer.AchievementStats.CheckBaronAchievement`
  не перенесён — достижений в порту нет (no-op).
- `ShipInPirateClan(ship)` — для игрока `TPlayer.PirateClanReal` (номер клана),
  иначе `1/0` по `OwnerId = oiPirate`.
- `ShipInFear(ship)` — `TNormalShip.InFear`, `0` для nil-корабля.
- `DeleteTags(text)` — `RemoveTextTagsW`.

## Модель

- `ShipInfo` получил `in_fear` (`TNormalShip.InFear`).
- `ScriptFunState` получил `pirate_clan_real` (`TPlayer.PirateClanReal`);
  по умолчанию 0, потому что ни один перенесённый биндинг его пока не пишет —
  так же, как `coalition_owned` до появления читателя.
- `core::remove_text_tags` (`core/text.{hpp,cpp}`) портирует
  `RemoveTextTagsW`/`GetTextTagLengthW` (`EC_Str.pas:824,858`): полный `<...>`
  токен отбрасывается, ведущий `<<` съедает один `<` и скан продолжается со
  второго, незакрытый тег сохраняется. Работает по байтам; все `<`/`>` —
  ASCII, поэтому UTF-8-длина совпадает с UTF-16-длиной для этих тегов.

## Что показал прогон

- host `ctest` — 38/38 (Release и ASan).
- Корпус: `101 → 97`.
- Vita3K, блок `running pirate status and tags`:
  ```
  pirate status: rank 2 clan 1 fear 0 tags acd
  ```
  (`RaisePirateRank` дважды довёл ранг до 2, пиратский корабль ответил `1`,
  `InFear` — `0`, `DeleteTags` снял `<b>` и `<color=1,2,3>` с `a<b>c<color=1,2,3>d`.)

## Проверка

- `script_fun_tests`: `test_pirate_status_and_tags` — автоинкремент и явная
  запись `PirateRank`, потолок 7, `ShipInPirateClan` (игрок/чужой пират),
  `ShipInFear`, `DeleteTags` (`x<color=1,2,3>y</color>z → xyz`).
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- `pirate_clan_real` никем не пишется, поэтому `ShipInPirateClan(player)` пока
  всегда 0; биндинг, который его выставит (`ShipJoinsClan`), не перенесён.
- `CheckBaronAchievement` не вызывается (нет модели достижений).
- `EndGame` (19), `GalaxyMoney` (15), `ShipInPrison` (11), `ShipRank` (9),
  `ShipStatus` (9) не вошли: им нужны экраны/экономика/карьера/квесты —
  отдельные модели.
