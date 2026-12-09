# Бриф A7. Зафиксировать атрибуцию и лицензию MP2-кода

- **Тип работы:** документальная фиксация, техническая проверка соответствия.
- **Владелец:** integration/licensing агент.
- **Выход:** запись о Max Payne 2 для `docs/third-party.md` (файл ведёт интегратор, не редактировать параллельно с A6), запись в `NOTICE.md`, при необходимости уточнение `LICENSE`.
- **Зависимости:** A3 (список файлов и MP2-специфичных правок).
- **Не делать:** не менять и не очищать worktree MP2; не копировать туда изменения; не переносить в SRHDW игровые ресурсы, `.gxp` и сцены MP2.

## Входы

- `/home/ing156/projects/maxPayne2VitaPC`: ветка `t017-main-core-cpu`, HEAD `98ef8a6`, worktree dirty (798 записей). Для трёх файлов зафиксированы расхождения с HEAD: `gxm_common.c` (+8/−3), `gxm_common.h` (+1/−1), `main_gxm.c` (+306/−9); blob-хеши HEAD: `cbd8b71…`, `a62f542…`, `c836eac…`; blob-хеши прочитанных версий в worktree: `7cd8129…`, `4d4f223…`, `755b3a6…`.
- Решение владельца MP2-кода (ing156, 2026-12-08): адаптированные файлы `platform/vita` передаются в SRHDW под **MIT**, с обязательной атрибуцией исходного проекта, commit'а и перечня изменений.
- `LICENSE` SRHDW покрывает `toolchain/`, `tests/`, `docs/`, `.github/` и перечисленные root-файлы; `NOTICE.md` сейчас исключает `source/`, `reference/` и сторонние материалы. Для кода в `port/cpp/` нужна явная запись, иначе MIT-передача не покрыта.

## Что уже установлено

- В MP2 нет `LICENSE`, `COPYING` или `NOTICE`; `README.md`/`AGENTS.md` не содержат лицензии; единственное лицензионное заявление в дереве — MIT для `src/assets/NOTICE` (только `hospital.py`, `Tatsh/dade ldb2.py`). Значит, перенос без явного разрешения был бы нарушением правила 6 плана — разрешение получено.
- Минимальный набор для адаптации (из A3): `platform/vita/gxm_common.h`, `gxm_common.c`, `tex_gpu.h`, `tex_gpu.c`, при необходимости `shaders/clear_v.cg`, `clear_f.cg` и build-glue из `platform/vita/CMakeLists.txt:35-122,135-143,145-152`.
- Каждый файл содержит MP2-специфику, которую нужно вырезать: `MP2_` имена и константы, 960×544/triple buffer, A5 ring, GPU poller, half-res mirror/reflection/offscreen, `count_pixels`, захардкоженные `app0:shaders/*.gxp`, attribute/uniform контракт, MP2T-контейнер в `tex_gpu.c`, MP2- named stats. Полный список — в `docs/agent-briefs/A3-gxm-audit.md`.

## Шаги

1. Получить от A3 точный список файлов, которые реально переносятся в `port/cpp/` (не «все, что есть»).
2. Для каждого файла записать в `docs/third-party.md`: исходный путь в MP2, commit `98ef8a6`, blob-хеш использованной версии (учитывая dirty worktree), объём и характер изменений, заменённые MP2-специфичные допущения.
3. Добавить в `NOTICE.md` явную запись: источник, commit, лицензию MIT, разрешение владельца от 2026-12-08, указание, что игровые ресурсы MP2 и `.gxp` не переносятся.
4. Если текущая формулировка `LICENSE` не покрывает `port/cpp/`, предложить минимальную правку (не менять лицензии для `source/`, `reference/` и сторонних материалов).
5. Отдельной строкой зафиксировать, что `psp2cgc.exe` — проприетарный инструмент Sony: он используется как внешний tool и не распространяется с SRHDW (связано с A3).
6. Сверить, что ни `port/cpp/`, ни `docs/third-party.md` не содержат лицензионных игровых данных или кода MP2 scene/game/modules.

## Команды проверки

```sh
git -C /home/ing156/projects/maxPayne2VitaPC log --oneline -1
git -C /home/ing156/projects/maxPayne2VitaPC status --porcelain | wc -l
git -C /home/ing156/projects/maxPayne2VitaPC diff --stat HEAD -- platform/vita/gxm_common.c platform/vita/gxm_common.h platform/vita/main_gxm.c
git -C /home/ing156/projects/maxPayne2VitaPC rev-parse HEAD:platform/vita/gxm_common.c
git diff --check
```

## Критерии готовности

`docs/third-party.md` содержат полный реестр: okgf (A6), MP2 (этот бриф), psp2cgc как внешний инструмент; `NOTICE.md` даёт явное MIT-разрешение на адаптированные файлы `platform/vita` с атрибуцией commit'а и даты; формулировка `LICENSE` согласована. Нет случайных изменений в MP2 или `source/`.

## Ограничения и блокеры

- Соседний проект read-only, включая его `.git`.
- Атрибуция обязательна до фактического переноса всех файлов GXM-адаптации в `port/cpp/`.
- Не путать с A6: okgf — другой источник, другая лицензия (MIT upstream + BSD-3 softfloat).

## Handoff

Вернуть: таблицу «исходный файл MP2 → целевой файл в port/cpp → commit/blob → изменения → лицензия», текст новой записи в `NOTICE.md`, предложение по `LICENSE` и подтверждение, что игровые данные/`.gxp` не попали в SRHDW.
