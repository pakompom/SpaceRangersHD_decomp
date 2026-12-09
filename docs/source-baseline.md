# Release source baseline (A1)

Статус: read-only анализ. Дата проверки: 2026-12-08. Ни один игровой файл не скопирован в Git, fixtures или отчёты.

## 1. Release ref и worktree

| Параметр | Значение |
| --- | --- |
| Авторитетный ref | `origin/build-2025-10-13` |
| Commit | `730bdf6e630ee21e764ed7a89e294ff3ea9c99af` (`Document Delphi reference-cell layout constraints [skip ci]`) |
| Рабочая копия | `/home/ing156/projects/SRHDW-release-2025-10-13` |
| Состояние | `detached HEAD`, `git status --porcelain` — пусто |
| Основной checkout | `/home/ing156/projects/SRHDW`, `main` = `e5317d0` (prerelease 2026-10-06), не переключался |
| Истории | `git merge-base main HEAD` для release ref возвращает 1: общие предки отсутствуют |

Команды:

```sh
git -C /home/ing156/projects/SRHDW rev-parse origin/build-2025-10-13
git -C /home/ing156/projects/SRHDW worktree add --detach \
  /home/ing156/projects/SRHDW-release-2025-10-13 origin/build-2025-10-13
git -C /home/ing156/projects/SRHDW-release-2025-10-13 rev-parse HEAD
git -C /home/ing156/projects/SRHDW-release-2025-10-13 status --porcelain
git -C /home/ing156/projects/SRHDW worktree list
git -C /home/ing156/projects/SRHDW-release-2025-10-13 merge-base main HEAD; echo $?   # 1
```

Повторный запуск `worktree add` с существующим путём не выполнялся: путь до создания отсутствовал; при повторе проверять `git -C <path> rev-parse HEAD` и `status --porcelain`, а не перезаписывать каталог.

## 2. Подтверждённые хеши

Корень данных — переменная `SRHD_GOG_ROOT`, зависимая от машины; в этой среде:

```sh
SRHD_GOG_ROOT="/mnt/c/Program Files (x86)/GOG Galaxy/Games/Space Rangers HD A War Apart"
sha256sum "$SRHD_GOG_ROOT/Rangers.exe" "$SRHD_GOG_ROOT/okgf.dll" \
  "$SRHD_GOG_ROOT/zlib.dll" "$SRHD_GOG_ROOT/MatrixGame.dll"
stat -c '%n %s' "$SRHD_GOG_ROOT/Rangers.exe" "$SRHD_GOG_ROOT/okgf.dll" \
  "$SRHD_GOG_ROOT/zlib.dll" "$SRHD_GOG_ROOT/MatrixGame.dll"
```

| Файл | Размер, B | SHA-256 (измерено) | Принадлежность |
| --- | ---: | --- | --- |
| `Rangers.exe` | 4 995 584 | `83300344af802bc51e64389c58f047e5afdf195c133048098be3881fae29ed98` | Release 2025-10-13; совпадает с README (`main`) и с `input_sha256` в `reference/` release worktree. Prerelease-хеш `e43a4b15…` (4 533 760 B) не совпадает |
| `okgf.dll` | 552 960 | `0ca91f482e1490bcf71da0672d1a72604a591f1b415dbc4c4f329f176eea5d55` | Release; совпадает с целевым хешем Space Rangers 2 HD в `port/cpp/third_party/okgf/README.md` (связь с реимплементацией — A6) |
| `zlib.dll` | 60 928 | `ac25f74b02842b7e67d0cd290bcab4ff315832e7a17969ab45f5b4d7b5c80ef5` | Release; системная DLL, не объект реимплементации |
| `MatrixGame.dll` | 1 545 216 | `dd05c3cc9d372448676d4d666a35e6f81e88ea49da7d911ede00c85b69b43c5b` | Release; системная DLL |

Публичные хеши находятся в `README.md` на `main`; в дереве `build-2025-10-13` файла `README.md` нет — сверку делать по хешу из `main` и по `reference/` release worktree.

## 3. Инвентарь релиза

Команды:

```sh
ls -l "$SRHD_GOG_ROOT/DATA"/*.pkg
ls -lR "$SRHD_GOG_ROOT/CFG" "$SRHD_GOG_ROOT/Mods"
cat "$SRHD_GOG_ROOT/Mods/ModCFG.txt"
```

### 3.1. `DATA/*.pkg` (базовые)

В установке фактически **20** файлов, все перечислены в GOG-манифесте `goggame-galaxyFileList.ini` как `F11–F35` (пропущенные номера соответствуют `.vdo`-файлам). Бриф A1 говорит про 19 базовых пакетов; расхождение в одном файле — `Sound.pkg` (48 553 456 B, внутренний идентификатор `SOUND`, обычный игровой звуковой пакет). Он учтён здесь как базовый, пока не доказано обратное; это расхождение зафиксировано в разделе 7.

