# A9b9 — аркада: манёвры ИИ

## Что сделано

- `ArcadeManeuver {kApproach,kCloseEvasion,kFlank,kReverseTurn,kFollowReverse}`;
  `Ship.maneuver/maneuver_until`.
- Выбор: health<30% → reverse; distance<250 → close; |Δ|>60 → flank; иначе
  approach; удержание 100 тиков. Управление: approach `remap(|Δ|,2.5..0.5)`,
  close/reverse `thrust=-1.8`, flank `Δ±65`, follow-reverse `0.5`.
- Слайс: `arcade ai: maneuver 2` (flank у первого ИИ после 100 тиков).

## Спеки (параллельно)

- `docs/a9b9-map-cache-impl-checklist.md` — dirty-camera base map, `Renderer::update`
  in-place/double-buffer, интеграция в кадровый цикл.
- `docs/a9b9-zoom-maptravel-checklist.md` — `kZoomOut/kMapTravel/kZoomIn`,
  `CameraTransition`, `ArcadeJourney`.

## Тесты

`arcade_ai_tests`: close/flank/approach/reverse выбираются по дистанции, углу и
здоровью; латч удержания. Release и ASan — **60/60**.

## Проверка

`arcade ai: maneuver 2`; Vita3K **PASS**; VPK 1 184 938 B.

## Отложено

- Сенсоры/обход, полный zoom/map-travel, кэш карты, ассеты/награды.
