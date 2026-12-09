# Бриф A1. Закрепить release source и версионное соответствие

- **Тип работы:** read-only анализ плюс отдельная рабочая копия.
- **Владелец:** source/baseline агент.
- **Выход:** `docs/source-baseline.md`; sibling worktree на `build-2025-10-13`, если целевой путь ещё не существует.
- **Зависимости:** нет. Можно выполнять параллельно с A2–A7.
- **Не путать с реализацией:** этот агент не пишет C++, не меняет Pascal `source/` и не переключает основной checkout.

## Входы

- Авторитетный ref: `origin/build-2025-10-13` = `730bdf6e630ee21e764ed7a89e294ff3ea9c99af`.
- Текущий checkout: `main` = `e5317d0` (prerelease 2026-10-06). Истории `main` и release **несвязанные** (нет merge-base), поэтому переносить выводы между ними нельзя без явной проверки.
- Корень лицензированных данных: переменная окружения `SRHD_GOG_ROOT` (в этой среде `/mnt/c/Program Files (x86)/GOG Galaxy/Games/Space Rangers HD A War Apart`). Только чтение.
- Публичные хеши в `README.md`: release `83300344af802bc51e64389c58f047e5afdf195c133048098be3881fae29ed98` (4 995 584 байта), prerelease `e43a4b15503c705eebe2d8ce5778c2a2fb090db515a3fd86d319e5c5aa692ebf` (4 533 760 байт).

## Что уже установлено (не перепроверять заново без причины)

- `Rangers.exe` из GOG-установки: размер 4 995 584, SHA-256 `83300344af802bc51e64389c58f047e5afdf195c133048098be3881fae29ed98` — совпадает с release `build-2025-10-13`. Команда: `sha256sum "$SRHD_GOG_ROOT/Rangers.exe"`.
- `okgf.dll`: SHA-256 `0ca91f482e1490bcf71da0672d1a72604a591f1b415dbc4c4f329f176eea5d55` — тот же хеш, что заявлен в README `pakompom/okgf` как целевой для Space Rangers 2 HD. Это связывает форматы DLL с реимплементацией (см. A6).
- Инвентарь: 20 базовых `DATA/*.pkg` (от `scripts.pkg` 153 632 B до `locations.pkg` 484 864 877 B; ранее в плане ошибочно указано 19 — пропущен `Sound.pkg` 48 553 456 B), `CFG/Main.dat` (96 526 B), `CFG/CacheData.dat` (49 951 B), `CFG/Eng/Lang.dat`, `CFG/Eng/robots.dat`, `CFG/Rus/Lang.dat`, `CFG/Rus/robots.dat`, `zlib.dll` (SHA-256 `ac25f74b02842b7e67d0cd290bcab4ff315832e7a17969ab45f5b4d7b5c80ef5`), `MatrixGame.dll` (SHA-256 `dd05c3cc9d372448676d4d666a35e6f81e88ea49da7d911ede00c85b69b43c5b`), `Mods/ModCFG.txt` (`CurrentMod=` — пусто), 12 мод-пакетов в `Mods/Tweaks/`.
- `reference/unit_ownership.json` содержит `"input_sha256": "e43a4b15..."`, то есть доказательная база `reference/` собрана под **prerelease**, а не под release ref. Это отдельный вопрос анализа, а не основание для сверки с GOG.

## Шаги

1. Создать отдельную рабочую копию, не трогая основной checkout:
   `git worktree add --detach <sibling-path> origin/build-2025-10-13` (путь sibling выбирается рядом с репозиторием; если уже существует — только проверить его состояние).
2. Зафиксировать commit id release worktree и подтвердить, что `git -C <sibling> status --porcelain` пуст.
3. Повторить проверку хеша `Rangers.exe` и записать точную команду воспроизведения.
4. Составить таблицу соответствия «executable / DLL / resource → build»: какие файлы GOG-установки относятся к релизу 2025-10-13, а какие — только к модам (`Mods/Tweaks/`) или не относятся к игровым данным.
5. Ответить на вопрос про `reference/*.json`: можно ли использовать их для release-сверки; если нет — сформулировать, какие доказательства нужно собрать заново и где.
6. Сформулировать правило выбора source/data для всех остальных агентов: какой ref читать, какой каталог данных считать эталоном, как обращаться с путями и хешами.

## Команды проверки

```sh
SRHD_GOG_ROOT="/mnt/c/Program Files (x86)/GOG Galaxy/Games/Space Rangers HD A War Apart"
sha256sum "$SRHD_GOG_ROOT/Rangers.exe" "$SRHD_GOG_ROOT/okgf.dll"
git rev-parse origin/build-2025-10-13
git worktree add --detach <sibling-path> origin/build-2025-10-13
git -C <sibling-path> status --porcelain
```

## Критерии готовности

Документ содержит commit id, проверяемые хеши, точные команды воспроизведения, инвентарь файлов релиза и правило выбора source/data. Ни один игровой файл не скопирован в Git, fixtures, отчёты или артефакты.

## Ограничения и блокеры

- Не переключать `main`, не копировать GOG-данные в worktree, не переписывать исходники.
- Путь к GOG-установке машино-зависимый: в документе фиксируется как `SRHD_GOG_ROOT`, а не как константа репозитория.

## Handoff

Вернуть: путь к созданному worktree, статус его чистоты, подтверждение хешей, решение по `reference/*.json` и итоговое правило выбора source/data.
