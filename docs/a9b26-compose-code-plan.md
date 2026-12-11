# A9b26 — GAI compose: код-план (`Flags=1`)

Статус: только план (read-only). `port/cpp`, `source/`, тесты и другие
документы не менялись; создан только этот файл; коммитов нет. Основание:
`docs/a9b25-compose-pipeline-plan.md`, `gai.hpp`/`gai_decode.cpp`/
`gai_cache.hpp`/`gai_anim.hpp`, `compose.hpp`/`compose.cpp`.

## 1. Файлы и API

Новые:

- `include/srhd/game/arcade/gai_compose.hpp`
- `src/game/arcade/gai_compose.cpp`
- `tests/game/arcade/gai_compose_tests.cpp` (`arcade_gai_compose_tests`)

`gai_compose.cpp` входит в `srhd_game_arcade`; таргет линкует `srhd_ui_text`
(`PRIVATE`) ради `ui::blit_sprite`. Альтернатива — вынести blit в общий
`srhd_render` (см. §6).

```cpp
namespace srhd::game::arcade {

bool gai_requires_compose(const GaiFile& file) noexcept;  // file.flags != 0

enum class GaiComposeResult { kEmpty, kReady, kError };

struct GaiComposeState {
  slice::Image canvas;              // W×H BGRA, alpha 0 = прозрачно
  int last_pos = -1;                // последняя позиция sequence
  const GaiFile* file = nullptr;
  std::string asset_key;
  std::string base_key;
  int sequence_index = -1;
  bool has_content = false;         // был base или present-патч
  int decode_errors = 0;            // для лога вызывающим
};

struct GaiComposeInput {
  const GaiFile* file = nullptr;
  const GaiAnimClip* clip = nullptr; // source_frames[pos] = source frame
  const GaiFrameImage* base = nullptr; // origin уже относительно gai.bounds
  std::string asset_key;
  std::string base_key;
  int sequence_index = 0;
  int pos = 0;
};

GaiComposeResult compose_gai_frame(GaiComposeState& state,
                                   const GaiComposeInput& input,
                                   GaiFrameCache& cache);

void reset_gai_compose(GaiComposeState& state) noexcept;

// Опционально, для base *.gi: bounds из 0x08..0x14, origin =
// gi.bounds.TopLeft - gai.bounds.TopLeft; пустые bounds -> present=false.
bool decode_gi_base(const std::vector<std::uint8_t>& gi, const GaiFile& gai,
                    GaiFrameImage& out);

} // namespace srhd::game::arcade
```

Правила API:

- `canvas` — `width=file.right-file.left`, `height=file.bottom-file.top`,
  `stride_bytes=width*4`, `pixels=width*height*4`; размеры `<= 0` → `kError`.
- Compose не масштабирует и не рисует на экран: вызывающий сам делает
  `blit_sprite(screen, state.canvas, ...)`; финальный alpha применяется там.
  Внутри compose alpha всегда `1.0`, иначе полупрозрачные патчи накапливались бы
  повторно.
- `pos < 0`, `pos >= clip.source_frames.size()`, пустой clip или `!file` →
  `kError`, `canvas` не трогается.
- `kReady` = `has_content`, `kEmpty` = прозрачно/нечего рисовать → fallback.

## 2. Canvas, reset и delta-накопление

```
W = file.right - file.left; H = file.bottom - file.top
reset = state.file != file
     || state.asset_key != asset_key
     || state.base_key != base_key
     || state.sequence_index != sequence_index
     || state.last_pos < 0
     || pos < state.last_pos              // backward / loop wrap

if reset:
    если размеры canvas не W×H — переинициализировать, иначе pixels.fill(0)
    state.has_content = false
    if base && base->present:
        blit_sprite(canvas, base->image, base->origin_x, base->origin_y, 1.0, 1.0)
        state.has_content = true
    state.last_pos = -1

if pos == state.last_pos:                // тот же кадр — не перерисовывать
    return state.has_content ? kReady : kEmpty

for i in (state.last_pos + 1)..pos:
    src = clip.source_frames[i]
    if src < 0 || src >= file.frames.size(): continue
    if file.frames[src].data_offset == 0 || file.frames[src].data_size == 0:
        continue                         // absent, decoder не зовём
    GaiFrameImage fr
    if !cache.get(asset_key, src, fr):
        ++state.decode_errors; continue  // битый патч: canvas сохраняем
    if !fr.present: continue
    blit_sprite(canvas, fr.image, fr.origin_x, fr.origin_y, 1.0, 1.0)
    state.has_content = true

state.file = file; state.asset_key = asset_key; ...; state.last_pos = pos
return state.has_content ? kReady : kEmpty
```

- Forward seek дорисовывает только индексы `last_pos+1..pos`; повторный вызов
  на той же позиции не меняет пиксели (важно для semi-alpha).
