# D52 — достижения-заглушки и мелкие аксессоры

## Что сделано

Оставшиеся функции почти все заблокированы. D52 берёт дешёвый набор: шесть
`GetAchievement*` (инертны — системы достижений у порта нет) и мелкие аксессоры.
Неизвестных функций `44 → 34`, строк регистрации биндингов `260 → 265`
(достижения — один цикл на шесть имён).

| Функция | Живых вызовов |
|---|---:|
| `GetAchievementHULL` | 3 |
| `GetAchievementCOALLITION` | 2 |
| `GetAchievementPIRATEWIN` | 2 |
| `GetAchievementGIRLSHIRE`/`GIRLSQUEST`/`SHU` | по 1 |
| `TalkByAI` | 4 |
| `GetShipHomePlanet`, `ShipGroup`, `ShipInCurScript` | по 1 |

## Модель и семантика

- `ScriptFunState::talk_scripted` (`TalkScripted`); `TalkByAI()` → `0/1`.
- `GetAchievement*` — `TryUnlockAchievement(name)`, без аргументов и результата;
  порт записывает вызов и ничего не делает (инертная заглушка).
- `GetShipHomePlanet(ship)` → `Ship.HomePlanet` (handle, D40).
- `ShipGroup(ship)` → индекс группы корабля (`-1` для nil): оригинал берёт его из
  пер-скриптовой привязки, порт — из `ShipInfo::group`.
- `ShipInCurScript(ship)` → `HasScriptBindings` (`ShipInfo::in_script`).

## Что показал прогон

- host `ctest` — 42/42 (Release и ASan).
- Корпус: `44 → 34`.
- Vita3K, блок `running achievements and misc`:
  ```
  misc: talk 0 home 7 group 1 inscript 1
  ```

## Проверка

- `script_fun_tests`: `test_achievements_and_misc` — `TalkByAI`, `GetShipHomePlanet`,
  `ShipGroup`, `ShipInCurScript`, запись инертного `GetAchievementHULL`.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- Достижения не выдаются (нет `AchievementStats`).
- `ShipGroup`/`ShipInCurScript` читают поля корабля, а не пер-скриптовую карту
  привязок (`GetScriptShipBindingForContext`), которой у порта нет.
- `talk_scripted`/`MotionState`-подобные флаги — без вычислителя, 0 в реальном
  прогоне без будущего движка разговоров.
