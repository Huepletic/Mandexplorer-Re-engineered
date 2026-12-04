# Baseline и результаты фаз 1–3

Дата: 2026-12-04. Хост: AMD Ryzen 9 5950X, в контейнере `nproc=6`.
Все замеры — в worktree `/root/mandexplorer-perf`; живой рендер
(`PID 100642`) на время замеров заморожен через cgroup freezer
(`cgroup.freeze=1`), после — разморожен.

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

`a_p23` собран с `MANDEX_RENDER_STATS`/`MANDEX_BLA_STATS`; при выключенных
переменных счётчики не работают.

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
| `bench_shallow` | 0.63 s | 0.45 s | 0.55 s | `767bb5b7…` совпал |
| `bench_bla` | 32.3 s | 33.9 s (28.3 s) | 21.0 s | `0ace70bc…` совпал |
| `bench_good_200k` | 57.0 s | 46.8 s (51.2 s) | 44.7 s | `d1d5b7ea…` совпал |

В скобках — повторный прогон, разброс на этой машине заметный (частота/фон).
Это одиночные замеры для быстрой проверки; приёмочные числа — медианы
320×180 ниже.

Полные SHA:

```
bench_shallow   767bb5b798a66925c96d2f1197febd7e972edf94e533461304fad617e122429d
bench_bla       0ace70bcfbc25b87e004212000a134a87897386cbb7d5d2adb0397576871abce
bench_good_200k d1d5b7ea65d3562262661dfb6168aff8179e663b430c4049f77612ae65d9c7ea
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
| `bench_bla.sce` (deep) | 32×18 | `27def18c…` | `27def18c…` |

Полные SHA:

```
default   358e8a63b9dfea93b18598ff52f1789186c906b9724bd40c65c1d9a1eb95fbd5
deep      27def18cfa3beeb07c6e68da7b772b30ad9dc776f2bde16e59d6c933fd3fa91e
```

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

- Фазы 1–3 побитово идентичны базе на всех проверенных путях: shallow,
  BLA-глубокий кадр, полный N=16.7M (BLA on/off), видео-путь и
  checkpoint-only fallback. Это подтверждено одинаковыми SHA-256 PPM,
  а не только визуальным сравнением.
- Фаза 1 (флаги) даёт ~1.16× на BLA-активном 320×180; фаза 3 добавляет
  ещё ~1.50×, итого ~1.75× на пиксельном рендере. На сцене, где доминирует
  генерация референса, выигрыш падает до ~1.06× — это ожидаемо.
- PGO проверен отдельно: ~1.05× CPU на `bench_bla` и ~1.11× на
  `bench_good_200k`, PPM совпал. В обычную сборку не входит; цели
  `pgo-gen`/`pgo-use` оставлены для ручного профиля.
- Фаза 2 проверена на 4-кадровом видео: 36 тайлов 64×8, динамическая
  раздача, все кадры совпали с базой.
- Фаза 3: `max_valid_level` отсекает мёртвые уровни BLA (L7–L9), плоское
  зеркало читается напрямую, проверки периода вынесены из горячего цикла.
- Что осталось за рамками: генерация референса по-прежнему однопоточная
  O(N) и на полном N занимает ~12 с на кадр; AVX2-4×SSAA, MPA и более
  короткий rebase — отдельные фазы. Фаза 4 (anchor FPG guard) отклонена
  измерением: guard совпал с center guard на всех ширинах, выигрыш 0×.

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
```

Живой рендер: `cgroup.freeze` найден в
`/sys/fs/cgroup$(awk -F: '$1=="0"{print $3}' /proc/100642/cgroup)`;
`echo 1 > …/cgroup.freeze` — пауза, `echo 0 > …/cgroup.freeze` — продолжение.
`SIGSTOP` на этом процессе не держится (процесс продолжает исполняться),
поэтому используется freezer.
