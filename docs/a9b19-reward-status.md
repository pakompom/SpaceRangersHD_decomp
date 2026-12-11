# A9b19 — аркада: reward factory

## Что сделано

- `RewardItem`/`RewardItemClass`/`RewardInput`, `RewardFactory` и
  `SimpleRewardFactory`: бросок по опасности, выбор класса (money/item/weapon),
  размер/уровень в пределах профиля, цена `size*level*250`.
- `reward_tests`: детерминизм, границы, согласованность kind↔class, редкий дроп
  при низкой опасности.
- Слайс: `arcade reward: class 1 size 4 level 2 cost 2000`.

## Спеки (параллельно)

- `docs/a9b19-gai-lru-plan.md` — `GaiFrameCache` (LRU + bytes, loader для тестов).
- `docs/a9b19-map-cache-impl.md` — `Renderer::update`, `ArcadeMapCache`.

## Проверка

`arcade reward: class 1 size 4 level 2 cost 2000`; Vita3K **PASS**; VPK 1 194 940 B.
Release и ASan — **65/65**.

## Отложено

- Реальные генераторы предметов/оружия из скриптов, выдача в инвентарь/деньги,
  GAI LRU-кэш, кэш карты, респавн нового боя.
