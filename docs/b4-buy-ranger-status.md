# B4 — BuyRanger

## Что сделано

Последний срез экономики (`docs/economy-buy-implementation-plan.md`), скелетно.
`BuyRanger` создаёт рейнджера с карьерой/навыками по бюджету `ranger_budget`;
имя/экипировка/ростер отложены. Слайс упражняет `BuyRanger`, VPK/verify
обновлены. `BuyRanger` убрал ещё одно имя из missing: **28**.

## Поведение

`BuyRanger(planet[, money_percent])` (`aScriptFun.pas:7890`,
`aRanger.pas:246-416`):
- `nil`-планета → 0;
- `++planet->home_ranger_count` и `++state.ranger_count` до бюджета;
- бюджет `economy::ranger_budget` (`current_turn<300` — без броска, иначе один
  `NextRandomUnitFloat`), `MoneyPercent`;
- `stRanger`, owner/раса = раса планеты, деньги/`home_planet`/`planet`/`star`;
- карьера: `NextRandomIntRange(0,100)` → `0..39 trader`, `40..49 pirate`,
  `50..100 warrior`, ровно один `career_status[i]=1`;
- навыки: для каждого из шести `NextRandomUnitFloat<0.5` инкрементирует
  `base_skills[i]` (1..);
- детерминизм по `planet->random_state`.

Расхождения: нет `Aggression` (`Seed`), уникального имени, экипировки,
`RefreshDerivedStats`, отношений/квестов/`place_in_rating` — документировано.

## Слайс и проверка

Блок `running buy ranger`: планета (owner human, race 2, seed 333),
`BuyRanger(planet)`; лог `buy ranger: type 1 careers 1`. `verify_vita_run.py`
пинует строку. Vita3K: **PASS**, 60 кадров, frame p50/p95 16 664/16 869 мкс,
`heap_peak` 6 953 392 B; VPK 1 094 218 B.

## Тесты

`test_buy_ranger` (host): тип/бюджет (turn<300 и >=300 с броском), `home_planet`/
`planet`, счётчики, ровно одна карьера, детерминизм карьеры/навыков по seed.
Release и ASan — **45/45**.

## Экономика закрыта

B1–B4 выполнены: экономические поля/бюджеты, `ShipRefit`, `BuyPirate/
BuyTransport/BuyWarrior`, `BuyRanger`. Реальная экипировка, серии корпусов/
цены/слоты, `RefreshDerivedStats`, ростер рейнджеров и `BuyBigWarrior`/флагман
остаются задачей загрузчиков `Main.dat` и модели магазина.
