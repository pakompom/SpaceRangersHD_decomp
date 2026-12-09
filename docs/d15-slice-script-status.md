# Пакет D, шаг 12: скриптовый прогон в Vita-слайсе

Дата: 2026-12-09. Продолжение `docs/d14-script-host-status.md`.

## D15 — `ScriptHost` внутри `srhd_vita_slice`

Файлы: `port/cpp/tools/srhd_vita_slice.cpp`, `port/cpp/CMakeLists.txt`.

- CMake: `srhd_vita_slice` линкует `srhd_game_script_host`.
- Слайс после декодирования изображения создаёт `GalaxyRuntime`
  (seed 12345, random 6789, turn 10, star_count 2, war {1,2,3}), гоняет
  встроенный скрипт: рекурсивно-циклическая функция `AdvanceTurns(3)`
  (`for` + вызов host builtins внутри функции), `SetTurn(AdvanceTurns(3))`,
  `SetWarDelta(0..2, 5/-2/7)`, `SetRandomState(123456)`.
- После скрипта: `save()/load()` и сравнение `state_hash()`.
- Лог `ux0:data/srhd/srhd-slice.log` теперь содержит строку
  `script: turn %d war %d %d %d seed %u stars %u hash %u_%u roundtrip %d`
  (форматирование через 32-битные половины — newlib без `%llu`).

## Проверка Vita3K

Установка нового VPK (`-i`) и запуск (`-r SRHD00001`) через AppRun,
профиль `vita3k-wsl`. Журнал приложения:

```
running game script
script: turn 33 war 5 -2 7 seed 123456 stars 2 hash 0_3452828733 roundtrip 1
entering frame loop
exited cleanly
```

- `turn 33` = 3×(10+1): `GetTurn()` стабилен до `SetTurn` — ожидаемо.
- `roundtrip 1`: save/load не изменил состояние.
- perf-отчёт (60 кадров): frame p50/p95 16 664/16 798 мкс, gpu p50/p95
  1 196/4 277 мкс, heap peak 143 960 B — в пределах прежнего baseline C2.
- VPK: `70c89b771b11d3c38d82ce04f6db51decba267947586389e41e7abc167c7bc94`,
  `sha256sum -c` чистый; host `ctest` — 35/35 (не затронут).

## Ограничения

- Скрипт захардкожен в слайсе (нет выбора скрипта из UI/`.pkg`).
- `advance`-логика — демонстрация моста, не игровая логика раунда.
