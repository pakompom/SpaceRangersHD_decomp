# C2. Baseline производительности вертикального среза

Дата: 2026-12-08. Измерения проведены **только в Vita3K**; физической Vita и
фиксированных частот нет, поэтому это emulator-only baseline, а не сертифицированные
показатели устройства.

## Методика

- Vita3K `v0.2.1 4377-685b80a6`, SDL-фронтенд, OpenGL-бэкенд, прошивка 3.74/шрифты
  в профиле `local/vita-tools/vita3k-wsl/profile/`.
- VPK: `/tmp/srhd-vita-build/srhd_vita_slice.vpk`, SHA-256
  `1e0ab0a94520430de4a204a12ee99dc1a07e8c7fc5e4a10b9f7273213b46cb04`
  (текущий VPK в комплекте — `caa30e43…6d6d`, добавляет GPU-тайминг,
  скриптовый прогон, чтение `.scr` и прогон всех миссий в слайсе).
  В VPK — `eboot.bin` и четыре `shaders/srhd_*.gxp`; игровых данных нет.
- Реальный ресурс: `ux0:data/srhd/DATA/mainmenu.pkg` → `DATA/FormMain3/MicroText.gi`
  (4 737 B → 40×704 BGRA8888, FNV-1a совпал с host).
- Точка входа собирает метрики через `sceKernelGetProcessTimeWide()`:
  - `load_us` — от старта `main()` до первого кадра (открытие пакета, decode,
    GXM init, upload);
  - `decode_us` — время одного `decode_gi`;
  - `frame_*` — интервал между началами кадров;
  - `cpu_*` — время внутри `begin_frame + draw + end_frame`;
  - `gpu_*` — время от submit до `sceGxmNotificationWait()` на fragment notification;
  - `heap_*` — `mallinfo().uordblks` (текущее и пиковое за кадры);
  - `*_free_bytes` — `sceKernelGetFreeMemorySize()` после цикла.
- Автовыход после 600 кадров задаётся файлом-маркером
  `ux0:data/srhd/srhd-perf-frames.txt`   (env `SRHD_PERF_FRAMES` в гостевой процесс
  не проходит). Маркер и отчёты лежат в профиле эмулятора, не в репозитории.

Команда:

```sh
V=/home/ing156/projects/maxPayne2VitaPC/local/vita-tools/vita3k-wsl
export XDG_CONFIG_HOME="$V/profile/config" XDG_CACHE_HOME="$V/profile/cache"
export XDG_DATA_HOME="$V/profile/data" XDG_STATE_HOME="$V/profile/state"
export SDL_VIDEODRIVER=x11 DISPLAY=:0
printf '600\n' > "$V/profile/data/Vita3K/Vita3K/ux0/data/srhd/srhd-perf-frames.txt"
cd "$V/appimage-4377/squashfs-root"
./AppRun --frontend sdl -B OpenGL -l 2 /tmp/srhd-vita-build/srhd_vita_slice.vpk
```

Отчёты: `ux0:/data/srhd/srhd-slice-perf.txt` (сводка) и `srhd-slice-perf.csv`
(по кадру), журнал эмулятора `/tmp/opencode/vita3k-c2-final.log`.

## Результат (600 кадров, до GPU-инструмента)

| Метрика | Значение |
|---|---:|
| Загрузка до первого кадра | 110 599 мкс (~110.6 мс) |
| Decode одного `.gi` (холодный) | 4 688 мкс (~4.7 мс) |
| Кадров в прогоне | 600 |
| frame p50 / p95 | 16 668 / 16 780 мкс |
| cpu p50 / p95 | 16 656 / 16 765 мкс |
| frame min / max | 8 175 / 33 312 мкс |
| Средний frame / stdev | 16 680 / 771 мкс |
| Кадров >20 мс | 1 |
| heap used / peak | 155 144 / 158 800 байт |
| user / cdram / phycont free | 134 217 728 / 117 440 512 / 27 262 976 байт |
| Общее время прогона | 10 118 999 мкс (~10.12 с) |

Процентили считаются nearest-rank (`ceil(p*N)-1`) и проверены независимо по CSV:
p50/p95 = 16 668/16 781 мкс (первый кадр исключён при проверке), что совпадает
с отчётом в пределах 1 мкс.

Для сравнения: на хосте тот же decode в прогретом цикле — ~9 мкс на итерацию
(200 итераций, 1 997 мкс суммарно) против 4.7 мс холодного decode в эмуляторе.

### GPU-тайминг (60 кадров, текущий VPK)

| Метрика | Значение |
|---|---:|
| frame p50 / p95 | 16 665 / 16 713 мкс |
| cpu p50 / p95 | 804 / 2 892 мкс |
| gpu p50 / p95 | 789 / 2 876 мкс |
| heap used / peak | 141 672 / 145 320 байт |
| Load / decode | 488 181 / 3 332 мкс |

Прогон с `.scr`-прогоном (D16), прогон кода миссионного/диалогового
скрипта (D17), кодов состояний (D18), всех семи миссий `MS_*.scr` (D21),
модели объектов с полным прогоном миссий (D22), семейства `Array*` (D23),
слоя предметов (D24), контейнеров корабля (D25) и планеты/магазина/хранилища
(D26) дают те же frame-процентили,
что и без них: чтение контейнеров и ~1 100 вызовов движка не видны в кадрах.
`load_us` растёт
(488 181 против 294 305 мкс) — это цена декодирования 40 контейнеров и
прогона миссий до первого кадра.

Первые два кадра — прогрев (GPU 28 576/80 050 мкс); после исключения
медианное GPU-время стабильно около 0.87 мс. `verify_vita_run.py` на этих логах
возвращает `PASS` и печатает `gpu_p50_us`/`gpu_p95_us`.

## Оговорки

- Время — ProcessTime гостевого процесса в эмуляции, то есть время хоста;
  это не тайминг ARM32 и не данные о частотах Vita.
- В прогоне без GPU-тайминга метрика `cpu_*` включала ожидание в `end_frame`
  (очередь дисплея/vblank) и почти равнялась интервалу кадра. После добавления
  `sceGxmNotificationWait` `cpu_*` измеряет submit + ожидание GPU, а оставшаяся
  часть 16.6 мс — vblank/display queue вне измеряемого участка.
- GPU-время теперь измеряется через fragment notification region `SceGxm`, но
  в Vita3K оно отражает время эмуляции хоста, а не ARM/GPU Vita. На физической
  Vita метод применим, но значения нужно перемерить.
- min/max и единственный кадр >20 мс относятся к прогревому началу
  (компиляция/кеширование шейдеров Vita3K).
- `heap_*` — `mallinfo()`, не пик физической памяти Vita; free sizes фиксируются
  в конце прогона.

## Что дальше

Повторить замер на физической Vita с зафиксированными firmware/частотами
(GPU-тайминг через notification region уже реализован), измерить audio underruns
и стабильность длинного прогона, затем считать C2 принятым.
