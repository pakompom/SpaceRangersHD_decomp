# A9b27 — GAI compose: финальный план реализации (`Flags=1`)

Статус: только план. `port/cpp`, `source/`, тесты и другие документы не
менялись; создан только этот файл; коммитов нет. Основание:
`docs/a9b26-compose-code-plan.md`, `gai.hpp`/`gai_decode.cpp`,
`gai_cache.hpp`/`gai_anim.hpp`, `compose.hpp`/`compose.cpp`.

## 1. Публичный API

Новые файлы:

- `port/cpp/include/srhd/game/arcade/gai_compose.hpp`
- `port/cpp/src/game/arcade/gai_compose.cpp`
- `port/cpp/tests/game/arcade/gai_compose_tests.cpp`

```cpp
namespace srhd::game::arcade {

bool gai_requires_compose(const GaiFile& file) noexcept; // file.flags != 0

enum class GaiComposeResult { kEmpty, kReady, kError };

struct GaiComposeState {
  slice::Image canvas;   // BGRA8888, W×H, alpha 0 = прозрачно
  int last_pos = -1;     // последний clip-индекс, не source frame
  const GaiFile* file = nullptr;
  std::string asset_key;
  std::string base_key;
  int sequence_index = -1;
  bool has_content = false; // был base или present-патч
  int decode_errors = 0;
};

struct GaiComposeInput {
  const GaiFile* file = nullptr;
  const GaiAnimClip* clip = nullptr;
  const GaiFrameImage* base = nullptr; // origin уже относительно gai.bounds
  std::string asset_key;
  std::string base_key;
  int sequence_index = 0;
  int pos = 0; // индекс в clip.source_frames
};

GaiComposeResult compose_gai_frame(GaiComposeState& state,
                                   const GaiComposeInput& input,
                                   GaiFrameCache& cache);

void reset_gai_compose(GaiComposeState& state) noexcept;

// Опционально: base *.gi; bounds из 0x08..0x14, origin =
// gi.bounds.TopLeft - gai.bounds.TopLeft; пустые bounds -> present=false.
bool decode_gi_base(const std::vector<std::uint8_t>& gi, const GaiFile& gai,
                    GaiFrameImage& out);

} // namespace srhd::game::arcade
```

`decode_gai_frame` не меняем. Absent определяется по каталогу
(`data_offset == 0 || data_size == 0`), а не по `false`. `pos` — индекс
`GaiAnimClip::source_frames`, sentinel `-1` пропускается.

## 2. Canvas, delta, reset

```
W = file->right - file->left
H = file->bottom - file->top

if !file || !clip || W <= 0 || H <= 0
   || pos < 0 || pos >= clip->source_frames.size()
    -> kError; canvas не трогать

reset = state.file != file
     || state.asset_key != asset_key
     || state.base_key != base_key
     || state.sequence_index != sequence_index
     || state.last_pos < 0
     || pos < state.last_pos          // backward / loop wrap

if reset:
    если canvas не W×H или format != kBgra8888 — переинициализировать,
    иначе pixels.fill(0)
    state.has_content = false
    if base && base->present:
        blit_over(canvas, base->image, base->origin_x, base->origin_y)
        state.has_content = true
    state.last_pos = -1

if pos == state.last_pos:
    return state.has_content ? kReady : kEmpty

for i in (state.last_pos + 1)..pos:
    src = clip->source_frames[i]
    if src < 0: continue
    if src >= file->frames.size(): ++decode_errors; continue
    entry = file->frames[src]
    if entry.data_offset == 0 || entry.data_size == 0: continue // absent
    GaiFrameImage fr
    if !cache.get(asset_key, src, fr): ++decode_errors; continue
    if !fr.present: continue
    blit_over(canvas, fr.image, fr.origin_x, fr.origin_y)
    state.has_content = true

state.file = file; state.asset_key = asset_key
state.base_key = base_key; state.sequence_index = sequence_index
state.last_pos = pos
return state.has_content ? kReady : kEmpty
```

- `blit_over` — локальная static-функция в `gai_compose.cpp`: straight-alpha
  over с сохранением `dst.a`. `blit_sprite` не переиспользуем: он
  принудительно ставит `dst[3] = 255` (`compose.cpp:114`), что ломает
  полупрозрачные патчи и прозрачный canvas. Масштаб внутри compose не нужен;
  финальный `blit_sprite(screen, state.canvas, ..., alpha)` делает вызывающий.
- Canvas — один на playback-инстанс; composite-кадры не кэшируются.
  `GaiFrameCache` отвечает только за декодированные патчи/base.
- Forward seek дорисовывает `last_pos+1..pos`; backward/loop wrap/смена
  asset/sequence/base/file — reset и пересборка `0..pos`. Forward и полная
  пересборка обязаны давать побайтово одинаковый canvas.