- Назад/loop wrap/смена asset, sequence или base — полный reset и пересборка
  `0..pos`; forward и полная пересборка дают одинаковые байты.
- Base копируется только при reset и не входит в delta-цикл; `base_key`
  обнаруживает смену базы. `state.last_pos` обновляется и при пустом результате.
- `GaiFrameCache` отвечает за LRU/повторный декод; compose не кэширует
  composite-кадры, только держит один canvas на playback-инстанс.

## 3. Отсутствующий кадр 0

- Отсутствие определяется по каталогу (`data_offset == 0 || data_size == 0`), а
  не по `false`/`present` от decode; поэтому битый кадр и absent различаются.
- `pos=0`, source frame 0 отсутствует, base есть → `kReady`, `canvas == base`,
  loader для source 0 не вызывается.
- `pos=0`, base нет, кадр 0 отсутствует → `kEmpty`, canvas прозрачный, loader не
  вызывается.
- Reset на 0 не декодирует кадр 0; отсутствующие кадры в середине просто
  пропускаются, накопленный canvas сохраняется. Sentinel `-1` из
  `GaiAnimClip` трактуется так же, как absent.

## 4. Тесты (`arcade_gai_compose_tests`)

Синтетика на `GaiFile` + loader-ламбде, без реальных пакетов:

1. Frame 0 absent + base: `pos=0` → `kReady`, `canvas == base`, loader calls `0`.
2. Frame 0 absent без base: `pos=0` → `kEmpty`, все пиксели/alpha = 0, calls `0`.
3. Forward: base + 2 дельты разных цветов/размеров; `pos=1`, затем `pos=2`;
   loader вызван только для новых source, оба слоя видны с учётом `origin`.
4. Same pos: повторный вызов не меняет canvas и не увеличивает calls; патч
   semi-alpha не накладывается дважды.
5. Backward/reset: после `pos=2` вызвать `pos=1`; результат побайтово равен
   свежему state на `pos=1`, calls соответствует пересборке.
6. Смена `asset_key`/`base_key`/`sequence_index`/`file` → reset и пересборка.
7. Absent в середине (`clip {1,0,2}`, source 0 absent): `pos=2` — draw 1 и 2,
   source 0 не декодируется, canvas накоплен.
8. Битый патч (`cache.get == false`): `kReady`, canvas прежний,
   `decode_errors++`, `last_pos` обновлён.
9. Guard: `right<=left`, `pos<0`, `pos>=clip.size()`, пустой clip → `kError`,
   canvas не изменён.
10. `gai_requires_compose`: `flags=1` → true, `flags=0` → false.

Опциональный host-smoke (skip без `SRHD_GOG_ROOT`): `2Ship2` 700×700,
`2GaalShip` 662×643, кадр 0 absent, `pos=1` и последняя позиция → `kReady`;
проверить, что `2Ship1/3` не считаются готовым одиночным кадром.

## 5. Интеграция и сборка

- `GaiComposeState` — на корабль/playback; `GaiAnimClip` и base делятся между
  кораблями с одинаковым asset. `Flags=0` идёт старым путём
  (`decode_gai_frame` + origin).
- `mainmenu.pkg`/`2Ship*`/`2Gaal` — только opt-in; без base/ассета `kEmpty` →
  текущий fallback (`W01_*`/маркер), без падения.
- Логи: один `... flags 1 compose`, один `... fallback`, `decode_errors` — по
  смене, cache stats — раз в ~60 тиков.
- CMake: добавить `src/game/arcade/gai_compose.cpp` в `srhd_game_arcade`,
  `target_link_libraries(... PRIVATE srhd_ui_text)`; добавить
  `arcade_gai_compose_tests` + `add_test`.
- Проверка:
  ```sh
  cmake -S port/cpp -B /tmp/srhd-a9b26 && cmake --build /tmp/srhd-a9b26
  ctest --test-dir /tmp/srhd-a9b26 -R 'arcade_gai|arcade_anim|arcade_world' \
        --output-on-failure
  ```

## 6. Открытые вопросы

1. Владение `blit_sprite`: линковать `srhd_ui_text` в `srhd_game_arcade` или
   вынести общий `srhd_render` (тогда без зависимости game → ui)?
2. Base-мэппинг: `2Ship2.gi`/`2GaalShip.gi` — действительно base для
   одноимённых `.gai`; origin base всегда `(0,0)` или нужно читать bounds?
3. Alpha в патчах: straight или premultiplied; текущий `blit_sprite` считает
   straight и принудительно ставит `dst.a=255`.
4. Нужен ли общий LRU готовых canvas между кораблями с одинаковым
   `(asset, seq, pos)` или достаточно одного canvas на инстанс?
5. Семантика `pos` при смене sequence/clip: считать clip неизменяемым по
   `(asset, sequence)` или хранить версию/указатель для reset?
