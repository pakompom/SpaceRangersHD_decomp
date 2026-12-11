# A9b7 — аркада: phase/exit state machine

## Что сделано

- `ArcadePhase {kBattle,kVictory,kReachedExit,kDefeat}` и
  `ExitReason {kNone,kZone,kVictoryExit,kBattleExit}`.
- `World::update_phase()` в конце `step()` с латчем (после решения не меняется):
  defeat (игрок мёртв) → reached exit (триггерная зона) → victory (нет врагов).
- Слайс: `arcade phase: 0 exit 0` (бой продолжается).

## Спеки (параллельно)

- `docs/a9b7-transition-impl-checklist.md` — поля/latch/`CameraTransition` (zoom
  +20/−5, +50/−10), `ArcadeJourney`, порядок `step`, тесты T1–T19.
- `docs/a9b7-w02-w05-checklist.md` — `ProjectileKind`/фазы W02, W05 TurnDelta,
  Disrupt (−2 HP + slow), порядок тика, тесты W2/W5.

## Тесты

`arcade_transition_tests`: battle по умолчанию, триггерная зона → ReachedExit/kZone,
нет врагов → Victory/kVictoryExit, мёртвый игрок → Defeat/kBattleExit (латч).
Release и ASan — **60/60**.

## Проверка

`arcade phase: 0 exit 0`; Vita3K **PASS**; VPK 1 185 859 B.

## Отложено

- Полный `ArcadePhase` с zoom/map travel и next-space (CameraTransition/Journey),
  W02/W05, сенсоры/манёвры, кэш карты.
