# A9b25 — GXM `Renderer::update`: план реализации

Основание: `docs/a9b24-map-cache-final.md` §1.2/§2; HEAD `3bad859`;
`port/cpp/src/render/gxm_renderer.cpp` (896 строк). Только план: `port/cpp` и
другие доки не менялись, коммитов нет. Строки — по текущему срезу. Пакет
самодостаточен: контракт + `GxmRenderer`; кэш карты подключается отдельно.

## 1. Контракт

`slice_contract.hpp:32`, после `upload`:

```cpp
// true  — пиксели скопированы в существующую текстуру;
// false — handle/формат/размер/барьер не прошли, старая текстура цела.
virtual bool update(TextureHandle texture, const Image& image) = 0;
```

`GxmRenderer` (`gxm_renderer.hpp:28`) добавляет override. Других наследников
`slice::Renderer` в `port/cpp` нет; `FakeRenderer` в тестах обновить тем же
пакетом.

## 2. `Texture` и lifecycle `Block`

`gxm_renderer.cpp:140-142`:

```cpp
struct Texture {
  SceGxmTexture descriptor{};
  void* data = nullptr;       // Block::base; живёт до shutdown
  std::uint32_t pitch = 0;    // gpu_stride, байт
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::size_t bytes = 0;      // pitch * height
  bool update_error_logged = false;
};
```

В конце `upload` (`:704`):

```cpp
textures.emplace(handle, Texture{descriptor, block.base,
                                 static_cast<std::uint32_t>(gpu_stride),
                                 image.width, image.height, needed});
```

`update` не вызывает `cdram/user`, не добавляет `Block`, не делает
`textures.emplace`, не вызывает `sceGxmTextureInitLinear`; handle/descriptor и
`block.base` не меняются. `blocks` — метаданные в `vector`, но `base` указывает
в kernel-память, поэтому реаллокация `blocks` указатель не ломает; очистка —
только в `shutdown` после `sceGxmFinish`.

## 3. `Impl::update` — in-place copy

После `upload` (`:706`). Плюс `bool update_state_error_logged = false;` рядом с
`textures` и helper:

```cpp
bool fail_update(Texture* tex, const std::string& reason) {
  bool& logged = tex ? tex->update_error_logged : update_state_error_logged;
  if (!logged) {
    std::fprintf(stderr, "srhd::render::GxmRenderer: %s\n", reason.c_str());
    logged = true;
  }
  return false;
}
```

```cpp
bool update(slice::TextureHandle handle, const slice::Image& image) {
  if (!initialized) return fail_update(nullptr, "update: not initialized");
  if (frame_open) return fail_update(nullptr, "update: frame is open");
  if (handle == slice::kInvalidTexture)
    return fail_update(nullptr, "update: invalid handle");
  auto found = textures.find(handle);
  if (found == textures.end())
    return fail_update(nullptr, "update: invalid handle");
  Texture& tex = found->second;
  if (image.format != slice::PixelFormat::kBgra8888 ||
      image.width != tex.width || image.height != tex.height)
    return fail_update(&tex, "update: size/format mismatch");
  const std::size_t source_stride = std::size_t{image.width} * 4;
  if (image.stride_bytes != source_stride ||
      image.pixels.size() != source_stride * image.height ||
      source_stride > tex.pitch)
    return fail_update(&tex, "update: size/stride mismatch");

  try {
    wait_all_buffers();
  } catch (const std::exception& error) {
    return fail_update(&tex, error.what());
  }

  auto* destination = static_cast<std::uint8_t*>(tex.data);
  for (std::uint32_t y = 0; y < image.height; ++y) {
    auto* row = destination + std::size_t{y} * tex.pitch;
    std::memcpy(row, image.pixels.data() + std::size_t{y} * source_stride,
                source_stride);
    std::memset(row + source_stride, 0, tex.pitch - source_stride);
  }
  tex.update_error_logged = false;
  update_state_error_logged = false;
  return true;
}
```

`update` — только вне кадра, в том же потоке, что `begin_frame/end_frame`, до
`begin_frame`. `source_stride` считается после проверки `width/height`, чтобы не
переполнить `size_t` на 32-битной Vita. Ошибка валидации/барьера не начинает
копию; `memcpy/memset` не бросают. Успех сбрасывает флаги и (в кэше) обновляет
`update_us`.

