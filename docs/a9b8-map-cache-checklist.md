# A9b8 — чек-лист: dirty-camera кэш базовой карты в срезе

Планировочный чек-лист (read-only). `port/cpp` и существующие документы не
менялись. Основание — `docs/a9b6-map-cache-offscreen-impl.md`; проверено по
текущему коду. Цель — не пересобирать базовую карту 960×544 каждый кадр, а
делать это только при сдвиге камеры/смене параметров, переиспользуя `Image` и
текстуру.

## 0. Фактическое состояние среза (важно)

- Карта и A9b1/A9b2-маркеры сейчас рисуются **один раз на загрузке** в
  `screen_bases[2]` (`srhd_vita_slice.cpp:2404-2657`); кадровый цикл рисует
  только UI (`:2693-2829`).
- В цикле **нет** `World::step` и follow-камеры; `loop_world`/`camera` — локальны
  внутри загрузочного блока (`:2515-2658`). Для кэша их нужно поднять в
  состояние слайса.
- `offscreen_anchor` уже есть (`src/game/arcade/camera.cpp:65-104`), но
  возвращает `true` только когда `project_point` вернул `false` (т.е. не
  «за кадром», а «за камерой/задняя полусфера»), и жёстко использует `R=1000`.
  Для offscreen за краем экрана этого недостаточно (см. §1.4).
- `Renderer` умеет только `upload/begin_frame/draw/end_frame/shutdown`
  (`slice_contract.hpp:29-38`); `update`/`release` отсутствуют.

## 1. Кэш: поля, dirty, частота

### 1.1 Поля

```cpp
struct ArcadeVertex { std::int16_t x, y; std::uint8_t valid, pad; };

struct ArcadeMapCache {
  srhd::slice::Image base;                 // 960x544, BGRA, 2 088 960 B
  srhd::slice::TextureHandle texture = srhd::slice::kInvalidTexture;
  srhd::game::arcade::ArcadeCamera last_camera{};
  bool has_camera = false;                 // первый rebuild обязателен
  bool dirty = true;
  const srhd::game::arcade::ArcadeMap* map = nullptr; // идентичность карты
  double radius = 1000.0;
  bool include_polygons = false;           // фиксируется политикой среза
  std::vector<Vec3f> point_sphere;         // 13 097, заполняется 1 раз на карту
  std::vector<ArcadeVertex> projected;     // 13 097, пересчёт на rebuild
  std::uint32_t rebuilds = 0, reuses = 0, updates = 0;
  std::uint64_t last_rebuild_us = 0;
};
```

- `base` переиспользовать на месте; не выделять новый `Image` на rebuild.
- `point_sphere` заполнять только при смене `map`/`radius`; в кадре — только
  `dot`/`zv` без `sin/cos`.
- `texture` создавать один раз (`kInvalidTexture` — признак первого upload).

### 1.2 Dirty-проверки

```cpp
bool camera_moved(const ArcadeCamera& a, const ArcadeCamera& b) {
  return std::fabs(a.longitude - b.longitude) > 1e-3 ||
         std::fabs(a.polar     - b.polar)     > 1e-3 ||
         std::fabs(a.bearing   - b.bearing)   > 1e-3 ||
         std::fabs(a.distance  - b.distance)  > 0.1  ||
         std::fabs(a.fov_degrees - b.fov_degrees) > 1e-9 ||
         std::fabs(a.scale - b.scale) > 1e-9 ||
         std::fabs(a.center_x - b.center_x) > 1e-9 ||
         std::fabs(a.center_y - b.center_y) > 1e-9;
}

// перед отрисовкой:
if (!cache.has_camera || cache.map != &map ||
    cache.radius != radius || cache.include_polygons != include_polygons) {
  cache.dirty = true;
}
if (cache.has_camera && camera_moved(camera, cache.last_camera)) {
  cache.dirty = true;
}
```

- `bearing` включён заранее: `project_point` его пока игнорирует
  (`camera.cpp:39-63`), но offscreen/roll будут зависеть от него.
