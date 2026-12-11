# A9b5 — аркада: переходы и награды

## Что сделано

- `ObjectiveKind::kReachedExit`; `World::player_in_trigger_zone()` (зоны `Kind=2..4`,
  `distance <= radius + zone_radius`), приоритет: defeat → reached exit → victory.
- `World::kill_ship(index)` — единая точка смерти (health=0/alive=false/velocity=0);
  используется снарядами и уроном зон; мёртвые не двигаются (`advance` skip).
- `World::reward_tier(seed)` — детерминированный (1..3) на изолированном xorshift,
  не трогает боевой RNG.
- `spawn_demo` сохраняет зоны в `World`, чтобы триггеры/гравитация работали.
- Слайс: `arcade exit: objective 0 reward 1`.

## Спеки (параллельно)

- `docs/a9b4b-sensors-maneuvers-impl.md` — 8 сенсоров (4 тика), пороги
  Outer/Middle/Inner, обход, пять манёвров, `ai_think` после `advance`.
- `docs/a9b6-map-cache-offscreen-impl.md` — кэш базовой карты (dirty camera,
  2 МБ), offscreen-маркеры, `Renderer::update` риск.

## Тесты

`arcade_transition_tests`: `kill_ship`/defeat, триггерная зона → `kReachedExit`,
детерминизм reward 1..3. Release и ASan — **60/60**.

## Проверка

`arcade exit: objective 0 reward 1`; Vita3K **PASS**; VPK 1 184 580 B.

## Отложено

- Полный state machine переходов/боевого выхода и реальные награды/предметы;
  сенсоры/манёвры (A9b4b), кэш карты/offscreen (A9b6), W02/W05.
