# A9b16 — GAI: bounds кадра и origin при blit

Статус: планировочный документ (read-only). `port/cpp`, `source/` и прочие
документы не менялись; создан только этот файл. Основание —
`docs/a9b12-gai-loader-impl.md`, `docs/a9b13-gai-decode-impl.md`,
`docs/a9b15-gai-decode-status.md`, текущий код порта и оригинал
`GR_gi.pas` / `EC_CacheGAI.pas` / `GI_GAI.pas`.

Цель: декодировать кадр GAI вместе с его `.gi`-bounds, посчитать
`origin = frame.bounds.TopLeft - gai.bounds.TopLeft` и использовать его
при CPU-blit, чтобы кадр не «прыгал» внутри canvas.

---

## 0. Что уже есть и чего не хватает

- `parse_gai` читает bounds самого `.gai` в `GaiFile::left/top/right/bottom`
  (`port/cpp/src/game/arcade/gai.cpp:33-36`, поля —
  `port/cpp/include/srhd/game/arcade/gai.hpp:26-29`).
- `decode_gai_frame` распаковывает `'ZL'`/raw и отдаёт только `slice::Image`
  (`port/cpp/src/game/arcade/gai_decode.cpp:12-59`); bounds кадра теряются.
- `decode_gi` внутри парсит заголовок `.gi`, но bounds наружу не возвращает
  (`port/cpp/src/assets/gi_decoder.cpp:613`, `:648-656`).
- `slice::Image` не хранит позицию/происхождение
  (`port/cpp/include/srhd/slice_contract.hpp:12-18`), а `Renderer::draw`
  принимает только готовый прямоугольник (`:34-35`), без alpha.
- CPU-композит умеет только `compose_screen` (масштаб всего источника) и
  непрозрачный `fill_rect` (`port/cpp/src/ui/text/compose.cpp:7-36`,
  `:52-73`); sprite-blit с alpha/clip отсутствует.
- Срез пока лишь логирует размер кадра
  (`port/cpp/tools/srhd_vita_slice.cpp:2724-2745`), blit не делается.

Причина origin в оригинале: `Frame.GetTopLeft` — это `Header.Bounds.TopLeft`
(`source/graphics/GR_gi.pas:197-201`), а кэш сохраняет
`Origin - Header.Bounds.TopLeft` (`source/resources/EC_CacheGAI.pas:185-187`);
отрисовка добавляет этот origin к canvas-позиции
(`source/graphics/GI_GAI.pas:1011-1043`, clip-rect вариант — `:875-878`).

---

## 1. Bounds кадра `.gi`: layout и чтение

### 1.1 Формат

Заголовок `.gi` — `0x40` байт. Bounds кадра — это `TgiHeaderGR.Bounds`
(`source/graphics/GR_gi.pas:13`), а не bounds плоскостей:

| Смещение | Поле | Источник |
|---:|---|---|
| `0x08` | `Bounds.Left` | `GR_gi.pas:13`; `docs/gi-format-analysis.md:26-27` |
| `0x0C` | `Bounds.Top` | `docs/gi-format-analysis.md:27` |
| `0x10` | `Bounds.Right` | `docs/gi-format-analysis.md:28` |
| `0x14` | `Bounds.Bottom` | `docs/gi-format-analysis.md:29` |

`Right`/`Bottom` эксклюзивны: размер кадра —
`Right-Left` × `Bottom-Top` (`source/graphics/GR_gi.pas:191-193`). Плоскости
могут быть подмножеством header bounds (`docs/gi-format-analysis.md:148`,
`:217`); декодер порта уже собирает изображение размером ровно с header
bounds (`port/cpp/src/assets/gi_decoder.cpp:83-94`, `:150-157`), а
`Plane.Bounds` использует только как смещение внутри canvas
(`:292-293`). Поэтому origin обязан считаться от header bounds, иначе
подмножество плоскостей «уедет».

Проверки порта, которые надо повторить для bounds кадра:
`right >= left`, `bottom >= top`, `width > 0`, `height > 0`
(`port/cpp/src/assets/gi_decoder.cpp:79-87`). Пустые bounds (частый случай
`EXPL0_F` кадр 0, `docs/a9b12-gai-loader-impl.md:60-62`) — не ошибка, а
отсутствующий кадр.

### 1.2 Где читать

Кадр `.gai` — это либо raw `.gi`, либо `'ZL'`+zlib поток
(`port/cpp/src/game/arcade/gai_decode.cpp:27-52`). Bounds надо читать
**после** распаковки, т.е. из `raw`, непосредственно перед вызовом
`decode_gi` (`gai_decode.cpp:53-55`):

