# Baseline и результаты фаз 1–3c

Дата: 2026-12-05/07. Хост: AMD Ryzen 9 5950X, в контейнере `nproc=6`.
Все замеры — в worktree `/root/mandexplorer-perf`; живой рендер
(`PID 100642`, part 1) на время приёмочных замеров заморожен через cgroup
freezer (`cgroup.freeze=1`), после — разморожен. Часть ранних быстрых
прогонов делалась без заморозки; это отмечено отдельно. 2026-12-05 part 1
закрыт на 3246 кадрах, part 2 идёт на `a_p3c_resume` (см. «Resume/splice»).

Headless-замеры выполнялись с `SDL_VIDEODRIVER=dummy` и
`SDL_AUDIODRIVER=dummy`. Без dummy SDL/llvmpipe создаёт окно 640×480
вместо запрошенных `-w/-h`; PPM получается другого размера (с
несогласованным заголовком), а полный N на 8×4 не укладывается в 10 минут
вместо 7.5 с. Поэтому все сравнения и тайминги — только с dummy.

## Бинарники

| Бинарник | Сборка | SHA-256 |
|---|---|---|
| `a_base` | `gcc -std=c11 -O3 -pthread` (HEAD `92342ec`) | `381e65d3b930fc8664909d40456b7ca14194b0146ffb361aa841018955f80410` |
| `a_p1` | + `-march=native -mtune=native -flto -ffp-contract=off -fno-math-errno` | `4987337876f8ad626033a1c6e4400a50804dc917b0c15f3e7b31bcebd6fbbcd0` |
| `a_p23` | фазы 1 + 2 (тайлы/row-major) + 3 (hot loop) + счётчики | `d8886fb2f0a92116f1a12ef14b07236c5a156d2d767933b22dc1fd52935be8ce` |
| `a_basep` | `a_base` + диагностика `MANDEX_PROGRESS`/`MANDEX_SS` | `73264430455363eb993974f5ebaef758d0dae9e06d5b1000e8463ecf599021bd` |
| `a_p23p` | `a_p23` + диагностика `MANDEX_PROGRESS`/`MANDEX_SS` | `e706206c91951d2b82e3da1d925035b259f3c08483883ca31080f3bbfc2652d3` |
| `a_p3c` | `a_p23p` + 3c: BLA `struct h` без libm | `11fabdc21bba97759479e277fb8ed189daa1186842c9e6d8fe73062254b53cfa` |
| `a_p3c_resume` | `a_p3c` + `MANDEX_VIDEO_START`/`MANDEX_VIDEO_TRACE` | `39526b7d40dfd7b4888f65d1b86abf290512cd8c9a98f31a5414f735b77c22ee` |
| `a_p3c_resume12` | `a_p3c_resume` + `MANDEX_ITER_CAP` (express part 3) | `58916aa6244dd8183280004be440a091c4d1babc55c530550a2b9bc209365919` |
| `a_spec` | экспериментальный BLA-only цикл (3b, отклонён) | `2b218605756995423c4bd6ebd36c1f8ef734641ce56747de01ba5029a4417ce1` |

`a_p23` собран с `MANDEX_RENDER_STATS`/`MANDEX_BLA_STATS`; при выключенных
переменных счётчики не работают.

`a_basep`/`a_p23p` — бинарники, на которых сняты A/B-числа фаз 1–3.
`a_p3c` — текущий исходник с 3c; PPM не меняется (full N 96×54
`5d256f1d…`). После замеров в диагностический `fprintf` добавлено только
приведение `n_tiles()` к `usize`; на PPM оно не влияет.
`a_p3c_resume` — тот же `a_p3c` плюс `MANDEX_VIDEO_START`; при `start=0`
4-кадровый видео-тест даёт прежние SHA, то есть поведение по умолчанию не
меняется. Именно он работал на part 2.
`a_p3c_resume12` — `a_p3c_resume` плюс жёсткий `MANDEX_ITER_CAP`; PPM
`vid_target` (4 кадра) совпал с `a_p3c_resume` побитово, то есть при
выключенном cap поведение не меняется. Он работает на part 3.

## Сцены

| Имя | Файл | Ширина | N | escape/guard референса |
|---|---|---:|---:|---|
| `bench_shallow` | `default.sce` | 8 | 1024 | — |
| `bench_bla` | `/tmp/opencode/bench_bla.sce` | `1e-12` | 32768 | escape 0, guard 1792 |
| `bench_good_200k` | `/tmp/opencode/bench_3196_n200000.sce` | `3.12034539679665254e-25` | 200000 | escape 0, guard 8604 |
| `bench_good_full` | `/tmp/opencode/bench_3196.sce` | `3.12034539679665254e-25` | 16777216 | escape 0, guard 8604 |

`bench_bla` получен из `20261121_145724.sce` заменой ширины на `1e-12` и
`iter_max` на `32768`; `bench_good_200k`/`bench_good_full` — из
восстановленного кадра 3196. Во всех запусках:
`MANDEX_PERIOD_TOL=0 MANDEX_NO_AUTO=1 MANDEX_ORBIT_FIXED=1` и
`MANDEX_DUMP_ONCE=1`. Быстрые прогоны — `96×54`; приёмочные медианы —
`320×180`; полный N — `8×4`. Везде `--no-gpu --palette palettes/big.pal`.

## Результаты, 96×54

