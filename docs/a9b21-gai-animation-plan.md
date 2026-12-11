# A9b21 — GAI-анимация: sequence/tick (план)

Статус: только план. `port/cpp`, `source/` и прочие документы не менялись.
Основание: `GaiFile`/`GaiSequenceFrame` (`gai.hpp`), `GaiFrameCache::get`
(`gai_cache.hpp`), `blit_sprite` (`ui/text/compose.hpp`), `World::tick()`/
`ArcadeSession::tick()`, `docs/a9b12-gai-loader-impl.md` §1.5,
`docs/a9b11-gai-loader-impl-checklist.md`.

## 1. Модуль индексации (чистый, без рендера)

Новые файлы в `srhd_game_arcade`:

- `include/srhd/game/arcade/gai_anim.hpp`
- `src/game/arcade/gai_anim.cpp`
- `tests/game/arcade/gai_anim_tests.cpp` (target `arcade_gai_anim_tests`)

```cpp
namespace srhd::game::arcade {

enum class GaiAnimMode { kLoop, kOnce };

struct GaiAnimClip {          // неизменяемая часть, хранится рядом с GaiFile
  const GaiFile* file = nullptr;
  int sequence = 0;
  std::vector<int> source;     // source_frame по позициям sequence
  std::vector<int> delay_ticks; // max(1, ceil(delay_ms / tick_ms))
  int total_ticks = 0;
};

struct GaiAnimState {         // своя на каждый корабль/эффект
  int start_tick = 0;
  bool finished = false;
  int last_source = -1;
};

// sequence < 0 или нет таблицы: sequence 0, source = 0..N-1, delay 50 мс.
bool build_gai_clip(const GaiFile& file, int sequence, int tick_ms,
                    GaiAnimClip& out);

// Позиция по абсолютному тику: elapsed = max(0, tick - start_tick).
// kLoop: elapsed %= total_ticks. kOnce: elapsed >= total_ticks -> finished.
int gai_anim_source_frame(const GaiAnimClip& clip, GaiAnimMode mode,
                          int tick, GaiAnimState& state);

} // namespace srhd::game::arcade
```

Правила индексации:

- `delay_ticks[i] = max(1, (max(1, delay_ms) + tick_ms - 1) / tick_ms)` —
  округление вверх, чтобы кадр не «проскакивал» при `tick_ms > delay_ms`.
- Обход кумулятивных `delay_ticks`; граница кадра включается в предыдущий.
- `total_ticks == 0` (пустой sequence) → `finished = true`, кадр не рисуется.
- Пустой GI-кадр (`present == false`) всё равно занимает свой delay;
  `decode_gai_frame` уже возвращает `present=false` без изображения.
- `kOnce` после последнего delay: `finished=true`; кадр не blit-ится,
  эффект удаляется из пула (как `SE_GAIEffect.Advance`).

## 2. Per-ship sprite key и кэш

```cpp
struct GaiSpriteKey {
  std::string asset;  // нормализованный путь, напр. "DATA/AB/W01_F.GAI"
  int sequence = 0;
};

// Таблица роль/team -> asset; до подтверждения ship-ассетов — fallback.
GaiSpriteKey gai_ship_sprite_key(const Ship& ship);
```

- Anim-state (`GaiAnimState`, `start_tick`, `finished`) — отдельный на каждый
  `Ship`/`Projectile`/эффект; `GaiSpriteKey` — общий для одинаковых ассетов.
- Ключ `GaiFrameCache::get(asset, source_frame, frame)` — только asset + source
  frame. Разные корабли с одним ассетом делят декодированные кадры; фазы
  анимации не смешиваются (разные `start_tick`).
- Один `GaiFrameCache` живёт весь цикл аркады. Loader по ключу сам достаёт
  `GaiFile`/blob нужного ассета (`PackageReader` + `parse_gai`), а не замыкание
  на один `EXPL0_F`; каталоги/clip'ы держать отдельно (`GaiAnimClip`).
