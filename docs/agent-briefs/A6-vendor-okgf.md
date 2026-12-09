# Бриф A6. Вендорить okgf в `port/cpp/third_party`

- **Тип работы:** интеграция стороннего MIT-кода и техническая проверка.
- **Владелец:** third-party/assets агент.
- **Файлы владельца:** `port/cpp/third_party/okgf/**`; запись об okgf передаётся интегратору, который ведёт `docs/third-party.md` (не редактировать файл параллельно с A7).
- **Зависимости:** A1 (подтверждение хеша DLL).
- **Не делать:** не менять `port/cpp/CMakeLists.txt`, не менять Pascal `source/`, не копировать `okgf.dll` из GOG-установки в репозиторий.

## Входы

- Upstream: `https://github.com/pakompom/okgf` — C11-реимплементация `okgf.dll` для Space Rangers HD и SR1. Лицензия MIT; `vendor/softfloat` — BSD 3-Clause.
- Подтверждённая цель: `okgf.dll` из `$SRHD_GOG_ROOT` имеет SHA-256 `0ca91f482e1490bcf71da0672d1a72604a591f1b415dbc4c4f329f176eea5d55` — ровно хеш, заявленный в README okgf для HD-сборки. Значение `OKGF_GAME_RELEASE=SRHD` (по умолчанию).
- Сборка upstream: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`, библиотека `okgf`; static — `-DBUILD_SHARED_LIBS=OFF`; math backend `NATIVE` (по умолчанию), `COMPATIBLE`, `EXACT` (требует x87/x86).

## Что уже установлено

- README okgf: реализованы функции, используемые последней HD-сборкой, и все 119 импортов SR1; AVI playback и zlib exports вне scope.
- Комментарии исходников используют виртуальные адреса image base `0x10000000`; неописанные адреса относятся к HD DLL.
- В Pascal (A2) форматы `.gi` 1/2/3/5/6 делегируются в `okgf.dll`: `OKGR_TransBuf_Draw_RGBA`, `OKGR_AlphaBuf_Draw_RGBA`, `OKGR_TransAlphaBuf_Draw_RGBA`, `OKGR_AlphaIndexed_Draw_RGBA`, `OKGR_AlphaIndexed_AlphaDraw_RGBA`, `OKGR_F5_DrawRGBA`, `OKGR_F6_DrawRGBA` и 16-bit variants. Это и есть требуемый от okgf контракт для B1.
- VitaSDK содержит `arm-vita-eabi/include/{zlib.h,zconf.h}`, `lib/libz.a` (zlib 1.3.2); GXM — `psp2/gxm.h`. Наличие libpng/libjpeg под Vita отдельно не подтверждено — это главный риск сборки полного okgf на ARM32.

## Шаги

1. Клонировать upstream в `port/cpp/third_party/okgf/`, зафиксировать точный commit и записать его в `docs/third-party.md` вместе с URL, хешем целевого DLL и лицензиями (MIT + BSD-3 для softfloat). Сохранить `LICENSE` и `vendor/softfloat/COPYING.txt` без изменений.
2. Выполнить host-сборку по инструкции upstream и smoke-проверку на синтетическом буфере (без игровых данных): подтвердить, что нужные `OKGR_*`/`OKGF_*` entry points присутствуют и работают.
3. Составить карту «формат `.gi` → функция okgf → исходный файл/строка» для форматов 1/2/3/5/6 и передать её в A2/B1.
4. Проверить сборку под Vita (`arm-vita-eabi-gcc`/`g++`). Если libpng/libjpeg недоступны: собрать минимальный сабсет только с буферными декодерами `.gi` (без PNG/JPEG/AVI) и явно документировать, что полный okgf на Vita не собран, перечислив исключённые функции. Не удалять upstream-файлы молча.
5. Для ARM выбрать math backend `NATIVE` или `COMPATIBLE` (x87-`EXACT` неприменим); зафиксировать выбранный режим и известные численные расхождения.
6. Передать интегратору точный список target'ов/define'ов/путей, которые нужно зарегистрировать в `port/cpp/CMakeLists.txt` — сам файл не трогать.

## Команды проверки

```sh
cmake -S port/cpp/third_party/okgf -B /tmp/srhd-okgf-build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DOKGF_GAME_RELEASE=SRHD -DOKGF_MATH_BACKEND=COMPATIBLE
cmake --build /tmp/srhd-okgf-build
sha256sum "$SRHD_GOG_ROOT/okgf.dll"
git -C port/cpp/third_party/okgf rev-parse HEAD
arm-vita-eabi-gcc --version
```

## Критерии готовности

В `port/cpp/third_party/okgf/` лежит зафиксированный upstream commit с сохранёнными лицензиями; `docs/third-party.md` содержит URL, commit, хеш целевого DLL, лицензии и ограничения; host-сборка и smoke проходят; есть либо Vita-сборка, либо документированный блокер с сабсетом; карта функций для форматов 1/2/3/5/6 передана в A2.

## Ограничения и блокеры

- `psp2cgc` и `okgf.dll` не вендорятся: первый — проприетарный инструмент Sony (A3), второй — лицензионный бинарник игры.
- Прямое копирование кода из MP2 сюда не относится — он оформляется отдельно в A7.
- Сторонний код не должен попадать в VPK как отдельные игровые данные; толькоstatic library в составе приложения.

## Handoff

Вернуть: commit upstream, результаты host/Vita сборки, список включённых/исключённых функций, выбранный math backend, карту форматов на entry points, запись в `docs/third-party.md`.
