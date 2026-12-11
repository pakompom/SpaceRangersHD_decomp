# A9b6 — аркада: offscreen-маркеры

## Что сделано

- `arcade::offscreen_anchor` — для точки за камерой считает направление к ней и
  якорь на краю экрана с полем 30 px; на экране возвращает false.
- Слайс рисует красные offscreen-маркеры не-игрокам, скрытым за горизонтом;
  лог `arcade offscreen: 3`.
- `arcade_camera_tests`: экранная точка без якоря, точка за камерой даёт якорь в
  границах.

## Спеки (параллельно)

- `docs/a9b6-w02-w05-impl.md` — W02 фазы (arm/seek/expire, владелец в Phase 0),
  W05 TurnDelta/Disrupt, поля/порядок тика.
- `docs/a9b6-transition-state-machine-impl.md` — `ArcadePhase`, `ExitEvent`,
  приоритеты, zoom `D`, next-map, `ArcadeJourney`.

## Замечание

`bearing_to` на экваторе вырождается (антиподальные/экваториальные пары дают 0);
offscreen-якорь остаётся валидным (точка в границах), но точное направление на
таких парах — известное упрощение.

## Проверка

`arcade offscreen: 3`; Vita3K **PASS**; VPK 1 184 941 B. Release и ASan —
**60/60**.

## Отложено

- Кэш базовой карты (dirty), W02/W05, полный transition state machine,
  сенсоры/манёвры.