- Смена `D` покрыта порогом `distance > 0.1`; near/far и `k` в кэш не входят,
  пересчитываются в `rebuild_map_base`.
- **Не** dirty для базы: HP, `hostiles`, `objective`, позиции/живость кораблей,
  UI, курсор, меню, выбор строки.
- Dirty: загрузка/смена карты, `radius`, `fov`, `scale`, `center_x/y`,
  viewport/разрешение, смена `include_polygons`, переход `D`.

### 1.3 Каденция

1. Первый кадр аркадной ветки — rebuild до первого `draw`.
2. Fixed-step цикл отрабатывает все тики; rebuild — **один раз на кадр** по
   финальной камере, не на каждый тик.
3. `steps == 0` и `!dirty` — `Image`/текстура не трогаются, `reuses++`.
4. Камера сдвинулась — rebuild и `update` в том же кадре; больше одного раза за
   кадр не бывает.
5. Если бюджет Vita не держит: понижать частоту **базы** (каждый 2-й кадр при
   движении), но **не** маркеров/offscreen. Dirty-флаг при этом сохраняется до
   фактического rebuild.
6. `D`-переход может требовать rebuild каждый кадр — это допустимо.
7. Проекция и растеризация — без аллокаций в кадре; `projected`/`base`
   переиспользуются.

## 2. Текстура: update vs release/upload

### 2.1 Предпочтительно: `Renderer::update`

Добавить в контракт и `GxmRenderer`:

```cpp
virtual void update(TextureHandle handle, const Image& image) = 0;
virtual void release(TextureHandle handle) = 0; // нужен только для B
```

Чек-лист реализации:

- [ ] `GxmRenderer::Texture` сейчас хранит только `SceGxmTexture`
  (`gxm_renderer.cpp:140-142`). Добавить `void* data`, `gpu_stride`, `width`,
  `height`, `bytes`, чтобы `update` не искал блок по глобальному вектору.
- [ ] `upload` заполняет эти поля из `Block` (учесть `gpu_stride =
  align_up(max(width,8),8)*4`, `gxm_renderer.cpp:664-681`).
- [ ] `update` проверяет те же размеры/формат/stride, что `upload`
  (`:655-672`), и копирует строки в **существующий** блок; handle/дескриптор
  не меняются.
- [ ] `base` и `texture` живут весь сеанс аркады; `upload` — только при
  `texture == kInvalidTexture` (первый кадр) или смене размера карты.
- [ ] `update` вызывать один раз на dirty-rebuild, до `begin_frame`/`draw`;
  `updates++`, `rebuilds++`.
- [ ] При смене карты того же размера — `update`, не `upload`.
- [ ] `release` (если делаем B) удаляет `Texture` из `textures` и освобождает
  `Block`; сейчас блоки освобождаются только в `shutdown`
  (`gxm_renderer.cpp:561-623`), поэтому без переделки владения B невозможен.

### 2.2 Fallback: `release` + `upload`

Допустим, только если `update` требует слишком много правок:

- `release(old)` после завершения GPU-кадра, затем `upload(new)`; handle
  меняется.
- Плюс: проще код. Минусы: аллокация/освобождение 2 МБ на dirty-кадр, churn
  CDRAM, фрагментация, риск OOM; при 60 Гц — порядка 120 МБ/с только на карту.

### 2.3 Риски (обязательные проверки)

- **Утечка:** текущий `upload` аллоцирует блок на каждый вызов и не освобождает
  до `shutdown` (`gxm_renderer.cpp:650-704`, `:561-623`). Rebuild через
  `upload` каждый кадр недопустим.
- **Tearing:** `SceGxmTexture` линейная и ссылается на тот же блок, который GPU
  мог читать в предыдущем кадре. Либо `update` синхронизируется с завершением
  предыдущего использования (ожидание notification / `sceGxmFinish`), либо
  double-buffer: 2 `Image` + 2 текстуры (+2 МБ CPU, +2 МБ VRAM), swap.