## 4. Барьер

Helper в `Impl`; заменить inline-блок `begin_frame` (`:716-724`):

```cpp
void wait_buffer(unsigned int b) {
  if (buffer_frame[b] == 0) return;
  if (!gpu_notifications) { sceGxmFinish(context); return; }
  if (gpu_notifications[b] == buffer_frame[b]) return;
  const SceGxmNotification previous{&gpu_notifications[b], buffer_frame[b]};
  check("sceGxmNotificationWait", sceGxmNotificationWait(&previous));
}

void wait_all_buffers() {
  if (!gpu_notifications) { sceGxmFinish(context); return; }
  for (unsigned int b = 0; b < kBufferCount; ++b) wait_buffer(b);
}
```

`begin_frame` (`:708-731`) вызывает `wait_buffer(back)` вместо inline-блока.
`update` вызывает `wait_all_buffers()` ровно один раз перед первой строкой
копии: карту могут читать все 3 отправленных кадра. После барьера до
`begin_frame` новых GPU-команд нет. Без notification-региона fallback —
`sceGxmFinish` (один раз, `wait_all_buffers` выходит сразу). `wait_buffer`
бросает через `check`; `update` ловит и возвращает `false` без копии.

## 5. Ошибки

| Ситуация | Результат |
|---|---|
| `!initialized` | `false`, копии нет, один лог на серию |
| `frame_open` | `false`, копии нет, текстура цела |
| `handle == 0` / не найден | `false`, копии нет, один лог на серию |
| формат/размер не совпали | `false`, копии нет, descriptor цел |
| `stride/pixels/pitch` не совпали | `false`, копии нет, descriptor цел |
| `sceGxmNotificationWait`/`sceGxmFinish` упал | исключение ловится, `false`, копии нет |
| успех | `true`, handle/descriptor не менялись, флаги сброшены |

`update` не бросает наружу ошибки валидации и барьера. `upload` сохраняет
текущую семантику (бросает при ошибке) и используется только для первой
текстуры/смены размера-формата. При неудачном `update` вызывающий (кэш)
оставляет свой `pending` и повторяет на следующем кадре.

## 6. Тесты и приёмка

Host-тесты GXM не покрывают (нет `psp2`-заголовков). Проверки:

- `slice_contract` + оба наследника (`GxmRenderer`, `FakeRenderer`) собираются;
  `FakeRenderer::update` возвращает `false` для чужого handle и не меняет handle
  при успехе.
- Vita: один `upload`, затем 300 `update` 960×544; handle тот же,
  `textures.size()==1`, `blocks.size()` не растёт, новых `cdram/user` и
  `sceGxmTextureInitLinear` нет; `mallinfo` стабилен.
- Vita: обновление во время трёх in-flight кадров не даёт tearing; при
  отключённых notification-регионах срабатывает `sceGxmFinish`.
- Vita: шаблон с заведомо ненулевым хвостом строки; после `update` хвост
  `pitch - source_stride` занулён, старая картинка не просвечивает.
- Vita: неверный handle/формат/размер, `frame_open`, ошибка барьера → `false`,
  один лог, на экране прежняя текстура; следующий валидный `update` проходит.
- Сборка: `cmake -S port/cpp -B /tmp/srhd-a9b25-build && cmake --build
  /tmp/srhd-a9b25-build`; существующие `ctest -R 'arcade|camera'` остаются
  зелёными.

## 7. Открытые вопросы

1. Считать ли ошибкой `source_stride > tex.pitch` при том, что `pitch` всегда
   `align_up(max(width,8),8)*4`? Оставить как defensive-check.
2. Логировать invalid handle один раз на серию (`update_state_error_logged`) или
   каждый вызов — для отладки контракта удобнее каждый.
3. Нужен ли host-тестируемый чистый helper для построчной копии/валидации, или
   достаточно Vita-приёмки?
4. Порог для перехода на triple buffer текстуры карты, если p95 просядет на
   `wait_all_buffers`?
5. Ждать все 3 буфера всегда или только те, чей `buffer_frame != 0` (текущий
   helper уже пропускает нулевые)?
