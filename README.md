# fast-world-calendars

Fast C++ implementations of calendar/clock conversions. Reference material for four blog posts:

- **weekday** — weekday from a Rata-Die (days since 1 Jan 1970): https://www.benjoffe.com/fast-day-of-week
- **time** — hours/minutes/seconds (and sub-second units) from a day-second count: https://www.benjoffe.com/fast-time-of-day
- **easter** — Gregorian Easter Sunday for a given year: https://www.benjoffe.com/fast-easter
- **hebrew** — Hebrew calendar date to and from a Rata-Die: https://www.benjoffe.com/fast-hebrew-date

## Algorithms

### weekday

Standard functions return `0=Sun … 6=Sat`.

Functions with the term "iso" included return `1=Mon … 7=Sun`.

### time

Functions return an `{hour, min, sec}` (or `{hour, min, sec, sub}` for deci/centi/milli/nanosecond variants) struct from a count of seconds (or sub-second units) since midnight. Variants with `_leap` handle a `23:59:60` leap second at `t=86400`.

### easter

Functions compute Gregorian Easter Sunday for a given year.
Return value: days since 22 March ∈ [0..34].
Note: the "Readable Easter Function" referenced in the blog post has a couple of small self-contained optimisations not stated on the website (fast day-of-week and fast mod 30).

### hebrew

Functions convert between a Rata-Die and a Hebrew `{year, month, day}` in both directions (`from_rd` / `to_rd`).
Here Rata-Die is the classic one: RD 1 = 1 Jan 0001 (proleptic Gregorian), not a count from 1970.
Each implementation keeps its own month numbering, and the tests normalise them before comparing.

## Build

Requires: CMake ≥ 3.14, C++20 compiler, internet access on first build (fetches Google Benchmark). When `cargo` is found on `PATH`, ICU4X (`calendrical_calculations` and `icu_capi`) is also built and enabled in the Hebrew benchmarks (`-DENABLE_ICU4X=OFF` disables it, and `-DICU4X_PATH=/path/to/icu4x` patches against a local ICU4X checkout).

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/bin/weekday_bench
./build/bin/time_bench
./build/bin/easter_bench
```

## Build with Homebrew Clang (macOS)

By default CMake on macOS uses Apple Clang (`/usr/bin/c++`). To use Homebrew's newer LLVM Clang (`brew install llvm`), pass the compiler paths explicitly:

```sh
cmake -B build-brew -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$(brew --prefix llvm)/bin/clang" \
  -DCMAKE_CXX_COMPILER="$(brew --prefix llvm)/bin/clang++"
cmake --build build-brew -j
./build-brew/bin/weekday_bench
./build-brew/bin/time_bench
./build-brew/bin/easter_bench
```

Homebrew's LLVM isn't on `PATH` by default (it is keg-only), so CMake won't find it without these flags. The compiler is fixed when a build directory is first configured. To switch compilers, delete the build directory, or use a new one, and configure again. To check which compiler a build directory uses:

```sh
grep CMAKE_CXX_COMPILER: build-brew/CMakeCache.txt
```

## Build on GCC

```sh
cmake -S . -B build-gcc -DCMAKE_C_COMPILER=gcc-15 -DCMAKE_CXX_COMPILER=g++-15
cmake --build build-gcc -j
./build-gcc/bin/weekday_bench
./build-gcc/bin/time_bench
./build-gcc/bin/easter_bench
```

## Test

Verifies correctness over the full valid range of each algorithm, compared against the naive reference:

```sh
./build/bin/weekday_test
./build/bin/time_test
./build/bin/easter_test   # sweeps all 32-bit years; slow (minutes). Use -v to print mismatches
./build/bin/hebrew_test             # finds each algorithm's valid RD range; slow (sweeps all 32-bit RDs)
./build/bin/hebrew_test_addmonths   # cross-checks add_months (benjoffe, icu) against a stepwise reference
```

`hebrew_test` flags: `-fast` limits the sweep to Hebrew years that fit in an `int16`, and `-verbose` prints the mismatches at each edge of an algorithm's range.

## Benchmark

```sh
./build/bin/weekday_bench
./build/bin/time_bench
./build/bin/easter_bench
./build/bin/hebrew_bench              # from_rd (RD -> Hebrew date), plus Gregorian algorithms for comparison
./build/bin/hebrew_bench_inverse      # to_rd (Hebrew date -> RD)
./build/bin/hebrew_bench_monthlength  # days in a month, given the year length
```

Modes expose different aspects of performance:

| Flag | Measures |
|---|---|
| *(none)* | Throughput — independent calls, CPU free to pipeline |
| `-latency` | Latency — serial dependency chain, each result feeds the next input |
| `-batch` | Batch throughput — 3 calls per load, prevents fast algorithms appearing memory-bound (`weekday_bench` only) |
| `-vector` | Vector throughput — auto-vectorizable array loop, no per-element barrier |

Additional flags: `-count N` (array size, default 65536), `-repeat N` (benchmark repetitions).

The Hebrew benchmarks support only the default mode and `-latency`. Their `-count` default is 2^24 for `hebrew_bench` and `hebrew_bench_monthlength`, and 65536 for `hebrew_bench_inverse`.

### Code size (macOS only)

```sh
./build/bin/hebrew_asm_size
```

Prints the compiled size of each Hebrew algorithm's `from_rd` and `to_rd`, with everything they call inlined (as in the benchmarks), plus the lookup tables they use (`data`). Helpers shared by `from_rd` and `to_rd` are counted in both. It reads object files with macOS's `size -m` and `nm` and expects Mach-O sections, so it only gives meaningful output on macOS. On other platforms it builds, but the numbers will be zero.

## Attribution

The Hinnant and Neri benchmarks are independent reimplementations of their published algorithms — see the respective header files for sources.

## License

MIT — Copyright 2026 Ben Joffe — see [LICENSE](LICENSE).

**Exception:** the third-party algorithms in [`gregorian/algorithms/`](gregorian/algorithms) and [`hebrew/algorithms/`](hebrew/algorithms) keep their original licenses and are not covered by this repository's MIT license. Some of them are GPL, which matters if you distribute compiled binaries (this repository doesn't). See [`gregorian/README.md`](gregorian/README.md) and [`hebrew/README.md`](hebrew/README.md) for each file's license and attribution.