- Base кладётся только при reset, в delta-цикл не входит; `base_key`
  обнаруживает смену базы. `last_pos` обновляется даже для пустого результата.
- Повторный вызов на той же `pos` не меняет пиксели и не увеличивает счётчики
  loader'а; semi-alpha не накладывается дважды.

## 3. Отсутствующий кадр 0

- `pos=0`, `source_frames[0]` ссылается на absent-кадр, base есть →
  `kReady`, `canvas == base`, loader для source 0 не вызывается.
- `pos=0`, absent, base нет → `kEmpty`, canvas прозрачный, loader не
  вызывается.
- Reset на 0 не декодирует absent-кадр 0; absent в середине пропускается,
  накопленный canvas сохраняется.
- `source_frames[i] == -1` трактуется как absent.
- Битый кадр (`cache.get == false` при непустом каталоге) — не absent:
  `decode_errors++`, canvas прежний.

## 4. Тесты (`arcade_gai_compose_tests`)

Синтетика на `GaiFile` + loader-ламбде, без реальных пакетов:

1. Frame 0 absent + base: `pos=0` → `kReady`, `canvas == base`, calls `0`.
2. Frame 0 absent без base: `pos=0` → `kEmpty`, все байты/alpha = 0, calls `0`.
3. Forward: base + две дельты разных цветов/размеров; `pos=1`, затем `pos=2`;
   loader вызван только для новых source; оба слоя видны с учётом `origin`.
4. Same pos: повторный вызов не меняет canvas и calls; semi-alpha не
   накладывается дважды.
5. Backward/reset: после `pos=2` вызвать `pos=1`; результат побайтово равен
   свежему state на `pos=1`; calls соответствует пересборке.
6. Смена `asset_key`/`base_key`/`sequence_index`/`file` → reset.
7. Absent в середине (`clip {1,0,2}`, source 0 absent): `pos=2` — draw 1 и 2,
   source 0 не декодируется.
8. Битый патч: `kReady`, canvas прежний, `decode_errors++`, `last_pos`
   обновлён.
9. Guard: `right<=left`, `pos<0`, `pos>=clip.size()`, `!file`, `!clip`,
   пустой clip → `kError`, canvas не изменён.
10. Alpha: полупрозрачный патч на прозрачном canvas сохраняет `dst.a`
    (не 255) и корректно смешивается с base.
11. `gai_requires_compose`: `flags=1` → true, `flags=0` → false.
12. Host-smoke (skip без `SRHD_GOG_ROOT`): `2Ship2` 700×700,
    `2GaalShip` 662×643, кадр 0 absent, `pos=1` и последняя позиция →
    `kReady`; `2Ship1/3` не считать готовым одиночным кадром.

## 5. CMake

В `port/cpp/CMakeLists.txt`:

```cmake
add_library(srhd_game_arcade STATIC
  # ...
  src/game/arcade/gai_compose.cpp
  # ...
)
```

При локальном `blit_over` `srhd_ui_text` не линкуется; иначе понадобился бы
`target_link_libraries(srhd_game_arcade PRIVATE srhd_ui_text)`.

```cmake
add_executable(arcade_gai_compose_tests
  tests/game/arcade/gai_compose_tests.cpp)
target_link_libraries(arcade_gai_compose_tests PRIVATE srhd_game_arcade)
target_compile_options(arcade_gai_compose_tests
  PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME arcade_gai_compose_tests COMMAND arcade_gai_compose_tests)
```

Проверка:

```sh
cmake -S port/cpp -B /tmp/srhd-a9b27 && cmake --build /tmp/srhd-a9b27
ctest --test-dir /tmp/srhd-a9b27 \
  -R 'arcade_gai|arcade_anim|arcade_world' --output-on-failure
```

## 6. Открытые вопросы

1. Base-мэппинг: `2Ship2.gi`/`2GaalShip.gi` — действительно base для
   одноимённых `.gai`; общий ли base у `2Ship1/3`? Нужен host-smoke.
2. `base_key` должен включать версию/хэш содержимого, иначе перезагрузка
   base с тем же ключом не сбросит canvas.
3. Смена содержимого `GaiAnimClip` при том же `(asset, sequence_index)` не
   детектируется; при необходимости добавить `clip_generation`.
4. `GaiFrameCache::get` возвращает `false` и для loader failure, и для
   `present=false`; сейчас оба идут в `decode_errors`. Нужен ли отдельный
   статус/счётчик empty?
5. Один canvas на корабль (~1.87 MiB для 700×700) или общий LRU готовых
   canvas между кораблями с одинаковым `(asset, seq, pos)`?