| Сцена | `a_base` | `a_p1` | `a_p23` | SHA-256 PPM |
|---|---:|---:|---:|---|
| `bench_shallow` | 0.63 s | 0.45 s | 0.55 s | `358e8a63…` совпал |
| `bench_bla` | 32.3 s | 33.9 s (28.3 s) | 21.0 s | `28647529…` совпал |
| `bench_good_200k` | 57.0 s | 46.8 s (51.2 s) | 44.7 s | `9a7bf206…` совпал |

В скобках — повторный прогон, разброс на этой машине заметный (частота/фон).
Это одиночные замеры для быстрой проверки; приёмочные числа — медианы
320×180 ниже. SHA в этой таблице пересняты 2026-12-05; ранние
`767bb5b7…`/`0ace70bc…`/`d1d5b7ea…` относились к другой сборке/снимку
сцены и не воспроизводятся.

Полные SHA:

```
bench_shallow   358e8a63b9dfea93b18598ff52f1789186c906b9724bd40c65c1d9a1eb95fbd5
bench_bla       28647529b1ff44b819eafeafaa0dcffe6bb8e7fed5f1ec9ba310588bf896b947
bench_good_200k 9a7bf206d853df9275a3ad9c4b3160920c1b865c0274cc12c75244ab58ce3d7c
```

## Медианы, 320×180

По 3 прогона на бинарник, `SDL_VIDEODRIVER=dummy`, BLA включён,
`MANDEX_PERIOD_TOL=0 MANDEX_NO_AUTO=1 MANDEX_ORBIT_FIXED=1`.
Wall-clock, секунды; в скобках — все три замера.

| Сцена | `a_base` | `a_p1` | `a_p23` | Ускорение `a_p23`/`a_base` |
|---|---:|---:|---:|---:|
| `bench_bla` | 2.757 (2.697, 2.896, 2.757) | 2.377 (2.377, 2.457, 2.301) | 1.580 (1.580, 1.561, 1.585) | **1.75×** |
| `bench_good_200k` | 3.713 (3.713, 3.721, 3.628) | 3.685 (3.685, 3.684, 3.784) | 3.498 (3.565, 3.498, 3.412) | **1.06×** |

PPM всех девяти прогонов каждой сцены побитово совпали:
`bench_bla` — `23b6a33ef02daa17aae5e06f778a38019c8a768597bfc6e061ecc19888d540e1`,
`bench_good_200k` — `6b7596a2c4d429fd8bb66ee7e132ce67c9213009d4b16c264a05046e2a3be16c`.

`bench_bla` — это BLA-активный глубокий кадр с `N=32768`; здесь фаза 3
даёт 1.50× поверх фазы 1 и 1.75× над базой. `bench_good_200k` при `N=200000`
на 320×180 упирается в генерацию референса и построение BLA, поэтому
пиксельный выигрыш фазы 3 почти не виден (1.06×). На живом рендере
1920×1080 с SSAA 2×2 пиксельная часть доминирует сильнее, поэтому
ориентир для кадра — ближе к `bench_bla`, а не к `bench_good_200k`.

## Чистый A/B реального кадра (1920×1080, SSAA 2×2, полный N)

Сцена `/tmp/opencode/bench_3196.sce` (кадр 3196, ширина
`3.12034539679665254e-25`, `iter_max = 16 777 216`). Запуск:
`-w 1920 -h 1080 --no-gpu --palette palettes/big.pal`,
`MANDEX_SS=2 MANDEX_PERIOD_TOL=0 MANDEX_NO_AUTO=1
MANDEX_ORBIT_FIXED=1 MANDEX_PROGRESS=1`, `timeout -s INT 90`.
Live-рендер `100642` (part 1, исторический PID) заморожен на время обоих
прогонов, после разморожен.
Считаются завершённые элементы `render_items_done` (пиксели; SSAA-сэмплы
внутри элемента).

Фаза 3 (старое окружение, ~4.4 доступных ядра):

| Бинарник | Элементов за 90 с | wall, s | user, s | Элементов/CPU-с |
|---|---:|---:|---:|---:|
| `a_basep` | 2446 | 90.221 | 370.342 | 6.60 |
| `a_p23p` | 2924 | 90.197 | 395.235 | 7.40 |

Отношение по элементам — **1.195×**; по CPU-времени на элемент — **1.12×**.
`a_basep`/`a_p23p` — те же исходники с диагностикой `MANDEX_PROGRESS` и
`MANDEX_SS`; PPM-идентичность проверена отдельно (96×54, `bench_bla`:
`28647529…` у обоих). Это и есть реальный ориентир для фазы 3 на кадре
3196, а не 320×180-синтетика.

Фаза 3c, два чередующихся прогона, то же окружение, ~5.6 доступных ядра
(сессия без `cpu.max`; live-рендер в отдельном cgroup заморожен):

| Бинарник | Элементов за 90 с | wall, s | user, s | Элементов/CPU-с | CPU на элемент |
|---|---:|---:|---:|---:|---:|
| `a_p23p` | 3700 / 3738 | 90.171 / 90.202 | 503.352 / 503.189 | 7.35 / 7.43 | ~136 ms |
| `a_p3c` | 7342 / 7276 | 90.177 / 90.169 | 515.767 / 510.325 | 14.23 / 14.26 | ~70 ms |

