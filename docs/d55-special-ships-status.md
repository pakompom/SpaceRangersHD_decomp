# D55 — спец-корабли, `ExtremalTakeOff`, системные убийства, спонсор руин

## Что сделано

По `docs/remaining-functions-audit.md` (пп. 7 и 10) закрыты шесть функций.
Неизвестных функций `31 → 25`, строк регистрации биндингов `277 → 283`.

### Геттеры спец-кораблей

- `Terron` (aScriptFun.pas:12553), `Keller` (62E134), `Blazer` (62E104):
  возвращают хендл соответствующего доминаторского корабля из новых полей
  `terron_ship_id` / `keller_ship_id` / `blazer_ship_id` (`0 = nil`), как
  `Galaxy.TerronShip` и т.д.

### ExtremalTakeOff (aScriptFun.pas:628A28)

- `ScriptFunState::script_takeoff_requested` (aScript.pas `ScriptTakeoffRequested`);
  биндинг только ставит флаг — диспетчер хода (`TryDispatchScriptTakeoff`,
  aScript.pas:646B10) в порту ещё не смоделирован.

### ShipKillFactionInCurSystem (aScriptFun.pas:62EA50)

- `ShipInfo::current_system_kills[4]` (`TSystemKillCounts`: Normal, Dominator,
  Pirate, Custom); kind `-1` — Custom, `0..3` — по индексу, с третьим
  аргументом — запись. Вне диапазона и не-корабль отвечают 0.
  `RefreshCurrentStanding` в порту — no-op, запись двигает только слот.

### RuinsAllowModernization (aScriptFun.pas:62C0FC)

- `ShipInfo::modernization_sponsor` (`TRuins.ModernizationSponsor`, осмысленно
  при `is_ruins`): один аргумент — запрос, два — запись.

## Проверка

`test_special_ships_and_kills` в `script_fun_tests`: три геттера (включая
nil-id Keller/Blazer и установленный Terron), чтение/запись слотов убийств
(0/1/-1), вне диапазона и nil-корабль, флаг вылета, round-trip спонсора.
Попутно пойман висячий `ShipInfo*` после `AddShip` в самом тесте (vector
реаллоцируется). Release и ASan — **81/81**.

## Отложено

- Потребители `script_takeoff_requested` (диспетчер хода) и
  `RefreshCurrentStanding` (пересчёт текущего standings).
