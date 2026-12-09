# Анализ SpaceRangersHD_FPC для переноса на PS Vita

> Исторический анализ. 08.12.2026 выбрана стратегия полного переписывания на
> нативный C++/GXM; FPC-порт остаётся справочным источником, но не базой
> реализации. Актуальный план: [native C++/GXM](native-cpp-gxm-plan.md).

## Краткий вывод

FPC-порт — наиболее перспективная основа для Vita-порта из найденных
вариантов: он уже сохраняет большую часть игрового Pascal-кода, заменяя
Windows/DirectX на изолированные платформенные слои SDL2. Это намного
реалистичнее, чем пытаться собрать исходную Delphi-реконструкцию напрямую.

Но это не готовая Vita-сборка. В текущем FPC-проекте нет Vita target, его
консольная цель — Switch на AArch64, а PS Vita использует 32-битный ARM EABI.
Нужны FPC compiler/RTL и отдельный platform/bootstrap/package слой для Vita.
Кроме того, FPC-порт основан на prerelease 2026, а установленный GOG exe
совпадает с релизом 2025 года. Совместимость этой пары версий пока не доказана.

## Что проверено

- Изучена ветка `main` FPC-проекта, commit
  [`1d1835a`](https://github.com/pakompom/SpaceRangersHD_FPC/commit/1d1835a1e6b3846ffdb76eb687c07e41f8aafcb5).
- README сообщает, что игровой код синхронизирован с `SpaceRangersHD_decomp`
  commit `cd488c5`, то есть с prerelease 2026-10-06.
- VitaSDK локально содержит `arm-vita-eabi-gcc`, `vita-make-fself`,
  `vita-pack-vpk`, SDL2 2.32.8 и статические библиотеки SDL2/vita2d.
  В Vita `libSDL2.a` присутствуют `SDL_CreateRenderer`,
  `SDL_RenderGeometry` и `SDL_SetRenderTarget`.
- FPC 3.2.2 и `ppcrossarm` в текущей среде не обнаружены. Временная копия FPC
  использовалась только для чтения; в рабочий репозиторий её исходники не
  добавлялись, сборка не запускалась.

## Архитектура FPC-порта

### Игровой код и семантика Delphi

Основная игровая логика остаётся в Pascal и по структуре похожа на decomp.
FPC-порт делает значимые изменения для разных ABI и CPU: переносит x86 asm в
Pascal, явно сохраняет 32-битную арифметику и порядок вычислений Delphi,
адаптирует pointer-sized handles, структуры и сериализованные форматы.
`source/GameOptions.inc` задаёт `LEGACYPC24`, `DELPHIORDER`,
`DELPHIINTEGER32` и выравнивание полей. Это часть совместимости, а не только
настройки сборки; упрощать эти правила при добавлении Vita нельзя.

Игра по-прежнему обращается к своим Win32-подобным интерфейсам. Например,
`source/runtime/Direct3D9.pas` и `source/runtime/DirectSound.pas` сохранены,
но их реализация перенесена в platform layer:

- `platform/GameGraphics.pas` реализует используемый игрой subset Direct3D9
  поверх SDL2: ресурсы/текстуры, render targets, pixel lock/readback,
  clipping, gamma, reset и `DrawPrimitiveUP`. Есть accelerated renderer и
  software fallback. Это готовая абстракция, но Vita driver должен пройти
  функциональные и производительные тесты.
- `platform/GameAudio.pas` эмулирует DirectSound через собственный Pascal
  mixer и SDL queued audio. Это даёт совместимость с игровым API, но смешивание
  звука выполняется CPU и требует проверки задержки/нагрузки на Vita.
- `platform/GameWindow.pas`, `GameInput.pas` и `GameSystem.pas` переводят SDL
  события, системные пути, окно и ввод в значения/контракты, которые ожидают
  старые игровые units.
- `vendor/okgf` предоставляет переносимую C-реализацию части графических и
  image routines; `vendor/fpc` содержит pinned FPC fork и RTL.

В итоге основной объём Vita-работы — не переписывание экранов, а новые
compiler/RTL и platform boundaries, затем аудит graphics/audio/resource
путей и целевая адаптация ввода.

### Build system и несовпадение CPU

[`tools/targets.py`](https://github.com/pakompom/SpaceRangersHD_FPC/blob/main/tools/targets.py)
объявляет Linux, macOS, Windows, Wasm, Android, iOS и Switch. ARM-устройства
в этой схеме используют AArch64; ARM32/Vita отсутствует.
[`tools/compiler.py`](https://github.com/pakompom/SpaceRangersHD_FPC/blob/main/tools/compiler.py)
не содержит Vita OS target или mapping `arm` для игры.

Switch target в
[`tools/switch.py`](https://github.com/pakompom/SpaceRangersHD_FPC/blob/main/tools/switch.py)
зависит от devkitPro/libnx, `devkitA64`, AArch64 FPC RTL, Switch C runtime и
NRO/NACP packaging. Его нельзя перенести на Vita простой заменой GCC: CPU,
startup/runtime, syscalls, filesystem и package format другие. Повторно
использовать можно лишь общую SDL/Game layer и сам принцип небольшого native
bridge для Vita lifecycle/input.

FPC project требует host FPC 3.2.2 как bootstrap; затем собирает pinned
FPC fork и target RTL. Submodules `vendor/fpc` и `vendor/okgf` обязательны для
build и отсутствовали в выполненном shallow checkout. Это означает, что
первый реальный прототип должен доказать, что compiler fork умеет выдавать
ARM32-код, который можно линковать VitaSDK ABI; наличие Vita GCC само по себе
этого не доказывает.

### Тесты и подтверждённость

В FPC-репозитории есть `tests/test_build.py` для кэширования и инвалидации
сборок и `tests/test_package.py` для проверки Windows DLL-пакета. Они не
проверяют игровые сценарии, графический backend SDL2 или Vita target. Поэтому
прохождение Python-тестов не заменяет запуск игры на Vita и проверку игровых
данных.

### SDL2 и графический путь

Для Vita уже есть полезное совпадение: установленный SDL2 2.32.8 экспортирует
часть renderer API, используемую FPC backend. Это делает SDL2 renderer первым
кандидатом для прототипа, вместо написания отдельного графического API с нуля.
Нужно проверить на самой Vita:

1. Создание accelerated renderer и target texture.
2. `SDL_RenderGeometry`, форматы текстур и alpha blending.
3. Поведение render-target lock/readback и CPU pixel buffers.
4. 960x544 fullscreen presentation, reset/lifecycle и input-coordinate mapping.
5. Производительность реальных игровых сцен и стоимость software fallback.

Наличие symbol в статической библиотеке не подтверждает, что backend реализует
нужный функциональный контракт или достаточно быстр. Vita `vita2d` — возможный
альтернативный backend, но переходить на него стоит только если тест SDL2
покажет конкретное ограничение.

### Управление и пользовательский интерфейс

FPC уже имеет mobile/touch адаптации, сохранение мышиных hit-test контрактов,
масштабирование интерфейса и отдельное отображение жестов. Switch bridge
преобразует аппаратные кнопки/стики в виртуальные mouse/keyboard события,
а правый стик вызывает системную экранную клавиатуру. Это подходящий пример
для мыши-ориентированной игры, но код Switch зависит от libnx и напрямую
не годится для Vita.

Для Vita надо определить собственную схему контроллера: кнопки и стики для
курсорного управления, front/rear touch, клавиатура для текстовых полей,
тач-области и действия в боевых сценах. Игра имеет фиксированные desktop
экраны; существующие mobile layouts могут быть полезны, но не гарантируют
хорошую читаемость/управление на 960x544.

### Ограничения полноты и лицензирования

- README FPC-порта указывает, что сейчас планетарные роботные бои автоматически
  завершаются победой; полноценная интеграция robot battle engine отсутствует.
  Поэтому даже рабочая Vita-сборка FPC не будет полной игровой приёмкой.
- Switch и Android сборки исключают AVI playback. Vita-порту нужно решить,
  отключить ли ролики либо переносить Xvid. NOTICE FPC указывает Xvid под GPL;
  включение такого декодера требует отдельной проверки лицензионных
  обязательств.
- FPC-проект требует собственные game data и не включает их в release. Так же
  должны оставаться вне Git и Vita-пакета `Rangers.exe`, архивы, музыка,
  изображения и сохранения пользователя.
- MIT-лицензия FPC-проекта не распространяется на игровой код и сторонние
  исходники. До публикации нужно сохранить upstream notices и отдельно
  проверить лицензии FPC fork, OKGF, SDL2, codecs и каждого включённого
  компонента.

## Рекомендация на момент анализа (заменена)

1. Сохранить текущий decomp `main` как исходную исследовательскую копию.
   Отдельно получить релизную ветку `build-2025-10-13`, уже совпадающую с GOG
   exe, и сравнить её с FPC baseline `cd488c5`.
2. Использовать FPC-проект как платформенно-переносимую основу/референс, но
   не смешивать Vita-адаптации с веткой, чья цель — точное воспроизведение
   Windows exe.
3. До переноса игровых units выполнить отдельный ARM32 proof-of-concept:
   собрать FPC/RTL для Vita, слинковать минимальный SDL2 app и упаковать VPK.
   Если compiler fork/RTL не поддерживает Vita ARM32, это ранняя развилка:
   оценить добавление ARM32 target отдельно, прежде чем начинать массовую
   миграцию.
4. После compiler proof-of-concept по очереди принять startup/filesystem,
   renderer, input, audio и только затем полный игровой маршрут. Отдельно
   запланировать robot battles и видео.

**Оценка:** FPC существенно сокращает объём портирования game logic и даёт
проверенный desktop/mobile SDL design. Он не сокращает до нуля сложность
Vita toolchain: новый ARM32 target, linker/RTL, Vita startup и native input
bridge остаются основными техническими рисками.