- **Тройная буферизация:** `begin_frame` ждёт только переиспользуемый back-буфер
  (`gxm_renderer.cpp:708-731`); этого недостаточно для гарантии, что карту не
  читает другой in-flight кадр. При сомнении — явный барьер перед `update`.
- **Stride/format:** `Image` должен быть 960×544 BGRA с `stride_bytes=3840`;
  иначе `update` обязан повторить проверки `upload`.
- **Handle:** при `update` handle стабилен; при B — обновлять `cache.texture`
  после каждого upload и не рисовать старый.
- **Диагностика:** при ошибке `update` — не рисовать невалидную текстуру,
  один раз залогировать и оставить предыдущий кадр.

## 3. Хелперы среза и логи

### 3.1 Чистые хелперы (host-тестируемые)

В `srhd::game::arcade` (например, `map_cache.hpp/.cpp`):

```cpp
struct MapBasis { Vec3 c, forward, right, up; double k, near_z, far_z; };

bool camera_moved(const ArcadeCamera&, const ArcadeCamera&);
void build_point_cache(ArcadeMapCache&, const ArcadeMap&, double radius);
void make_basis(const ArcadeCamera&, double radius, MapBasis&);
bool project_cached(const MapBasis&, const Vec3f&, ArcadeVertex&);

void rebuild_map_base(ArcadeMapCache&, const ArcadeMap&, const ArcadeCamera&,
                      bool include_polygons);
void update_map_texture(ArcadeMapCache&, srhd::slice::Renderer&);

void draw_ship_marker(srhd::slice::Image&, const ArcadeVertex&, bool player);
void draw_health_bar(srhd::slice::Image&, const ArcadeVertex&, double hp,
                     double max_hp, double visual_diameter);
void draw_offscreen_marker(srhd::slice::Image&, int sx, int sy,
                           const srhd::ui::Color&);
void draw_arcade_overlay(srhd::slice::Image&, const World&,
                         const ArcadeCamera&, const ArcadeMapCache&);
```

- `offscreen_anchor` не дублировать: расширить существующий контракт или
  добавить `offscreen_anchor_for_radius(camera, lon, polar, radius, margin,
  sx, sy)`, возвращающий `true` для `!on_screen` (в т.ч. `front`-за-экраном).
- `rebuild_map_base` порядок: фон → опционально контуры полигонов → stop-линии;
  near/far-тест внутри `project_cached` (в `project_point` его нет,
  `camera.cpp:53-56`).
- `draw_line` писать BGRA напрямую с клипом, не через `fill_rect` 1×1
  (`srhd_vita_slice.cpp:2437-2459`).
- `draw_arcade_overlay` — маркеры → health-бары → offscreen → HUD; база в этот
  хелпер не входит.

### 3.2 Точки интеграции в `srhd_vita_slice.cpp`

- [ ] Поднять `arcade_map`, `loop_world`, `camera`, `ArcadeMapCache` из
  загрузочного блока в объемлющее состояние (`:2393-2658`).
- [ ] Удалить/заменить разовую заливку и follow-перепроекцию (`:2582-2607`)
  вызовом `rebuild_map_base`.
- [ ] Вынести маркеры/бары/offscreen (`:2609-2651`) в `draw_arcade_overlay`.
- [ ] В кадровом цикле (`:2826-2834`) для аркадного экрана рисовать
  `cache.texture`, затем overlay; `ui_texture` — только для меню.
- [ ] При входе в аркаду/возврате в меню восстановить `screen_bases[2]`
  (`compose_screen` уже применяется при инициализации, `:2229-2240`).
- [ ] Fixed-step: временно можно без `World::step`, но dirty-камера и rebuild
  должны работать уже на статичной сцене (C1/C2).

### 3.3 Логи

```text
arcade map cache: rebuild <n> reuse <n> updates <n> bytes 2088960 us <n>
arcade reproject: points 13097 valid <n> lines <n> polys <n> us <n>
arcade marker: player <vis> enemies <visible>/<total> offscreen <n>
arcade hud: hp <n>/<max> hostiles <n> state ACTIVE|VICTORY|EXIT|DEFEAT
```

