# A9b23 — аркада: выдача наград

## Что сделано

- `deliver_reward(ScriptFunState&, ship_handle, RewardItem)`:
  деньги → `ShipInfo::money`, предметы → `AddItemObject` (goods/weapon/hull) +
  `weight/level/cost` + `inventory.push_back`; неизвестный корабль → отказ.
- `RewardItem::item_type` и генерация типов в `SimpleRewardFactory`
  (item `43..49`, weapon `50..67`).
- `srhd_game_arcade_reward` — отдельный таргет (arcade + script_fun + script).
- `reward_delivery_tests`: деньги, предмет, оружие, неизвестный корабль.
- Слайс: `arcade deliver: ok 1 money 0 items 1`.

## Спеки (параллельно)

- `docs/a9b23-map-cache-final.md` — финальный план `ArcadeMapCache`.
- `docs/a9b23-ship-anim-binding-plan.md` — клипы/состояние анимации на корабль.

## Проверка

`arcade deliver: ok 1 money 0 items 1`; Vita3K **PASS**; VPK 1 200 743 B.
Release и ASan — **68/68**.

## Отложено

- Кэш карты, привязка GAI-клипов к кораблям, реальные генераторы предметов.
