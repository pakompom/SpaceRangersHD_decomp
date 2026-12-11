# A9b19 — GAI: LRU-кэш кадров (план)

Статус: только план. `port/cpp`, `source/` и прочие документы не менялись.
Основание: `docs/a9b16-gai-origin-compose-plan.md`,
`docs/a9b13-gai-decode-impl.md` (§2), `decode_gai_frame`/`GaiFrameImage`,
текущий блок GAI в `port/cpp/tools/srhd_vita_slice.cpp:2724-2745`.
Сейчас каждый кадр декодируется напрямую; LRU отложен в
`docs/a9b17-gai-origin-status.md`.

---

## 1. API и файлы

Новые файлы (в `srhd_game_arcade`, т.к. `GaiFrameImage` уже живёт в
`game::arcade`):

- `include/srhd/game/arcade/gai_cache.hpp`
- `src/game/arcade/gai_cache.cpp`
- `tests/game/arcade/gai_cache_tests.cpp` (новый target
  `arcade_gai_cache_tests`, линкует `srhd_game_arcade`)

```cpp
namespace srhd::game::arcade {

// Инъекция для тестов: false = отсутствует/ошибка декода.
using GaiFrameLoader = std::function<bool(
    const std::string& asset_path, std::uint32_t frame_index,
    GaiFrameImage& out)>;

struct GaiCacheConfig {
  std::size_t capacity = 64;                   // число кадров
  std::size_t max_bytes = 2u * 1024u * 1024u;  // только декодированные кадры
};

struct GaiCacheStats {
  std::uint64_t hits = 0;
  std::uint64_t misses = 0;
  std::uint64_t decodes = 0;    // успешные вызовы loader
  std::uint64_t evictions = 0;
  std::uint64_t failures = 0;   // loader вернул false / бросил
  std::size_t frames = 0;       // resident
  std::size_t bytes = 0;        // resident
};

class GaiFrameCache {
 public:
  GaiFrameCache(GaiCacheConfig config, GaiFrameLoader loader);
  GaiFrameCache(const GaiFrameCache&) = delete;
  GaiFrameCache& operator=(const GaiFrameCache&) = delete;

  // nullptr = loader false/исключение/нет ассета. Валидный пустой кадр
  // (present == false) — это shared_ptr с объектом, не nullptr.
  std::shared_ptr<const GaiFrameImage> get(const std::string& asset_path,
                                           std::uint32_t frame_index);

  // Для тестов/предзагрузки. nullptr → false; oversized/disabled → false,
  // объект не вытесняет весь кэш.
  bool put(const std::string& asset_path, std::uint32_t frame_index,
           std::shared_ptr<const GaiFrameImage> frame);

  GaiCacheStats stats() const noexcept;
  void clear() noexcept;
};

// Штатный loader: лениво открывает PackageReader, читает blob, parse_gai,
// decode_gai_frame. Исключения ловит GaiFrameCache::get.
GaiFrameLoader make_package_gai_loader(std::string package_path);

} // namespace srhd::game::arcade
```

`get`: hit → `hits++`, splice во front; miss → `misses++`, вызов loader,
успех → `decodes++`, `make_shared<const GaiFrameImage>`, вставка, `trim()`;
loader false/throw → `failures++`, лог один раз, `nullptr` (не кэшировать).
`put`: null/`capacity==0`/`max_bytes==0` → `false`; иначе замена/вставка,
пересчёт `bytes`, `trim()`.

`make_package_gai_loader`: держит только `PackageReader` в `shared_ptr`;
blob и `GaiFile` не сохраняет между вызовами. Ошибки пакета/файла — `false`.

---

## 2. Ключ, вытеснение, память

- Ключ: `{normalize(asset_path), frame_index}`; нормализация —
  `'\\' → '/'`, ASCII `tolower`, как в `a9b13` §2.3.
- Контейнеры: `unordered_map<Key, Entry, KeyHash>` +
  `std::list<Key> lru_` (front = MRU, back = LRU); в `Entry` — `shared_ptr`,
  `bytes`, итератор в `lru_`.
- Hit и `put` перемещают ключ в `front`; вставка — тоже `front`.
- `trim()`: пока `frames > capacity` **или** `bytes > max_bytes` — стирать
  `lru_.back()`, `evictions++`. `shared_ptr` у вызывающего оставляет
  вытесненный кадр живым до конца кадра.