| Пакет | Размер, B | Пакет | Размер, B |
| --- | ---: | --- | ---: |
| `scripts.pkg` | 153 632 | `voicesRus.pkg` | 4 493 828 |
| `russian.pkg` | 885 662 | `voicesEng.pkg` | 4 782 704 |
| `english.pkg` | 785 801 | `questsRus.pkg` | 3 890 240 |
| `questsEng.pkg` | 3 848 886 | `Sound.pkg` | 48 553 456 |
| `PQI.pkg` | 39 987 580 | `WSE.pkg` | 24 876 614 |
| `arcade.pkg` | 28 754 849 | `background.pkg` | 74 692 926 |
| `forms.pkg` | 189 030 655 | `items.pkg` | 72 559 655 |
| `ships.pkg` | 175 612 589 | `mainmenu.pkg` | 207 068 233 |
| `music.pkg` | 326 493 360 | `robots.pkg` | 232 546 988 |
| `common.pkg` | 307 754 405 | `locations.pkg` | 484 864 877 |

### 3.2. `CFG`, DLL, моды

| Файл / каталог | Размер, B | Статус |
| --- | ---: | --- |
| `CFG/Main.dat` | 96 526 | Базовая конфигурация |
| `CFG/CacheData.dat` | 49 951 | Базовый индекс кэша |
| `CFG/Eng/Lang.dat` | 867 016 | Базовая локализация |
| `CFG/Eng/robots.dat` | 73 363 | Базовая локализация |
| `CFG/Rus/Lang.dat` | 907 540 | Базовая локализация |
| `CFG/Rus/robots.dat` | 77 184 | Базовая локализация |
| `CFG.TXT`, `Changelog_{ENG,RUS}.txt`, `INSTALL*.TXT`, `help/`, `Manual{Eng,Rus}.exe` | — | Документация/инсталлятор, не игровые данные для порта |
| `zlib.dll`, `MatrixGame.dll`, `okgf.dll`, `libogg-0.dll`, `libvorbis-0.dll`, `libvorbisfile.dll`, `xvidcore.dll` | — | Системные DLL; `okgf.dll` — цель для A6 |
| `Mods/ModCFG.txt` | 13 | `CurrentMod=` (пусто): моды не активны |
| `Mods/Tweaks/**/*.pkg` | 12 пакетов | Только моды, не эталон: German (3), LeoDomikShipsUpdate15 (1), LeoDomikShipsUpdate30 (1), SR2LoadingScreen (3), SR2PQuestStyle (1), Spanish (3) |
| `Soundtrack/`, `goggame-*`, `unins000.*`, `support.ico`, `gog.ico`, `*.lnk` | — | Обвязка GOG, не игровые данные |

## 4. Соответствие «файл → build»

| Объект | Решение |
| --- | --- |
| `Rangers.exe` (4 995 584 B, `83300344…`) | Release `build-2025-10-13` / `730bdf6`; единственный эталонный исполняемый файл |
| `okgf.dll` (`0ca91f48…`) | Release; целевой хеш для реимплементации (A6) |
| `zlib.dll` (`ac25f74b…`), `MatrixGame.dll` (`dd05c3cc…`) | Release; включены в инвентарь, но не объекты восстановления |
| `DATA/*.pkg`, `CFG/**/*.dat` (корневые) | Базовые игровые данные release; читать только из `$SRHD_GOG_ROOT` |
| `Mods/Tweaks/**` | Модификации, не release-эталон; использовать только при задаче про моды |
| `.vdo`, `Soundtrack/`, GOG-сервисные файлы, мануалы | Не игровые данные для port/source анализа |
| `Rangers.exe` 4 533 760 B / `e43a4b15…` | Prerelease `main` (`e5317d0`), **не** эталон release |

## 5. Вопрос про `reference/*.json`

**Ответ: файлы `reference/` из основного checkout (`main`) нельзя использовать для release-сверки.** Проверено напрямую:

| Файл в `/home/ing156/projects/SRHDW/reference` | Поле | Значение |
| --- | --- | --- |
| `unit_ownership.json` | `input_sha256` | `e43a4b15503c705eebe2d8ce5778c2a2fb090db515a3fd86d319e5c5aa692ebf` |
| `library_matches.json` | `input_sha256` | `e43a4b15503c705eebe2d8ce5778c2a2fb090db515a3fd86d319e5c5aa692ebf` |
| `native_ranges.json` | `snapshot.sha256` (поля `input_sha256` нет) | `e43a4b15503c705eebe2d8ce5778c2a2fb090db515a3fd86d319e5c5aa692ebf` |
| `native_code_evidence.json` | `input_sha256` | `e43a4b15503c705eebe2d8ce5778c2a2fb090db515a3fd86d319e5c5aa692ebf` |