По элементам — **1.98× / 1.95×**, по CPU на элемент — **1.93×**.
Абсолютные элементы за 90 с между таблицами сравнивать нельзя (разное
число доступных ядер); отношения внутри каждой таблицы и CPU на элемент —
можно. Поэтому старые 2924 и новые 3700 у `a_p23p` не противоречат друг
другу.

## Масштабирование по CPU

Тот же кадр, `a_p23p`, по 65 с, `taskset -c 0-1/0-3/0-5`, live-рендер
заморожен. В таблице — элементы и суммарное CPU-время:

| CPU | Элементов за 65 с | user, s | Ускорение к 2 CPU |
|---:|---:|---:|---:|
| 2 | 1002 | 128.034 | — |
| 4 | 1873 | 245.077 | 1.87× |
| 6 | 2694 | 361.418 | 2.69× |

4→6 даёт 1.44×, эффективность на ядро падает мягко (501 → 468 → 449
элементов/ядро). Пиксельный цикл масштабируется, но счётчики фазы 3c на
32×18 full N показали, что BLA скипает ~99% итераций: plain-loop, который
хотела ускорять фаза 5, составляет ~1%. Поэтому AVX2 по SSAA-сэмплам не
внедряется (даже идеальные 4× дают ~1.01×), а выигрыш дала 3c.

## Квота CPU live-рендера

Part 1 (исторический `PID 100642`) жил в cgroup
`/sys/fs/cgroup$(awk -F: '$1=="0"{print $3}' /proc/100642/cgroup)`.
`cpu.max` был `200000 100000` (2 CPU), поднят до `500000 100000` (5 CPU).
Замеры part 1:

| Режим | CPU | `nr_throttled` за 5 с | Примечание |
|---|---:|---:|---|
| без квоты | ~5.71 | — | хост 6 CPU, ~97% idle |
| 5 CPU | ~5.01 | 50 периодов / 5 с | рендер сразу упёрся в квоту |

Это операционная настройка, не изменение кода или параметров рендера.
Part 2 запущен так же на 5 CPU, но через systemd-scope:

```bash
unit=zrender2-render.scope
systemctl show "$unit" -p CPUQuotaPerSecUSec   # CPUQuotaPerSecUSec=5s
cg=$(systemctl show -p ControlGroup --value "$unit")
p="/sys/fs/cgroup$cg"
cat "$p/cpu.max"                                # 500000 100000
grep -E 'nr_throttled|throttled_usec' "$p/cpu.stat"
grep frozen "$p/cgroup.events"                  # после замеров frozen 0
```

## Фаза 3b: специализированный BLA-only цикл — отклонена

`a_spec` — отдельный BLA-only цикл (без MPA/PA/period), 5 чередующихся
прогонов на бинарник, 320×180, BLA on. PPM совпал с `a_p23`.

| Сцена | `a_p23`, медиана wall/user | `a_spec`, медиана wall/user | Ускорение |
|---|---:|---:|---:|
| `bench_bla` | 1.576 s / 7.306 s | 1.513 s / 7.112 s | 1.04× / 1.03× |
| `bench_good_200k` | 3.376 s / 16.807 s | 3.206 s / 16.197 s | 1.05× / 1.04× |

Выигрыш 3–5% не окупает дублирование ~250–300 строк горячего цикла.
**Не внедрять.**

## Фаза 3c: BLA-нормализация без libm — внедрена

Счётчики на `bench_3196` (32×18, `MANDEX_SS=2`, полный N,
`MANDEX_BLA_STATS=1`): 132 433 440 вызовов `bla_try_skip`, 121 884 891
попадание (92.0%), 26 924 696 224 пропущенных итерации (в среднем 221 на
попадание). BLA on/off: 17.066 s / 75.087 user против 36.290 s / 201.794
user. То есть plain-loop — около 1% итераций, а полином `struct h`
выполняется 122M раз и раньше делал ~17 `frexp` + ~22 `ldexp` + ~17 `fmax`
на попадание.

`hnorm()` переписан на битовое построение экспоненты и масштаба
(`exp_field`, `(2045 - exp_field) << 52`), `hadd()` — на `hpow2(d)` при
`|d| <= 80`, `fmax` заменён сравнением с NaN-guard. Субнормальные `m` и
верхние бинады оставлены на `frexp`/`ldexp`; арифметика бит-в-бит.

PPM совпал с `a_p23p` во всех проверках:

```
bench_bla       96×54  28647529…      320×180  23b6a33e…
bench_good_200k 96×54  9a7bf206…      320×180  6b7596a2…
default.sce     96×54  358e8a63…
full N 8×4      BLA on ace0b93c…     BLA off  677127aa…
flat=0 32×18    bench_bla 045ba12e…  good     00114675…
flat default    bench_good_200k 32×18  81a7da58…
full N 96×54    5d256f1d63db519c1db0a032ecd7423d14201553e009311fb1e82d5fbd836f0c
видео 4 кадра   a4121cb0… 0acaeecf… 02f1a24f… eb00ae33…
```

Скорость (тот же кадр; на 32×18/96×54 входит фиксированная генерация
референса ~6 s, поэтому пиксельное ускорение выше):

| Сцена | `a_p23p` | `a_p3c` | Ускорение |
|---|---:|---:|---:|
| `bench_3196`, 32×18, full N | 17.9 s | 13.0 s | 1.38× |
| `bench_3196`, 96×54, full N | 114.8 s | 80.8 s | 1.42× |
| `bench_good_200k`, 320×180 | 3.14 s | 2.12 s | 1.48× |
| `bench_bla`, 320×180 | 1.53 s | 1.43 s | 1.07× |
| реальный кадр 1920×1080, 90 s | 3700 элементов | 7342 | 1.97× |