- `bytes = sizeof(GaiFrameImage) + image.pixels.capacity() +
  key.asset.size()`; `capacity()` вектора, а не `size()`, чтобы учитывать
  реальную аллокацию.
- Один кадр больше `max_bytes` не кладётся в кэш: `get` возвращает его, но
  `put`/вставка не трогает resident-набор. Иначе один большой кадр выселил
  бы весь кэш.
- Не кэшируются неудачи (negative cache нет): следующий `get` повторит
  loader. Пустые кадры (`present == false`) кэшируются — иначе EXPL0 кадр 0
  декодировался бы каждый раз.
- Бюджет `2 MiB` ≈ 31 кадр 128×128 BGRA (65 536 B) или 128 кадров 64×64;
  `capacity = 64` — вторичный предел. Blob/каталоги loader не удерживает,
  поэтому в `max_bytes` входят только кадры.

---

## 3. Срез, логи, тесты

### 3.1 Срез

- Создать один `GaiFrameCache` в области, живущей до конца кадра/цикла:
  `GaiFrameCache gai_cache({}, make_package_gai_loader(
  data_root + "/DATA/arcade.pkg"));`
- В `srhd_vita_slice.cpp:2724-2745` убрать прямой `PackageReader`/
  `decode_gai_frame`; вызывать
  `auto frame = gai_cache.get("DATA/AB/EXPL0_F.GAI", 1);`
  Проверять `frame && frame->present`, затем blit/log как сейчас.
- Логи (без спама на каждый hit в горячем цикле):
  - ошибка: `gai: cache fail <path> <index>`
  - после загрузки/idle: `gai: cache hits <n> misses <n> decodes <n>
    evict <n> frames <n>/<cap> bytes <n>/<max>`
  - существующие `arcade gai frame/origin/blit` сохранить.
- Кэш должен пережить startup-блок, чтобы будущая анимация эффектов
  использовала тот же экземпляр.

### 3.2 Тесты (`gai_cache_tests.cpp`, стиль `gai_tests.cpp`)

1. Cold get → loader один раз, `misses=1/decodes=1`; повторный get →
   `hits=1`, loader всё ещё один.
2. `capacity=2`: get A, B, C → A вытеснен, `evictions=1`; get A снова
   вызывает loader.
3. LRU-порядок: A, B, hit A, вставить C → вытеснен B.
4. Byte bound: `max_bytes` меньше суммы двух кадров → вытеснение по байтам;
   один oversized кадр возвращается, но `frames==0`, старый resident цел.
5. Hit/miss/`decodes`/`evictions`/`failures`/`frames`/`bytes` согласованы.
6. Loader вернул false → `nullptr`, `failures++`, не закэширован; повторный
   get снова вызывает loader.
7. `present=false` кэшируется и возвращается как объект.
8. `put(nullptr)` → false; `put` валидного кадра затем `get` → hit без loader.
9. Нормализация: `DATA\\AB\\EXPL0_F.GAI` и `data/ab/expl0_f.gai` — один ключ.

### 3.3 Smoke и команды

- Реальный пакет: два `get(EXPL0_F, 1)` → `decodes=1`, `hits=1`,
  `origin=63,73`, `image=6×8`; кадр 0 пустой — `present=false`, без падения.
- Сборка/тесты:

```sh
cmake --build /tmp/srhd-a9b19
ctest --test-dir /tmp/srhd-a9b19 -R "arcade_gai" --output-on-failure
cmake -S port/cpp -B /tmp/srhd-a9b19-asan -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined"
cmake --build /tmp/srhd-a9b19-asan
ctest --test-dir /tmp/srhd-a9b19-asan -R "arcade_gai" --output-on-failure
```

---

## 4. Открытые вопросы

1. Дефолты: `64`/`2 MiB` или больше под анимации (4 MiB)?
2. Нужен ли отдельный asset-кэш (`GaiFile`/blob) и включать ли его в
   `max_bytes`, или чтения per-miss достаточно?
3. Кэшировать ли `present=false` (предлагается да) или считать такие кадры
   «дешёвыми» и декодировать каждый раз?
4. Нужен ли negative cache для отсутствующих кадров, или ошибки должны
   ретраиться (предлагается ретраить)?
5. Потокобезопасность: считать, что кэш живёт в одном потоке (slice/render),
   без mutex — подтвердить.
6. Учитывать ли идентичность пакета в ключе при нескольких `data_root`?