Ни в одном из четырёх файлов хеш `83300344…` не встречается. Все они описывают prerelease-исполняемый файл 4 533 760 B (2026-10-06), а не GOG-релиз 4 995 584 B. Адреса, VMT, startup-пары и границы нативного кода из этих файлов нельзя переносить на release без повторной проверки: истории `main` и `build-2025-10-13` не связаны merge-base. В `library_matches.json` поле `reference_sha256` = `86fa4e094fdad79ffd17fc47e627e2ece0c54e9e4ac511b279ae9b8382edffff` — это хеш внешней Delphi-программы сравнения (`reference_source: "Delphi library comparison program (not included)"`), а не хеш `Rangers.exe`; его тоже нельзя принимать за release-эталон.

Одновременно в **`reference/` release worktree** (тот же commit `730bdf6`) лежат другие файлы: у всех четырёх `input_sha256` / `snapshot.sha256` = `83300344af802bc51e64389c58f047e5afdf195c133048098be3881fae29ed98`. Это и есть доказательная база под release; её и следует читать для release-задач. Файлы двух ветвей не взаимозаменяемы (размеры и содержимое различаются, например `native_ranges.json`: 5 738 066 B на `main` против 5 385 052 B в release).

Команды проверки:

```sh
cd /home/ing156/projects/SRHDW
python3 -c "import json; print(json.load(open('reference/native_ranges.json'))['snapshot']['sha256'])"
grep -o 'e43a4b15[0-9a-f]*\|83300344[0-9a-f]*' reference/*.json | sort | uniq -c

cd /home/ing156/projects/SRHDW-release-2025-10-13
python3 -c "import json; print(json.load(open('reference/native_ranges.json'))['snapshot']['sha256'])"
grep -o 'e43a4b15[0-9a-f]*\|83300344[0-9a-f]*' reference/*.json | sort | uniq -c
```

Если для какой-то задачи нужны новые доказательства именно по release, их надо собрать против `Rangers.exe` с хешем `83300344…` (исходный executable читать из `$SRHD_GOG_ROOT`, не копируя его) и хранить в артефактах release-ветки; готовый набор уже присутствует в `reference/` release worktree. Записывать prerelease-выводы в release-документы запрещено.

## 6. Правило выбора source/data для агентов

1. Release-вопросы (2025-10-13, GOG/Steam) читать по `origin/build-2025-10-13` = `730bdf6…` через `/home/ing156/projects/SRHDW-release-2025-10-13`; prerelease-вопросы (2026-10-06) — по `main` = `e5317d0`. Не смешивать: merge-base отсутствует.
2. Эталон игровых данных — только каталог по `$SRHD_GOG_ROOT`, в этой среде `/mnt/c/Program Files (x86)/GOG Galaxy/Games/Space Rangers HD A War Apart`. Путь зависит от машины: в документах и коде фиксировать как `$SRHD_GOG_ROOT`, а не как константу репозитория; пути с пробелами всегда кавычить.
3. Перед использованием данных сверять `sha256sum "$SRHD_GOG_ROOT/Rangers.exe"` с `83300344…`. Файлы `Mods/Tweaks/**` и неактивный `Mods/ModCFG.txt` (`CurrentMod=` пусто) в базовый эталон не включать.
4. Для любого `reference/*.json` сначала проверить `input_sha256` (в `native_ranges.json` — `snapshot.sha256`) и сравнивать его с хешем выбранного build; несовпадение = файл не применим.
5. Доступ к GOG-данным — только чтение. Не копировать `.pkg`, `.dat`, `.dll`, `.exe`, `.gi` в репозиторий, worktree, fixtures, отчёты, сборки или VPK; не переключать `main`; не редактировать `source/`, `port/`, `README.md`, `.vscode/` и чужие docs.

## 7. Расхождения и блокеры

- Бриф A1 указывает 19 базовых `DATA/*.pkg`; фактически в `$SRHD_GOG_ROOT/DATA` и в GOG-манифесте 20 (дополнительный `Sound.pkg`). Для A5/A2 следует считать базовыми все 20, пока не будет доказано обратное; расхождение нужно подтвердить владельцу брифа.
- В `build-2025-10-13` нет `README.md`, поэтому публичные хеши README доступны только на `main`; это не блокирует сверку, так как хеш `Rangers.exe` подтверждён измерением.
- `rg` в текущем bash-окружении недоступен; в командах воспроизведения использованы `grep`/`python3`.
- Других блокеров нет: коммиты не создавались, основной checkout не менялся, игровые данные не копировались.