```cpp
// gai_decode.cpp, между raw-подготовкой и decode_gi
std::int32_t frame_left = 0, frame_top = 0;
std::int32_t frame_right = 0, frame_bottom = 0;
if (!read_gi_bounds(raw.data(), raw.size(), frame_left, frame_top,
                    frame_right, frame_bottom)) {
  return false;                     // битый/пустой кадр
}
const std::int32_t origin_x = frame_left - file.left;
const std::int32_t origin_y = frame_top  - file.top;
```

`read_gi_bounds` — маленький локальный helper в `gai_decode.cpp` (или
публичный в `gi_decoder.hpp`, см. §3.1):

```cpp
bool read_i32(const std::uint8_t* b, std::size_t size, std::size_t at,
              std::int32_t& out);   // little-endian, как gi_decoder.cpp:41-46
bool read_gi_bounds(const std::uint8_t* b, std::size_t size,
                    std::int32_t& l, std::int32_t& t,
                    std::int32_t& r, std::int32_t& bo);
```

Порядок проверок: `size >= 0x18`; прочитать четыре `i32` по
`0x08/0x0C/0x10/0x14`; `r >= l`, `bo >= t`; `r-l > 0`, `bo-t > 0`.
Никаких plane-таблиц и clip-rect здесь не нужно.

Важно: `decode_gi` принимает `raw` как `std::vector` и снова парсит заголовок
(`port/cpp/src/assets/gi_decoder.cpp:648-660`). Дублирование четырёх полей
безопасно (offsets стабильны), но см. §3.1 — предпочтительно не разъезжаться
с валидацией декодера.

### 1.3 Реальные значения (golden)

Из `docs/a9b12-gai-loader-impl.md:63-67` и `docs/a9b15-gai-decode-status.md:9`:

- `EXPL0_F.GAI`, кадр 1: GI bounds `(63,73,69,81)` → image `6×8`,
  `origin = (63,73)` при `gai.bounds=(0,0,128,128)`.
- `HIT00_S.GAI`, кадр 0: GI bounds `(4,0,25,24)` → `origin = (4,0)` при
  `gai.bounds.left == 1` (проверить: `docs/a9b12-gai-loader-impl.md:51`).

---

## 2. Origin и размещение при blit

### 2.1 Формула

```
origin_x = frame.bounds.left - gai.bounds.left
origin_y = frame.bounds.top  - gai.bounds.top
```

Источник: `source/resources/EC_CacheGAI.pas:185-187` (кэш),
`source/graphics/GI_GAI.pas:1011-1043` (отрисовка текстуры),
clip-rect аналог `:875-878`, canvas-размер `:150-153` / `GR_gi.pas:191-193`.

Origin считается один раз при декоде кадра и хранится рядом с `Image`.
`gai.bounds` уже есть в `GaiFile` (`gai.cpp:33-36`); пересчитывать из
sequence-таблицы не нужно.

### 2.2 Canvas + origin + scale

Оригинал центрирует canvas (`GI_GAI.pas:1011-1043`, `a9b12:582-595`).
Для цели `(center_x, center_y)` в пикселях экрана и масштаба
`scale = target_width / (gai.right - gai.left)`:

```cpp
const int canvas_w = file.right - file.left;
const int canvas_h = file.bottom - file.top;
const int base_x = static_cast<int>(
    std::lround(center_x - canvas_w * scale / 2.0));
const int base_y = static_cast<int>(
    std::lround(center_y - canvas_h * scale / 2.0));
const int dx = base_x + static_cast<int>(std::lround(frame.origin_x * scale));
const int dy = base_y + static_cast<int>(std::lround(frame.origin_y * scale));
const int dw = static_cast<int>(std::lround(frame.image.width * scale));
const int dh = static_cast<int>(std::lround(frame.image.height * scale));
blit_sprite(dst, frame.image, dx, dy, dw, dh, alpha, mirror_x);
```

Без масштаба (`scale == 1.0`) это сводится к
`dx = canvas_left + origin_x`, `dy = canvas_top + origin_y`; image уже имеет
размер `frame.right-left` × `frame.bottom-top` (см. §1.1), поэтому
`frame.image.width/height` совпадают с bounds кадра, а origin — единственное
смещение.

Округление `origin_x * scale` — `lround` (детерминированно). При нецелом
scale фиксировать golden-тестом (открытый вопрос §6.2).

### 2.3 CPU-blit

Нужен отдельный sprite-blit: `compose_screen` масштабирует весь источник и
центрирует его на экране (`compose.cpp:7-36`), `fill_rect` пишет цвет без
смешивания (`compose.cpp:52-73`). Предлагается:

`port/cpp/include/srhd/render/sprite_blit.hpp`:

```cpp
namespace srhd::render {
void blit_sprite(slice::Image& dst, const slice::Image& src,
                 int dx, int dy, int dw, int dh,
                 std::uint8_t alpha, bool mirror_x);
}
```

`port/cpp/src/render/sprite_blit.cpp`:

- BGRA8888, nearest-neighbor (`src_x = (x - dx) * src_w / dw`);
- clip по `dst` (те же `x0/x1/y0/y1`, что в `fill_rect`);
- `alpha == 0` → no-op; `alpha == 255` → точное копирование;
- иначе straight-alpha src-over по каждому каналу:
  `out = (src*sa + dst*(255-sa)) / 255`, `sa = src.a * alpha / 255`;
- `mirror_x` — отражение исходного X (для left/right вариантов снарядов).

Вызывать `blit_sprite` из `draw_gai_frame` (helper в срезе или в
arcade-библиотеке, см. §3.3). Только после этого origin реально влияет на
картинку; сейчас в срезе его учесть негде.

---

## 3. Изменения API

### 3.1 Bounds кадра

Рекомендуемый минимум — локальный `read_gi_bounds` в `gai_decode.cpp`
(§1.2): не трогает `gi_decoder` и его 20+ вызовов в тестах/инструментах
(`port/cpp/tests/assets/gi_decoder_tests.cpp`, `port/cpp/tools/*`).

Альтернатива без дублирования валидации — добавить в
`port/cpp/include/srhd/assets/gi_decoder.hpp`:

```cpp
struct GiBounds { std::int32_t left, top, right, bottom; };
struct GiFrame { slice::Image image; GiBounds bounds; };
GiFrame decode_gi_with_bounds(const std::uint8_t*, std::size_t);
```

`decode_gi` остаётся тонкой обёрткой, все существующие вызовы не меняются.
Выбирать этот путь, если появится ещё один потребитель bounds (кэш кадров,
hit-test). Для A9b16 достаточно локального helper'а.

### 3.2 `GaiFrameImage`

В `port/cpp/include/srhd/game/arcade/gai.hpp`:

```cpp
struct GaiFrameImage {
  slice::Image image;
  std::int32_t origin_x = 0;  // frame.bounds.left - file.left
  std::int32_t origin_y = 0;  // frame.bounds.top  - file.top
  bool present = false;       // false = пустой/отсутствующий кадр
};

bool decode_gai_frame(const std::vector<std::uint8_t>& blob,
                      const GaiFile& file, int frame_index,
                      GaiFrameImage& out);
```

- `out.present = false` — `data_offset == 0`, `data_size == 0`, пустые
  GI bounds или нулевой `Image`; вызывающий рисует fallback/ничего.
- `return false` — только битые индекс/offset/размер/zlib/`DecodeError`.
- Сохранить совместимую перегрузку
  `bool decode_gai_frame(..., slice::Image& out)`; она делегирует новой и
  возвращает `out.present`, чтобы старый вызов в срезе
  (`srhd_vita_slice.cpp:2732-2736`) и тесты не ломались.
- Внутри `gai_decode.cpp` заменить `out = decode_gi(raw)`
  (`:53-55`) на: `read_gi_bounds` → при пустых bounds `present=false` без
  `decode_gi` → иначе `decode_gi(raw)`, `origin_x/y`, `present=true`.

Bounds самого `.gai` можно дополнительно валидировать в `parse_gai`
(`gai.cpp:33-36`): `right >= left`, `bottom >= top`, иначе `false`.
Сейчас это не проверяется.

### 3.3 Срез и blit

- Добавить `srhd/render/sprite_blit.hpp/.cpp`; подключить к таргету,
  который видит и срез, и CPU-композит. Проще всего добавить
  `src/render/sprite_blit.cpp` в `srhd_ui_text`
  (`port/cpp/CMakeLists.txt:146-154`) и включить заголовок в срез; если
  blit нужен и `srhd_game_arcade`, вынести отдельный
  `srhd_render`-таргет и линковать оба.
- В `srhd_vita_slice.cpp:2724-2745`: декодировать в `GaiFrameImage`, затем
  `draw_gai_frame(map_view, gai, frame, center_x, center_y, scale, alpha,
  mirror)`; логировать `origin/размер`, чтобы smoke проверял значения.
- Позиция `center_*` для EXPL0/HIT00 — экранная позиция эффекта; canvas
  центрируется по `gai.bounds`, кадр смещается на `origin`. Рендер только
  после появления эффекта в `loop_world`, не на загрузке.

---

## 4. Тесты

### 4.1 `tests/game/arcade/gai_tests.cpp`

Расширить существующий `arcade_gai_tests` (`port/cpp/CMakeLists.txt:439-442`):

