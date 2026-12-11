# A9b25 — GAI compose-пайплайн (`Flags=1`: 2Ship/2Gaal) — план

Статус: только план. `port/cpp`, `source/`, тесты и другие документы не
менялись; создан только этот файл; коммитов нет. Основание:
`docs/a9b24-ship-assets-plan.md`, `docs/a9b16-gai-origin-compose-plan.md`,
`docs/gi-format-analysis.md`, `gai.hpp`/`gai_decode.cpp`/`gai_cache.hpp`,
`compose.hpp`, реальные `GI_GAI.pas`, `EC_CacheGAI.pas`, `GR_gi.pas`.

Цель: описать CPU-compose для `Flags != 0` (2Ship1..3, 2GaalShip), где кадры —
не самостоятельные картинки, а слои/дельты поверх общего canvas.

## 0. Что подтверждено

- `Flags != 0` — playback/compose, `Flags == 0` — независимые кадры
  (`docs/a9b12-gai-loader-impl.md:39`; `GI_GAI.pas:1001` против `:1081`).
- `2Ship1` 700×700, 201 кадр, кадр 0 отсутствует; `2GaalShip` 662×643,
  200 кадров; оба `Flags=1` (`docs/a9b24-ship-assets-plan.md:15-18`).
- Оригинал держит один `CachedPlaybackGraphBuf` на аниматор, accumulating
  forward и сбрасывая его при seek назад (`GI_GAI.pas:43`, `:1079-1165`).
- Опциональная база — `FirstFrameImageCache` (`GI_GAI.pas:22`,
  `:164-186`): при старте/перемотке она копируется в canvas, затем кадры
  рисуются поверх (`:1091-1103`).
- Кадр кладётся по `origin = frame.bounds.TopLeft - gai.bounds.TopLeft`
  (`GI_GAI.pas:1103`, `:1161`); этот origin уже есть в `GaiFrameImage`
  (`gai.hpp:42-47`).

## 1. Compose-слой: алгоритм

Один canvas BGRA `W×H = (gai.right-left)×(gai.bottom-top)` и состояние
позиции на каждый playback-инстанс:

```
ComposeState {
  canvas      // BGRA, W*H*4
  last_pos    // последний скомпонованный индекс sequence, -1 = нет
  seq_index, asset_key, base_key
}

compose(pos):
  if asset/seq/base сменились or last_pos < 0 or pos < last_pos:
      canvas = transparent
      if base: blit(canvas, base, base_origin - gai.bounds, 1.0, 255)
      first = 0
  else:
      first = last_pos + 1
  for i in first..pos:
      src = sequence[i].source_frame
      if file.frames[src].data_offset == 0: continue   // кадр отсутствует
      fr = decode_gai_frame(src)
      if fr.present: blit(canvas, fr.image, fr.origin_x, fr.origin_y, 1.0, alpha)
  last_pos = pos
  return canvas
```

- Это alpha-over, не замена: кадр может быть как partial (маленькие
  `frame.bounds`), так и full-canvas с прозрачными областями.
- Forward seek — дорисовка только новых индексов; backward/loop wrap — reset
  и полная пересборка `0..pos` (как `FrameIndex > SequenceFrame → 0`,
  `GI_GAI.pas:1091-1092`).
- Если `pos` не изменился — canvas не пересобирать и текстуру не
  перезаливать.
- База: декодированный `*.gi` с тем же basename (аналог
  `FirstFrameImageCache`), позиционируется по своим bounds относительно
  `gai.bounds`; если bounds совпадают — offset `(0,0)`.
- `Flags == 0` не трогаем: там остаётся текущий путь одиночного кадра
  (`decode_gai_frame` + origin).
- Dirty rect/clip: оригинал использует `Frame.GetClipRect` для
  `QueueUpdateRect` (`GI_GAI.pas:858-885`). Для порта это опция, не
  обязательное условие корректности: полный blit canvas проще.

## 2. Кадр 0 отсутствует

- В каталоге `frames[0].data_offset == 0`; `parse_gai` это принимает, а
  `decode_gai_frame` для такого индекса возвращает `false`
  (`gai_decode.cpp:29-36`). Для compose это **не ошибка**, а «слой пуст».
- Отсутствие определять по каталогу (`data_offset == 0`), а не по
  `false` от decode, чтобы отличать absent от битого кадра.
- Reset на позицию 0: canvas очищается и один раз засевается base; кадр 0
  не рисуется. Если base нет — позиция 0 даёт прозрачный/пустой canvas →
  `present=false` и fallback (`W01_F`/`W01_S`/маркер).
- Sequence 0 ссылается на 0..200 (`a9b12:55`); это не значит, что слой 0
  существует. Остальные absent-кадры в середине просто пропускаются,
  накопленный canvas сохраняется.
- Если первые видимые кадры дают неполную картинку без base, ассет считать
  непригодным до подтверждения base-мэппинга.

## 3. Интеграция декода

- Новый слой `gai_compose` (`include/.../gai_compose.hpp`,
  `src/.../gai_compose.cpp`): `GaiComposeState`, `compose_gai_frame(...)`.
- Внутри — `decode_gai_frame`/`blit_sprite`; `blit_sprite` уже есть
  (`compose.hpp:22`, `compose.cpp:76-117`). Если нужен доступ из
  `srhd_game_arcade`, вынести общий render-таргет или продублировать
  минимальный blit.