## PGO (фаза 1, опционально)

PGO не входит в обычную сборку: нужен отдельный инструментальный бинарник и
тренировочный прогон. В Makefile добавлены цели `pgo-gen` и `pgo-use`
(`PGO_DIR`, по умолчанию `/tmp/mandex-pgo`):

```bash
make pgo-gen PGO_DIR=/tmp/mandex-pgo
# тренировка: те же сцены, что в замерах, с ./a
make pgo-use PGO_DIR=/tmp/mandex-pgo
```

Тренировочный корпус: `default.sce` 320×180, `bench_bla` 320×180,
`bench_good_200k` 320×180, `bench_good_full` 8×4 (полный N) и видео
4 кадра 160×90. Инструментальная сборка с `-fprofile-update=atomic`
замедляется в 10–30× (атомарные счётчики в горячем цикле), поэтому
тренировка занимает ~2 минуты; на итоговый профиль это не влияет.

A/B, 5 чередующихся прогонов, 320×180, dummy, BLA on. В таблице —
медианы; `user` — суммарное CPU-время, оно устойчивее к нагрузке хоста.

| Сцена | Бинарник | wall, s | user, s | wall | CPU |
|---|---|---:|---:|---:|---:|
| `bench_bla` | `a_p23` | 2.912 | 7.016 | — | — |
| `bench_bla` | `a_pgo` | 2.772 | 6.692 | 1.05× | 1.05× |
| `bench_good_200k` | `a_p23` | 3.953 | 17.142 | — | — |
| `bench_good_200k` | `a_pgo` | 3.325 | 15.469 | 1.19× | 1.11× |

Wall-времена в этом прогоне выше прошлых медиан: на хосте был load average
~20 при `nproc=6`, поэтому сравнивать `a_pgo` с `a_p23` можно только внутри
этой таблицы. По CPU-времени PGO даёт ~5% на `bench_bla` и ~11% на
`bench_good_200k`.

Побитовая идентичность PGO проверена: все 10 PPM каждой сцены совпали
(`23b6a33e…`, `6b7596a2…`), полный N 8×4 — `ace0b93c…`, shallow 96×54 —
`358e8a63…`, видео 4 кадра — все четыре SHA совпали. PGO меняет только
кодогенерацию, не арифметику.

Экспериментальный `a_pgo` (профиль в `/tmp/opencode/pgo`) имел SHA-256
`d2b6fafdb24f1ed723aba02c9352c81fba16444c5c077eb3487e3b47bfba1f0a`;
при другом тренировочном корпусе SHA будет другим, поэтому приёмка — по PPM,
а не по SHA бинарника.

## Полный N (16 777 216)

Полный N проверен на `bench_good_full` при `8×4` (32 пикселя) с dummy
драйвером. Этого достаточно: генерация референса проходит все 16.7M
итераций, а пиксели идут через тот же `mandelbrot()`/BLA-путь, что и в
живом рендере. Попытка 32×18 без dummy не уложилась в 900 с: SDL/llvmpipe
подменил размер окна на 640×480, и рендер шёл не в 32×18. После перехода
на dummy 8×4 считается за 3–8 с.

| Режим | Бинарник | wall | user | sys | PPM SHA-256 |
|---|---|---:|---:|---:|---|
| BLA on (рабочий) | `a_base` | 7.532 | 14.208 | 0.415 | `ace0b93c…` |
| BLA on (рабочий) | `a_p23` | 7.301 | 13.820 | 0.300 | `ace0b93c…` |
| `MANDEX_BLA=0` | `a_base` | 3.723 | 11.177 | 0.072 | `677127aa…` |
| `MANDEX_BLA=0` | `a_p23` | 3.003 | 7.263 | 0.064 | `677127aa…` |

Полные SHA:

```
BLA on   ace0b93c3e125bc987f871afe438c11acafb6d04a02006ef738adaddda5d00d6
BLA off  677127aa13722a468ec850b40be32f2381ef62154b085cfaab4ecdc9a3b1fcb6
```

BLA on и BLA off дают разные PPM (BLA — приближение с бюджетом 2^-16),
но внутри каждого режима `a_base` и `a_p23` совпадают побитово. Это и
есть проверка, что фазы 2–3 не меняют ни один пиксель на полном N.
Дополнительно на 96×54 (`MANDEX_SS=2`) `a_p23p` и `a_p3c` дают одинаковый
PPM `5d256f1d63db519c1db0a032ecd7423d14201553e009311fb1e82d5fbd836f0c`;
это самый большой проверенный полный кадр (5184 пикселя).
Тайминги полного N — одиночные прогоны, поэтому в таблицу ускорений они
не вынесены; для медиан используется 320×180.

## Fallback `MANDEX_ORBIT_FLAT=0`

Фаза 3 читает орбиту напрямую из плоского f64-зеркала, когда оно есть.
Принудительный checkpoint-only режим (`MANDEX_ORBIT_FLAT=0`) должен
давать тот же результат — иначе оптимизация сломала бы сцены, где зеркало
не помещается в бюджет.