1. Синтетический `.gai`: bounds `(10,20,74,52)`, один raw `.gi` кадр с
   header bounds `(13,22,15,24)`. Ожидать `present == true`,
   `image 2×2`, `origin == (3,2)`.
2. `gai.bounds.left = 1`, кадр `left = 4` → `origin_x == 3` (проверка
   вычитания, не «frame.left»).
3. `'ZL'`-кадр (zlib) с теми же bounds → тот же origin (ветка
   `gai_decode.cpp:30-49`).
4. Пустые bounds `(0,0,0,0)` → `present == false`, `decode_gai_frame`
   не бросает и не зовёт `decode_gi`.
5. `data_offset == 0` / `offset+size > blob` → `return false`.
6. Совместимость: старая перегрузка `Image&` даёт `2×2`.

Для фикстуры использовать минимальный `.gi` format 0 из
`port/cpp/tests/assets/gi_decoder_tests.cpp:66-128` (header `0x40` + plane
`0x20`, payload RGB565/BGRA); header bounds выставить `(13,22,15,24)`.

### 4.2 `tests/ui/sprite_blit_tests.cpp` (новый)

- `alpha == 0` → dst не меняется; `alpha == 255` → точное BGRA-копирование.
- `alpha == 128` → сверка формулы по всем каналам.
- clip: `dx < 0`, `dy < 0`, выход за правый/нижний край — без OOB и с
  ожидаемыми пикселями.
- scale вверх `2×2 → 4×4` и вниз `4×4 → 2×2` — nearest-neighbor.
- `mirror_x` — отражение.
- Размещение с origin: canvas 128×128, `scale=0.5`, `origin=(63,73)`;
  проверить, что первый пиксель кадра попал в
  `base + lround(63*0.5)` / `base + lround(73*0.5)`.

### 4.3 Smoke на реальном ассете

- `EXPL0_F.GAI` кадр 1: `6×8`, `origin=(63,73)` (совпадает с
  `docs/a9b15-gai-decode-status.md:9` и `a9b12:64-67`).
- `HIT00_S.GAI` кадр 0: `origin=(4,0)` при `gai.bounds.left=1`.
- Визуально: при движении камеры `EXPL0`/`HIT00` не смещаются внутри canvas;
  после scale origin остаётся привязан к top-left кадра.

### 4.4 Команды

```sh
cmake --build /tmp/srhd-a9b16
ctest --test-dir /tmp/srhd-a9b16 -R "arcade_gai|sprite_blit" --output-on-failure
cmake -S port/cpp -B /tmp/srhd-a9b16-asan -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined"
cmake --build /tmp/srhd-a9b16-asan
ctest --test-dir /tmp/srhd-a9b16-asan -R "arcade_gai|sprite_blit" --output-on-failure
```

---

## 5. Порядок работ

1. `gai_decode.cpp`: `read_gi_bounds` + `GaiFrameImage` + origin; совместимая
   перегрузка `Image&`.
2. `gai_tests.cpp`: тесты origin/пустых/битых кадров (raw и `'ZL'`).
3. `sprite_blit.hpp/.cpp` + тесты alpha/clip/scale/mirror.
4. `draw_gai_frame` и вызов из `srhd_vita_slice.cpp`; smoke
   `EXPL0_F`/`HIT00_S` + log `origin`.
5. Проверить, что `EXPL0_F` кадр 0 и `2Ship1` (Flags=1) не декодируются как
   обычные кадры (пустой/не поддержан).

Риски: нецелый scale и `lround` origin; straight vs premultiplied alpha;
`GaiFile` без проверки bounds. Всё закрывается тестами §4.

---

## 6. Открытые вопросы

1. **Alpha.** GI BGRA — straight или premultiplied? Текущий `blit_sprite`
   планируется straight; для `EXPL0` проверить визуально на тёмных краях.
2. **Округление origin при scale.** `lround(origin*scale)` vs
   `lround(canvas*scale)`/`floor`; зафиксировать golden-тестом на
   `scale=0.5` и нецелом scale.
3. **Семантика пустого кадра.** `present=false` + `return true` (удобно для
   sequence/fallback) против `return false` как сейчас
   (`gai_decode.cpp:15-22`).
4. **Владение blit.** Добавлять `sprite_blit` в `srhd_ui_text` или отдельный
   `srhd_render`, который линкуют и `srhd_game_arcade`, и срез?
5. **Источник bounds.** Локальный `read_gi_bounds` в `gai_decode.cpp` или
   публичный `decode_gi_with_bounds` в `gi_decoder.hpp` (единая валидация)?
6. **Валидация GAI bounds.** Добавлять `right>=left`/`bottom>=top` в
   `parse_gai` (`gai.cpp:33-36`) или доверять ресурсам?
