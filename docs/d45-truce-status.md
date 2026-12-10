# D45 — перемирие (`TruceBetweenShips`)

## Что сделано

По `docs/combat-stats-design.md` (срез truce) перенесено сокращённое, но верное
ядро `TruceBetweenShips` (32). Неизвестных функций `53 → 52`, биндингов
`250 → 251`.

## Модель

`ShipInfo::truce_ship` (handle, 0 = nil; `TShip.TruceShip`). Хелпер
`truce_with_ship(state, self, other)` портирует моделируемую часть
`TShip.TruceWithShip`:

- сброс `pending_player_follow_target`, если он — один из двух;
- взаимный сброс `EnemyShip` (`self.enemy_ship == other` и наоборот);
- `self.truce_ship = other`; и обратно `other.truce_ship = self` **только если
  `other` — игрок** (в оригинале `TruceShip` не взаимный, обратный лишь игроку).

`TruceBetweenShips(ship1, ship2)` гасит пару и, как оригинал, партнёрские пары,
которые враждуют: `(Partner1,Partner2)`, `(Partner1,Ship2)`, `(Ship1,Partner2)`,
затем `(Ship1,Ship2)` — только для враждебных сочетаний.

## Что показал прогон

- host `ctest` — 40/40 (Release и ASan).
- Корпус: `53 → 52`.
- Vita3K, блок `running truce`:
  ```
  truce: first 0 second 0 link 1
  ```

## Проверка

- `script_fun_tests`: `test_truce` — пара снимает взаимную вражду
  (`enemy_ship = 0`), `truce_ship` ставится вызывающему (не игроку — без
  обратного), для игрока — обратный `truce_ship`, `pending` очищается,
  враждебная партнёрская пара мирится.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- Не моделируются: цели оружия/ракет/интерсепторов, отмена заказов
  `soFollowShip`+`NextDay`, рекурсия по `CurrentStar.Ships` для
  `TTranclucator`, боевые статусы, `RaidPressure`, bump отношений рейнджеров
  (нужен канонический `Galaxy.Rangers.IndexOf`, которого у порта нет).
- При nil `ship1`/`ship2` оригинал разыменовывает nil; порт молча выходит.
- `pending_player_follow_target` (D40) очищается — это наблюдаемая часть
  `AutoBattle`/`Truce`.