| Сцена | Размер | `a_base` SHA-256 | `a_p23` SHA-256 |
|---|---|---:|---:|
| `default.sce` | 96×54 | `358e8a63…` | `358e8a63…` |
| `bench_bla.sce` (deep) | 32×18 | `045ba12e…` | `045ba12e…` |
| `bench_good_200k.sce` (deep) | 32×18 | `00114675…` | `00114675…` |

Полные SHA:

```
default   358e8a63b9dfea93b18598ff52f1789186c906b9724bd40c65c1d9a1eb95fbd5
deep bla  045ba12e9e7571f9cd848361b59b063270717828cdf49263f77b832b351c5f4c
deep good 0011467502cc8eb7685812757e38bbfcaf01bebb267cc8ec499a7573246016d7
```

Для `bench_bla`/`bench_good_200k` при `MANDEX_ORBIT_FLAT=1` (по умолчанию)
текущие SHA: `81aa8347…` и `81a7da58…` соответственно; они отличаются от
flat=0, как и ожидается: flat-путь и checkpoint-only путь читают одни и те
же значения, но проверка fallback — это совпадение `a_base`/`a_p23` внутри
каждого режима, а не между режимами. Ранний `27def18c…` для `bench_bla`
32×18 относился к другой сборке/снимку и не воспроизводится.

## Видео-путь (фаза 2)

Сцена `/tmp/opencode/vid_target.sce` (ширина 4, N=4096, сдвинутый центр),
`--reverse-video … --from default.sce --dir in --frames 4 -w 160 -h 90`,
`MANDEX_KEYFRAME_MAG=2.5 MANDEX_DIFF_REUSE=62 MANDEX_WARP=bicubic
MANDEX_KEYFRAME_BLEND=6`. Все 4 кадра — полные keyframe-рендеры, поэтому
тайловый путь отработал 4 раза.

`MANDEX_RENDER_STATS=1` подтвердил:

```
render stats: video tiles 64x8 px, grid 3x12, 36 tiles, 6 workers
render stats: worker 4 tiles 5
render stats: worker 3 tiles 10
render stats: worker 5 tiles 0
render stats: worker 1 tiles 4
render stats: worker 2 tiles 9
render stats: worker 0 tiles 8
```

PPM всех 4 кадров совпали с `a_base` побитово:

```
a4121cb0… 0000
0acaeecf… 0001
02f1a24f… 0002
eb00ae33… 0003
```

Это подтверждает, что динамические тайлы и row-major обход не меняют
изображение, а хвост распределяется динамически (0…33 тайла на воркера в
разных кадрах; неравномерность — из-за разной стоимости тайлов, не из-за
простоя).

## Resume/splice (2026-12-05/06)

Live-рендер не умел продолжать с произвольного кадра: `--reverse-video`
всегда начинал с 0. К моменту остановки part 1 содержал 3246 кадров
(индексы 0..3245); терять их при переходе на `a_p3c` было не нужно.
Добавлен `MANDEX_VIDEO_START=N` (`src/main.c`, commit `a17921f`):
траектория генерируется на все 11437 кадров, но MP4 начинается с кадра N,
и первый записанный кадр рендерится полным keyframe, а не warp'ом. Поэтому
сегмент самодостаточен для последующей склейки.

Проверки механизма (сцена `vid_target`, 160×90, 4 кадра, blend 6):

- `MANDEX_VIDEO_START=0`: PPM-кадры совпали с `a_p3c` побитово —
  `a4121cb0…`, `0acaeecf…`, `02f1a24f…`, `eb00ae33…`.
- `MANDEX_VIDEO_START=2`, `MANDEX_KEYFRAME_BLEND=0`: кадры 2/3 совпали с
  полным прогоном — `7f45c6e0…`, `aa3a60e4…`; MP4 содержит 2 кадра.
- С включённым blend отличается только сам keyframe-кадр: в полном
  прогоне он подменяется warp'ом предыдущего keyframe, а у сегмента,
  начатого с N, предыдущего keyframe нет. Это ожидаемая цена шва.
- `SIGTERM` в середине третьего кадра: MP4 остался валидным, `ffprobe`
  показал 2 завершённых кадра из 3; частичный кадр не попал в файл.

Склейка (`/root/splice_video.sh`) не перекодирует видео:

```bash
ffmpeg -i part1.mp4 -c copy -bsf:v setts=pts=PTS-STARTPTS -f mpegts p1.ts
ffmpeg -i part2.mp4 -c copy -bsf:v setts=pts=PTS-STARTPTS -f mpegts p2.ts
ffmpeg -f concat -safe 0 -i list.txt -c copy -f mpegts joined.ts
ffmpeg -i joined.ts -c copy -movflags +faststart out.mp4
```

На тесте 2+2 кадра `framemd5` итогового MP4 в точности равен
последовательности `framemd5` обоих сегментов (4/4 хеша совпали), то есть
склейка сохраняет каждый декодированный кадр.

Разделение живого рендера:

| Часть | Кадры | Файл | Бинарник / окружение |
|---|---|---|---|
| part 1 | 0..3245 (3246) | `20261201_084906_part1.mp4` | старый `a`, PID 100642; закрыт 05:40 |
| part 2 | 3246..11436 (8191) | `20261205_054537.mp4` | `a_p3c_resume`, `MANDEX_VIDEO_START=3246`, scope `zrender2-render`, 5 CPU |

