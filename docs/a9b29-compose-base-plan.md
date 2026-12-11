# A9b29 — compose: base `.gi`, origin, reset, слайс

Статус: только план (read-only). `port/cpp`, `source/`, тесты и другие
документы не менялись; создан только этот файл; коммитов нет. Основание:
`docs/a9b28-compose-status.md`, `docs/a9b27-compose-impl-plan.md`,
`docs/a9b27-ship-asset-decode-plan.md`, `gai_compose.*`, `gai_decode.cpp`,
`source/graphics/GI_GAI.pas`, `source/screens/fMainForm.pas`, `fLoad.pas`.

Цель A9b29: реальная композиция `2Ship*`/`2Gaal*` с base `.gi`, корректный
reset и проверка в слайсе. Полный рендер кораблей в `world`, HSAI и
`read_range`/стриминг остаются вне среза.

## 1. Base: выбор и origin

- Источник base — `.gi` в `mainmenu.pkg`; default-тир пакет не открывает.
- Пары из оригинала (`fMainForm.pas:267-274`, `fLoad.pas:73-91`):
  `2ShipA1..3.gai` → `2Ship1..3.gi`, `AnimGaalShipNN A.gai` →
  `AnimGaalShipNN.gi`. Старые имена `2ShipN.gai`/`2GaalShip.gai` считать
  валидными только при наличии записи в пакете.
- Правило выбора без угадывания: для `<stem>.gai` проверить через
  `PackageReader::find_entry` сначала `<stem без хвостового 'A'>.gi`, затем
  `<stem>.gi`; иначе base отсутствует, compose идёт без него.
- `base_key = "<pkg>:<path>"` + размер/bounds, чтобы перезагрузка того же
  пути не оставила старый canvas.
- Новый `decode_gi_base(gi, gai, out)`: bounds из GI `0x08..0x14`;
  `origin = (gi.left - gai.left, gi.top - gai.top)`; `out.image =
  decode_gi(gi)`, `present=false` при пустых/невалидных bounds. Ожидается
  format 0 (`2GaalShip.gi` подтверждён), но декод не ограничивать форматом.
- Канонический случай: `gi.bounds == gai.bounds` → origin `(0,0)`. Если base
  не покрывает GAI canvas — лог `base bounds` и fallback без композита.

## 2. Compose reset

- Расширить `GaiComposeState`: `file`, `asset_key`, `base_key`, `base`,
  `clip` (или `clip_generation`), `decode_errors`; вход получает optional
  `base`/`base_key`. Старую сигнатуру оставить обёрткой (`base=null`).
- Reset при смене `file`/`asset_key`/`base_key`/`base`/`clip`/`sequence`,
  несовпадении размера canvas, `last_position < 0` или `pos < last_position`
  (назад/loop wrap). Reset: canvas `W×H` из `gai.bounds`, `pixels.fill(0)`
  (alpha 0), base alpha-over ровно один раз в его origin, `any_frame =
  base.present`, `last_position = -1`.
- Base не входит в delta-цикл: дельты рисуются `last_position+1..pos`; при
  том же `pos` — no-op. Forward и полная пересборка `0..pos` дают побайтово
  одинаковый canvas.
- `blit_over` не должен ставить `dst.a = 255` (как текущий `blit_straight`):
  сохранять alpha canvas, чтобы полупрозрачные патчи не накапливались
  повторно.
- Кадр 0 отсутствует: `pos=0` с base → `kReady`, `canvas == base`, source 0
  не декодировать; без base → `kEmpty`. Absent (`source<0`,
  `data_offset==0||data_size==0`) пропускать; ошибка декода →
  `decode_errors++`, canvas не рушить.

## 3. Слайс

- Default-поведение не меняется; `mainmenu.pkg` — только opt-in
  (`SRHD_ARCADE_COMPOSE=1`, host/Vita smoke).
- В блоке GAI (`srhd_vita_slice.cpp:2827`) после `parse_gai`: если
  `gai_requires_compose`, выбрать base по §1, декодировать, собрать
  `GaiAnimClip` из sequence 0, вызвать compose для `pos=1` и последней
  позиции; опционально `last → 1 → last` для проверки reset.
- Результат блитнуть в `screen_bases[2]` (smoke) или только проверить и
  залогировать; `GaiFrameCache` — с полным ключом `<pkg>:<path>`.
- Ошибка/нет base/нет записи → текущий fallback, без исключений наружу.

## 4. Логи

- Один раз на ассет: `arcade compose: asset <key> base <key> flags 1`.
- Один раз на base: `arcade compose: base <key> format <n> bounds <l,t,r,b>
  origin <x>,<y>`.
- На reset: `arcade compose: reset reason <file|asset|base|clip|seq|backward|size>`.
- На позицию: `arcade compose: pos <n> status <ready|empty|error> canvas
  <w>x<h> errors <n>`; для смены позиции, не каждый тик.
- `arcade compose: fallback <missing|parse|decode|bounds>`; cache stats — раз
  в ~60 тиков. Для smoke: `arcade compose: verify <asset> hash <hex>`.

## 5. Тесты

- Синтетика в `arcade_gai_compose_tests`: base-only + frame 0 absent
  (`pos=0` → `canvas==base`, loader не зван); ненулевой origin base; reset по
  `base_key`/`file`/`asset`/`clip`/backward; same pos — no-op; forward ==
  полная пересборка; alpha canvas не форсируется в 255; absent в середине;
  битый base/патч; `Flags=1`.
- Host-smoke (skip без `SRHD_GOG_ROOT`): реальные имена пар, `Flags=1`,
  frame 0 absent, base format 0 и bounds, `2Ship*`/`2Gaal*` — `pos=1` и
  последняя позиция `kReady`, hash forward == rebuild.
- Прогон:
  ```sh
  cmake -S port/cpp -B /tmp/srhd-a9b29 && cmake --build /tmp/srhd-a9b29
  ctest --test-dir /tmp/srhd-a9b29 \
        -R 'arcade_gai|arcade_anim' --output-on-failure
  ```
  Затем ASan/UBSan той же командой и Vita3K smoke.

## 6. Открытые вопросы

1. Фактические имена: docs говорят `2ShipN.gai`/`2GaalShip.gai`, оригинал —
   `2ShipAN` + `2ShipN.gi`/`AnimGaalShipNN A` + `...gi`; что реально в
   `mainmenu.pkg` и совпадают ли bounds base/GAI?
2. Если base больше GAI canvas: использовать canvas по base bounds (как
   оригинал) или оставить GAI canvas и клипать по origin?
3. `gai_requires_compose`: оставить `flags & 1` или перейти на `flags != 0`
   как `HasPlaybackFlags`?
4. Нужен ли в A9b29 только smoke по позициям или уже подключение к
   `world`-кораблям (при 59 МБ на ассет без стриминга)?
5. Base не format 0: поддержать через `decode_gi` или считать
   неподдерживаемым и уходить в fallback?