- `bytes` — фактический размер BGRA (`960*544*4`).
- `us` — время последнего rebuild+update, не сумма.
- `offscreen` — число нарисованных offscreen-маркеров за кадр.

## 4. Тесты и приёмка

### 4.1 Host-тесты (без GPU)

`port/cpp/tests/game/arcade/map_cache_tests.cpp`:

| # | Сценарий | Ожидание |
|---|---|---|
| C1 | камера та же, `steps=0` | `rebuilds` не растёт, `reuses++` |
| C2 | сдвиг камеры > порога | ровно 1 rebuild/кадр |
| C3 | 3 тика за кадр | 1 rebuild по финальной камере |
| C4 | `D: 21000→2300` | near/far и `k` пересчитаны, dirty |
| C5 | каноническая камера | линии/полигоны как A4 (diff 0 или счётчики) |
| C6 | `project_cached` vs `project_point` | `max|Δ| < 1e-6`, округление ±1 px |
| C7 | смена `fov/scale/center/radius/map` | `dirty=true` |
| C8 | 10 000 кадров без движения | нет роста heap/аллокаций |

`camera_tests.cpp` дополнить/поправить offscreen:

| # | Сценарий | Ожидание |
|---|---|---|
| O1 | `Δ=0,±30,±45,±60,±90,±135,180,−180` | якорь на прямоугольнике 30 px от края |
| O2 | валидный `Δ`, фронт-за-экраном | offscreen рисуется; fallback не срабатывает |
| O3 | корабль в кадре | offscreen не рисуется |
| O4 | `!valid`/задняя полусфера | offscreen рисуется |
| O5 | игрок | offscreen не рисуется |
| O6 | якоря у `x=30/930`, `y=30/514` | клиппинг без OOB (ASan/UBSan) |

### 4.2 Команды и критерии

```sh
cmake -S port/cpp -B /tmp/srhd-a9b8-build
cmake --build /tmp/srhd-a9b8-build
ctest --test-dir /tmp/srhd-a9b8-build -R arcade --output-on-failure
```

- [ ] C1–C8, O1–O6 зелёные; `arcade_camera_tests` и A5–A9b4 не сломаны.
- [ ] Release и ASan/UBSan без ошибок; `-Wall -Wextra -Wpedantic` чистые.
- [ ] Vita3K 60 кадров: p50/p95 не хуже baseline (~16 665/16 896 мкс,
  `docs/c2-performance-baseline.md:40`); во время движения допускается 1
  rebuild/кадр, >20 мс устойчиво — нет.
- [ ] `arcade map cache ... us` ≤ ~3 мс на rebuild; overlay/offscreen <0.5 мс.
  Если не укладывается — сначала отключить контуры полигонов, затем каждый 2-й
  кадр для базы.
- [ ] `srhd-slice-memory.csv`: прирост ≤~2.5 МБ (или ≤~0.3 МБ при
  переиспользовании `screen_bases[2]`), без роста в кадрах; число аллокаций
  текстур не растёт.
- [ ] Визуальный паритет с A4: одинаковый знак `Y`, нет дрожания/tearing,
  offscreen не перекрывает HUD.

## 5. Открытые вопросы (для реализации)

1. `update` in-place или double-buffer? Если in-place — где ставить барьер
   (notification/`sceGxmFinish`)?
2. Переиспользовать `screen_bases[2]` или отдельный `arcade_map_base`?
3. База — только stop-линии или ещё контуры полигонов (паритет с A4 дороже)?
4. Offscreen — все не-игроки или только враги; нужны ли подписи?
5. Offscreen-условие — только `!on_screen` или сразу `front && !on_screen`;
   исправлять ли жёсткий `R=1000` в `offscreen_anchor`?
6. `bearing/roll` включать в проекцию и пеленг сразу или оставить `bearing=0`
   до появления `projected_heading_deg`?