Part 1 после `SIGTERM`: 3246 кадров, 108.2 s, 87 MB, H.264 yuv444p
1920×1080, `ffprobe` декодирует. Part 2: первый кадр `full`, reference
stats совпали со старым кадром 3246 (`escape 1844497, guard 8604`).
На 2026-12-06 17:33 part 2 дошёл до кадра 4215/11437 при 5 CPU,
`frozen 0`. Стык проверен по декодированным кадрам: 3244→3245 mean|Δ|=5.24,
изменено 15.95%; 3245→3246 mean|Δ|=5.91, изменено 16.04% — это соседние
кадры, не дубль и не пропуск.
Итоговый файл будет `20261201_084906_full.mp4`; обёртка
`/root/launch_zrender_resume.sh` склеит его только если part 2 содержит
ровно 8191 кадров. На стыке возможен короткий скачок резкости: part 2
начинается свежим полным рендером, а последние кадры part 1 могли быть
warp'ами. Дублей нет: 0..3245 + 3246..11436 = 11437.

Фактически part 2 был остановлен на 4316, а не на 11436: см.
«Express-режим part 3». Обёртка не склеивала (1071 != 8191).

## Express-режим part 3 (2026-12-06)

Остаток 4317..11436 не влезал в разумный срок при полном N=16.7M и
mag 2.5: ~142 keyframe по 57–157 мин, ~10 суток. Пользователь выбрал
1080p/SSAA=2, N cap 12 Mi и keyframe mag 8; оценка 1.5–2.5 суток.

Замер на кадре 4215 (32×18, SSAA=2). 12 Mi — `MANDEX_ITER_CAP`
(ограничивает и пиксели, и reference keyframe); 8.4/5.0 Mi —
диагностический `MANDEX_PIXEL_CAP` (только пиксели, reference полный).

| Вариант | mean Δ | изменено | max Δ |
|---|---:|---:|---:|
| N=16.7M | 0 | 0% | 0 |
| N=12,582,912 | 0.424 | 2.43% | 56 |
| N=8,388,608 | 3.814 | 17.88% | 87 |
| N=5,033,164 | 33.455 | 74.31% | 181 |

`MANDEX_ITER_CAP` применяется в `generate_reverse_views` после
deep-floor/ramp и до probe; `fit_video_n()` — no-op, поэтому N не
растёт на keyframe. `MANDEX_N_SEARCH` выключен. Reference keyframe
генерируется до capped N. Prefetch следующего keyframe — с 4×
headroom (до 16.7M) — может быть adopt-нут текущим кадром:
`prefetch_adopt()` принимает орбиту при
`prefetch_scene->iter_max >= s.scene->iter_max`. На 4431 это дало
reference 16,777,216 при runtime N 12,582,912; reference escapes на
5,112,653, BLA-пропуски перестают срабатывать, кадр идёт ~1
тайл/мин. В part 3 prefetch выключен; каждый keyframe строит свой
reference до capped N.

Part 2 остановлен SIGTERM в keyframe 4317: приложение вышло за 6 s,
MP4 финализирован на 1071 кадре (3246..4316), 35.7 s видео; рендер
занял 36.8 h. `ffprobe` и полное декодирование без ошибок. Part 3:

| Часть | Кадры | Файл | Бинарник / окружение |
|---|---|---|---|
| part3a | 4317..4430 (114) | `20261206_190714_part3a.mp4` | `a_p3c_resume12`, `MANDEX_VIDEO_START=4317`, `MANDEX_ITER_CAP=12582912`, `MANDEX_KEYFRAME_PREFETCH=1`, scope `zrender3-render`, 6 CPU; SIGTERM, MP4 финализирован |
| part3b | 4431..11436 (7006) | `20261207_062647.mp4` | `a_p3c_resume12`, `MANDEX_VIDEO_START=4431`, `MANDEX_ITER_CAP=12582912`, prefetch выключен, scope `zrender3b-render`, 6 CPU |

Ключевые env part 3: `MANDEX_KEYFRAME_MAG=8 MANDEX_DIFF_REUSE=400
MANDEX_WARP=lanczos MANDEX_KEYFRAME_BLEND=6 MANDEX_DEEP_RAMP=0.15
MANDEX_DEEP_FLOOR=0.5 MANDEX_ORBIT_FIXED=1`. В part 3
`MANDEX_KEYFRAME_PREFETCH` выключен: иначе 4431 adopt-ит reference
16.77M при runtime N 12.58M (см. ниже). `MANDEX_DIFF_REUSE=400`
важен: при старом 62 mag 8 не успевает сработать.

Расписание mag 8: 63 keyframe, 4317, 4431, 4545, …, 11385. Keyframe
4317 при N=12,582,912 занял 36.8 min (37.4 min от старта приложения). В part 2
отдельные keyframe шли 16–401 min, поэтому оценка part 3 — 1.5–3
суток, а не жёсткие 30–35 h; диапазон уточняется по 4431/4545.

Сбой 4431: prefetch для 4431 построил reference 16,777,216 (4×
headroom), 4431 его adopt-нул при runtime N 12,582,912. Reference
escapes на 5,112,653; хвост невалиден, BLA не пропускает, кадр
делает 167–168 тайлов за ~10 h (прогноз ~65 h). Процесс остановлен
SIGTERM 2026-12-07 05:47; MP4 финализирован на 114 кадрах
(4317..4430), 3.8 s, декодируется чисто, файл
`20261206_190714_part3a.mp4`.

