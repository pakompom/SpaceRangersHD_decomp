# A9b17 — аркада: origin GAI-кадра

## Что сделано

- `GaiFrameImage { image, origin_x, origin_y, present }`; `decode_gai_frame`
  читает bounds кадра из GI-заголовка (`+0x08..0x14`), пустой кадр →
  `present=false`, иначе `origin = frame.bounds − gai.bounds`.
- Старая перегрузка с `slice::Image` оставлена обёрткой.
- Слайс: `arcade gai origin: 63,73` для `EXPL0_F` кадр 1 (совпадает с разбором).

## Спеки (параллельно)

- `docs/a9b17-reward-factory-plan.md` — `RewardItem`/`RewardFactory`, формулы,
  мост в script_fun.
- `docs/a9b17-map-cache-renderer-plan.md` — `Renderer::update`, dirty-camera
  `ArcadeMapCache`, барьер back-buffer.

## Проверка

`arcade gai origin: 63,73`; Vita3K **PASS**; VPK 1 194 046 B. Release и ASan —
**63/63**.

## Отложено

- LRU-кэш кадров, реальные награды, zoom/map-travel state machine, кэш карты.