- Добавить `bool gai_requires_compose(const GaiFile&) { return f.flags != 0; }`
  и guard: для `Flags=1` одиночный кадр не отдавать как финальный рендер.
- Для больших ассетов нужен декод уже прочитанного диапазона, а не всего
  blob: добавить `decode_gai_frame(const std::uint8_t* frame_bytes,
  std::size_t, const GaiFile&, int, GaiFrameImage&)`; текущая vector-версия
  остаётся обёрткой. Origin считается так же (нужны только `file.left/top`).
- Ошибки кадра: `false` от decode = битый патч → skip + один лог, canvas не
  рушить; если после сборки canvas пуст → fallback.
- Срез: в `loop_world` для ship-ассета вызывать compose по тику; при
  отсутствии base/ассета — текущий fallback, без падения.

## 4. Кэш и стриминг

- **Не кэшировать все composite**: 700×700×4 ≈ 1.87 MiB × 201 ≈ 376 MiB;
  2Gaal ≈ 1.62 MiB × 200 ≈ 325 MiB. Только текущий canvas на инстанс
  (несколько кораблей × ~2 MiB).
- Двухуровнево:
  1. `GaiFrameCache` (уже есть) — декодированные delta-патчи и base,
     byte-budget 8–12 MiB, LRU; пустые кадры не кэшировать.
  2. `GaiComposeState` — canvas + `last_pos` на playback-инстанс; при
     совпадении `(asset, seq, pos)` корабли могут делить готовый canvas
     (опциональный LRU 1–2 записи), иначе каждый ведёт свой forward-курсор.
- `PackageReader::read_range(path, offset, size)` сейчас отсутствует
  (`package_reader.hpp:27`). Добавить:
  - `kind==1` (raw): читать только header (0x30), каталог
    (`0x30 + frame_count*8`) и sequence-таблицу, затем по одному кадру
    `(frames[src].data_offset, data_size)`; 47–59 МБ никогда не resident.
  - `kind==2` (ZL02): range внутри записи невозможен → либо stream-inflate,
    либо `read_file` целиком; проверить, как хранится `mainmenu .gai`.
- Кадр внутри `.gai` может быть `'ZL'`-zlib (`gai_decode.cpp:44-63`) —
  диапазон читается вместе с 2-байтовым префиксом.
- `mainmenu.pkg` — только opt-in; default-тир (`W01`/`FighterSwarm`) не
  грузит его. Логи: один `... flags 1 compose`, один `... fallback`, cache
  stats раз в ~60 тиков.

## 5. Тесты

- **Синтетика compose**: base + 2 дельты, кадр 0 absent; проверить пиксели
  на `pos=1/2`, наложение alpha, origin у маленького `frame.bounds`,
  равенство forward-инкремента и полной пересборки, reset при `pos < last`,
  пропуск absent/битого кадра.
- **Frame 0**: absent + base → `pos=0` == base; absent без base →
  `present=false`; reset на 0 не пытается декодировать кадр 0.
- **Флаги**: `Flags=0` идёт старым путём; `Flags=1` через compose,
  одиночный `decode_gai_frame` не считается финальным рендером.
- **Реальный хост (skip без `SRHD_GOG_ROOT`)**: `2Ship2`/`2Gaal` — `flags=1`,
  201/200 кадров, кадр 0 absent; base `.gi` (`2Ship*.gi`/`2GaalShip.gi`)
  декодируется; sequence 0.
- **Compose smoke**: `2Ship2` canvas 700×700, `2Gaal` 662×643; `pos=1` и
  последняя позиция `present=true`; опционально hash пары кадров.
- **Кэш/стриминг**: LRU и вытеснение; `read_range(header/catalog/frame)` ==
  срез `read_file`; отсутствие range для ZL02 обрабатывается явно; бюджет
  без OOM.
- **Слайс/Vita3K**: default не грузит `mainmenu`; opt-in логирует один раз;
  нет base/ассета → fallback без падения.
  ```sh
  cmake -S port/cpp -B /tmp/srhd-a9b25 && cmake --build /tmp/srhd-a9b25
  ctest --test-dir /tmp/srhd-a9b25 -R 'arcade_gai|arcade_anim|arcade_world' \
        --output-on-failure
  ```

## 6. Открытые вопросы

1. `mainmenu.pkg` хранит `.gai` как raw (kind 1) или ZL02 (kind 2)? От этого
   зависит `read_range` против полной распаковки 47–59 МБ.
2. Base-мэппинг: `2Ship2.gi`/`2GaalShip.gi` — это именно
   `FirstFrameImageCache` для одноимённых `.gai`? Общие ли base у `2Ship1/3`.
3. Семантика кадров: настоящие дельты (накопление обязательно) или просто
   partial-слои? Нужна пиксельная проверка двух последовательных позиций.
4. Стартовый фон без base: прозрачный или чёрный? Оригинал копирует raw
   plane 0 (format 0) — порт будет декодировать base целиком.
5. Политика памяти: canvas на каждый корабль vs общий LRU композитов;
   сколько кораблей одновременно и какой бюджет на Vita.
6. `2Ship*` — это временная анимация или вращение/выбор кадра по heading?
   Влияет на кэш и на то, монотонен ли `pos`.
7. Alpha в этих кадрах — straight или premultiplied; текущий `blit_sprite`
   считает straight (`compose.cpp:102-114`).
8. Обязательны ли clip-rect кадров для dirty-rect; порт может игнорировать,
   но проверить, что full-canvas blit даёт тот же результат.