Диагностика 4431 в 1920×1080 с собственным reference 12,582,912
(`MANDEX_KEYFRAME_PREFETCH` выключен): **1330 s (22.2 min)** на
полный кадр, 4050 тайлов; видео-прогон 4431 — 21.9 min. Live-прогон
с adopt-reference 16.77M за
~10 h сделал 167–168 тайлов. Верхние 40 строк self-reference PPM
отличаются от live-полосы 4431 (mean |Δ| 3.2, 23.7% пикселей, PSNR
27.4 dB); live-полоса в финал не входит. Шов 4430→4431 по diag-PPM:
PSNR 13.96 dB (4316→4317 — 14.02 dB), в норме. Part 3 продолжен с 4431
(`MANDEX_VIDEO_START=4431`, prefetch выключен), ожидается 7006
кадров. Keyframe 4545 стартовал с собственным reference 12,582,912
(escape 5,257,310, periods 20) — расхождения prefetch/runtime N нет.

| keyframe | N | escape | wall |
|---|---:|---:|---:|
| 4317 | 12,582,912 | 0 | 36.8 min |
| 4431 | 12,582,912 | 5,112,653 | 21.9 min (diag 22.2) |
| 4545 | 12,582,912 | 5,257,310 | 24.2 min |
| 4659 | 12,582,912 | 8,168,677 | 17.2 min |
| 4773 | 12,582,912 | 6,061,281 | 29.9 min |
| 4887 | 12,582,912 | 9,537,831 | 37.3 min |
| 5001 | 12,582,912 | 6,450,897 | 29.6 min |
| 5115 | 12,582,912 | 7,089,519 | 23.0 min |
| 5229 | 12,582,912 | 11,318,933 | 15.4 min |
| 5343 | 12,582,912 | 6,580,577 | 12.1 min |
| 5457 | 12,582,912 | 6,589,215 | 13.0 min |
| 5571 | 12,582,912 | 8,374,942 | 20.5 min |
| 5685 | 12,582,912 | 7,351,108 | 22.3 min |
| 5799 | 12,582,912 | 8,849,120 | 26.0 min |
| 5913 | 12,582,912 | 7,378,298 | 15.5 min |

Среднее по 4431..5913 — 22.0 min; при сохранении темпа 48
оставшихся keyframe part3b — ~17.6 h (последние пять — 15.6 h),
финиш ~2026-12-08 05:15 MSK или раньше.
Длина escape-хвоста не предсказывает время кадра однозначно: 4887
(escape 9.54M) — 37.3 min, а 5343 (escape 6.58M) — 12.1 min.
Part 2 даёт U-образный разброс 16–401 min (среднее 105 min),
поэтому deeper-участки могут быть медленнее; при ETA > 4 суток
менять N/mag без согласования нельзя. `zrender_part3b_eta.py`
считает ETA по логу.

Склейка: `/root/splice_video_multi.sh OUT PART1 PART2 PART3A PART3B`
ремуксит каждую часть в MPEG-TS с `setts=pts=PTS-STARTPTS`,
конкатенирует и возвращает MP4 без перекодирования. Тест
part1+part2+part1: 7563 кадра, полное декодирование без ошибок.
Сумма сегментов: 3246+1071+114+7006=11437. `launch_zrender_part3b.sh`
проверяет part3a=114 и ожидает 7006 кадров part3b; после этого
четырёхчастная склейка даёт `20261201_084906_full.mp4`.

## BLA-статистика (фаза 3)

`bench_bla`, `MANDEX_BLA_STATS=1`:

```
bla stats: levels 10 entries 2036 max_valid_level 6
bla stats: L0 count 1023 valid 1022
bla stats: L1 count 511 valid 510
bla stats: L2 count 255 valid 254
bla stats: L3 count 127 valid 126
bla stats: L4 count 63 valid 62
bla stats: L5 count 31 valid 30
bla stats: L6 count 15 valid 8
bla stats: L7 count 7 valid 0
bla stats: L8 count 3 valid 0
bla stats: L9 count 1 valid 0
```

Уровни 7–9 полностью мёртвые; `max_valid_level=6` позволяет
`bla_try_skip()` не сканировать их на каждой итерации.

## Выводы

- Фазы 1–3 и 3c побитово идентичны базе на всех проверенных путях: shallow,
  BLA-глубокий кадр, полный N=16.7M (BLA on/off), видео-путь и
  checkpoint-only fallback. Это подтверждено одинаковыми SHA-256 PPM,
  а не только визуальным сравнением.
- Фаза 1 (флаги) даёт ~1.16× на BLA-активном 320×180; фаза 3 добавляет
  ещё ~1.50×, итого ~1.75× на пиксельном рендере. На реальном кадре
  1920×1080, SSAA 2×2, полный N чистое A/B дало **1.20×** (2446 против
  2924 элементов за 90 с), по CPU на элемент — 1.12×. На сцене, где
  доминирует генерация референса, выигрыш падает до ~1.06× — это ожидаемо.
- PGO проверен отдельно: ~1.05× CPU на `bench_bla` и ~1.11× на
  `bench_good_200k`, PPM совпал. В обычную сборку не входит; цели
  `pgo-gen`/`pgo-use` оставлены для ручного профиля.
- Фаза 2 проверена на 4-кадровом видео: 36 тайлов 64×8, динамическая
  раздача, все кадры совпали с базой.
- Фаза 3: `max_valid_level` отсекает мёртвые уровни BLA (L7–L9), плоское
  зеркало читается напрямую, проверки периода вынесены из горячего цикла.