- `build_gai_clip` вызывать один раз на пару `(asset, sequence)`; кадры
  декодировать лениво, только текущий `source_frame`.
- `present=false` кэшируется; ошибки loader'а не кэшировать (ретрай).
- Prefetch следующего `source_frame` — опционально, через тот же `get`,
  без отдельного drawing-пути.

## 3. Срез, loop/once, логи

В `port/cpp/tools/srhd_vita_slice.cpp` (после спавна мира, вместо текущего
одиночного `gai_cache.get`):

- `loop=true`: корабли, летящие снаряды (`W01_F/S` и т.п.);
  `loop=false`: `EXPL0_*`/`HIT00_*`, `duration = clip.total_ticks`.
- `tick_ms` брать из таймера кадра/сессии; `tick = world.tick()`.
- Для каждого видимого корабля: `key = gai_ship_sprite_key(ship)`,
  `frame = gai_anim_source_frame(clip, mode, world.tick(), state)`,
  `cache.get(key.asset, frame, image)`; `present && !finished` → `blit_sprite`
  с origin/scale как в `draw_gai_frame`; иначе текущий 5×5 маркер.
- `Projectile`: добавить `int spawn_tick` (ставить `tick_` в `World::fire`);
  для `Ship` — `spawn_tick`/инициализация при создании.
- Логи без спама на каждый кадр:
  - смена кадра/ошибка: `arcade gai anim: <asset> seq <n> pos <i> frame <f>`;
  - ошибка один раз: `arcade gai anim: miss <asset> frame <f>`;
  - раз в ~60 тиков: `arcade gai anim: clips <n> cache hits <n> misses <n>
    evict <n> bytes <n>`.

## 4. Тесты

1. Нет sequence-таблицы → sequence 0, все кадры, delay 50 мс.
2. Sequence `{(2,40),(0,30)}`, `tick_ms=16` → delay_ticks `{3,2}`, source
   `2` на тиках 0..2, `0` на 3..4, wrap на 5 (`kLoop`).
3. `kOnce`: на тике `total_ticks` → `finished`, кадр не выдаётся; до границы —
   последний кадр.
4. `delay_ms=0/-5` → 1 тик; `tick_ms=20`, `delay=50` → 3 тика (ceil).
5. `start_tick != 0`: тик раньше старта → позиция 0, без отрицательного elapsed.
6. Пустой sequence/нулевой `total_ticks` → finished без падения.
7. Два корабля, один asset, разные `start_tick` → разные source frame; loader
   вызван один раз на каждый source frame (hit на повторе/цикле).
8. `present=false` занимает delay и кэшируется; ASan/UBSan чисто.

```sh
cmake -S port/cpp -B /tmp/srhd-a9b21 && cmake --build /tmp/srhd-a9b21
ctest --test-dir /tmp/srhd-a9b21 -R "arcade_gai|arcade_anim" --output-on-failure
```

## 5. Открытые вопросы

1. `tick_ms`: фиксированные 16/20 мс или реальный таймер среза? Один
   `World::tick()` = один рендер-тик или сессия может шагать чаще?
2. Ship-ассеты (`SE.Ship.HS.*`, `Ruins.*`) нет в `arcade.pkg`. Использовать
   `mainmenu.pkg DATA/FormMain3/2Ship*.gai` или до подтверждения — только
   маркеры + `W01` как placeholder?
3. Ключ корабля: только asset или ещё роль/team/`is_player` (разные визуалы
   при общем asset)?
4. Общий ли `GaiAnimState` для кораблей с одинаковым asset или каждый
   стартует в свой `spawn_tick` (предлагается второй)?
5. `kOnce`: скрывать сразу после последнего delay или удерживать последний
   кадр один тик (как `SE_GAIEffect` освобождает на последнем кадре)?
6. Достаточно ли текущих 2 MiB/64 кадра кэша на несколько ship/weapon
   анимаций или поднять бюджет?
7. Нужен ли `spawn_tick`/`anim_start_tick` в `Ship` и `Projectile` или
   хранить состояние только в срезе?
