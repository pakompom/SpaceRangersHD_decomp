# A9a — аркада: игровой цикл

## Что сделано

- `World::spawn_demo(zones, seed)` — игрок из зоны `Kind=1` (иначе первая/центр),
  3 ИИ из `Kind=0` (детерминированный xorshift), W03-оружие у всех, команды 0/1.
- `World::update_ai()` — ближайший живой враг, `bearing_to`, поворот ±100, тяга
  `remap(|delta|,0,45,2.5,0.5)` (или 0.5), выстрел при `|delta|<5`.
- `ObjectiveKind`/`World::objective()` — `kVictory` без живых врагов, `kDefeat`
  при мёртвом игроке; `hostiles_alive`; смерть от урона ставит `alive=false`.
- `step`: `++tick → update_ai → update_state → advance → projectiles → hits`.
- Слайс: `spawn_demo`, 100 тиков → `arcade loop: ships 4 hostiles 3 objective 0
  hp 200`.

## Спеки (параллельно)

- `docs/a9b-arcade-extensions-plan.md` — камера/навигация/манёвры/полное оружие/
  урон/стены/награды, подфазы A9b1..A9b7.
- `docs/a9-arcade-hud-markers-design.md` — маркеры/health bars/offscreen/
  цель-кольца, HUD, проекция.

## Тесты

`arcade_ai_tests`: спавн 4 (игрок+3 ИИ), ИИ поворачивает, victory/defeat,
детерминизм по seed. Release и ASan — **57/57**.

## Слайс и проверка

`arcade loop: ships 4 hostiles 3 objective 0 hp 200`; Vita3K **PASS**; VPK
1 177 779 B.

## Отложено (A9b)

- Маркеры/HUD/камера-фоллоу в рендере, навигация/манёвры, полное оружие,
  `repel_overlaps`, переходы/награды/ассеты.