- Фаза 3b (BLA-only цикл) измерена и **отклонена**: 1.03–1.05× при
  дублировании ~300 строк. Фаза 4 (anchor FPG guard) отклонена ранее:
  guard совпал с center guard на всех ширинах, выигрыш 0×.
- Фаза 3c (BLA `struct h` без libm) внедрена: на 32×18 full N 17.9→13.0 s,
  на 96×54 full N 114.8→80.8 s (PPM `5d256f1d…`), на реальном кадре за
  90 с 3700→7342 элемента (1.97×), CPU на элемент 136→70 ms. Причина:
  BLA делает 122M попаданий, и каждое раньше стоило ~17 `frexp`, ~22
  `ldexp` и ~17 `fmax`.
- Resume/splice внедрён (`MANDEX_VIDEO_START`, commit `a17921f`): part 1
  (3246 кадров) сохранён, part 2 (8191 кадров) идёт с кадра 3246 на
  `a_p3c_resume`; при `start=0` видео не меняется, склейка MPEG-TS
  сохраняет каждый декодированный кадр.
- Масштабирование реального кадра: 2/4/6 CPU — 1002/1873/2694 элемента
  за 65 с (2→6 = 2.69×). Но BLA скипает ~99% итераций, поэтому plain-loop
  составляет ~1%, и фаза 5 (AVX2) не внедряется: даже идеальные 4× дают
  ~1.01×. Это измерено, а не оценено.
- Квота live-рендера поднята с 2 до 5 CPU: у part 1 при квоте ~5.01 ядра,
  без квоты ~5.71; хост 6 CPU. Part 2 запущен так же на 5 CPU через
  `CPUQuota=500%`. Это не изменило параметры рендера.
- Что осталось за рамками: генерация референса по-прежнему однопоточная
  O(N) и на полном N занимает ~12 с на кадр; MPA, более короткий rebase
  и memory-layout BLA-таблицы — отдельные фазы. 3b/4/5 не внедрять.

## Команды

```bash
cd /root/mandexplorer-perf
TIMEFORMAT='wall=%3R user=%3U sys=%3S'

# 320×180, медианный замер
time env SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  MANDEX_DUMP_ONCE=1 MANDEX_DUMP=/tmp/opencode/run \
  MANDEX_PERIOD_TOL=0 MANDEX_NO_AUTO=1 MANDEX_ORBIT_FIXED=1 \
  ./a_p23 /tmp/opencode/bench_bla.sce -w 320 -h 180 --no-gpu \
  --palette palettes/big.pal
sha256sum /tmp/opencode/run0000.ppm

# полный N, 8×4
time env SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  MANDEX_DUMP_ONCE=1 MANDEX_DUMP=/tmp/opencode/full \
  MANDEX_PERIOD_TOL=0 MANDEX_NO_AUTO=1 MANDEX_ORBIT_FIXED=1 \
  MANDEX_REF_STATS=1 \
  ./a_p23 /tmp/opencode/bench_3196.sce -w 8 -h 4 --no-gpu \
  --palette palettes/big.pal
sha256sum /tmp/opencode/full0000.ppm

# чистый A/B реального кадра; live-рендер (part 2, scope) заморожен
cg=$(systemctl show -p ControlGroup --value zrender2-render.scope)
p="/sys/fs/cgroup$cg"
echo 1 > "$p/cgroup.freeze"
trap 'echo 0 > "$p/cgroup.freeze"' EXIT
for bin in a_basep a_p23p; do
  SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
    MANDEX_PERIOD_TOL=0 MANDEX_NO_AUTO=1 MANDEX_ORBIT_FIXED=1 \
    MANDEX_SS=2 MANDEX_PROGRESS=1 \
    timeout -s INT 90 ./$bin /tmp/opencode/bench_3196.sce \
    -w 1920 -h 1080 --no-gpu --palette palettes/big.pal \
    >/tmp/opencode/clean_${bin}.log 2>&1 || true
  grep '^progress:' /tmp/opencode/clean_${bin}.log | tail -1
done
echo 0 > "$p/cgroup.freeze"
trap - EXIT
grep frozen "$p/cgroup.events"

# масштабирование: 2/4/6 CPU, по 65 с
for cpus in 0-1 0-3 0-5; do
  SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
    MANDEX_PERIOD_TOL=0 MANDEX_NO_AUTO=1 MANDEX_ORBIT_FIXED=1 \
    MANDEX_SS=2 MANDEX_PROGRESS=1 \
    taskset -c $cpus timeout -s INT 65 ./a_p23p \
    /tmp/opencode/bench_3196.sce -w 1920 -h 1080 --no-gpu \
    --palette palettes/big.pal >/tmp/opencode/scaleclean_${cpus}.log 2>&1 || true
  grep '^progress:' /tmp/opencode/scaleclean_${cpus}.log | tail -1
done
```

Живой рендер (part 2): `cgroup.freeze` находится в
`/sys/fs/cgroup$(systemctl show -p ControlGroup --value zrender2-render.scope)`;
`echo 1 > …/cgroup.freeze` — пауза, `echo 0 > …/cgroup.freeze` — продолжение.
`SIGSTOP` на этом процессе не держится (процесс продолжает исполняться),
поэтому используется freezer. После каждого бенчмарка проверять
`grep frozen …/cgroup.events`; случайно оставленный `frozen 1` уже был.
Part 1 (PID 100642) закрыт и для заморозки больше не существует.
