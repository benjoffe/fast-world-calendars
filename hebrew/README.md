# hebrew

Hebrew calendar algorithms, and the tests and benchmarks that compare them.

## My algorithms

| File | Licence |
|---|---|
| `benjoffe.hpp` | MIT (stated in the file) |
| `_reference.hpp` | MIT (this repository's licence). A test helper that remaps `shapir.hpp` onto the full 32-bit range. |

## Ports of other people's code

Each port keeps the original copyright notice and has SPDX lines at the top of the file. The licence texts are in [`algorithms/LICENSES/`](algorithms/LICENSES). Where a port does anything beyond a straight translation, the file's header says so.

| File | Original | Licence |
|---|---|---|
| `hdate.hpp` | [hebcal/hdate](https://github.com/hebcal/hdate) (Go), Michael J. Radwin, derived from Danny Sadinoff's C Hebcal | GPL-2.0-or-later |
| `hdate-cached.hpp` | As above, with the Go version's year-start cache | GPL-2.0-or-later |
| `icu.hpp` | ICU, `icu4c/source/i18n/hebrwcal.cpp` (Unicode, Inc. and IBM) | Unicode-3.0 |
| `icu-cached.hpp` | As above, with ICU's year-start cache (`CalendarCache`) | Unicode-3.0 |
| `icu4x_calc.hpp` | [unicode-org/icu4x](https://github.com/unicode-org/icu4x), `calendrical_calculations::hebrew_keviyah` (via `hebrew/icu4x/`) | Apache-2.0 |
| `icu4x_capi.hpp` | [unicode-org/icu4x](https://github.com/unicode-org/icu4x), `icu_capi` C++ bindings (`icu4x::Date` / `icu4x::Calendar`) | Unicode-3.0 |
| `libhdate.hpp` | libhdate, `hdate_julian.c` (Amos Shapir, Yaacov Zamir) | GPL-3.0-or-later |
| `mushinsky.hpp` | [imush/calendar](https://github.com/imush/calendar), `src/hebrew.c` (Isaac Mushinsky) | BSD-3-Clause |
| `reingold_dershowitz.hpp` | *Calendrical Calculations* Lisp code, [`calendar.l`](https://github.com/EdReingold/calendar-code2) (Edward M. Reingold, Nachum Dershowitz) | Apache-2.0 |
| `shapir.hpp` | Amos Shapir's `hdate.c`, [posted to comp.sources.unix in 1987](https://www.tuhs.org/Usenet/comp.sources.unix/1987-February/001631.html) | None stated |
| `ydate.hpp` | [gnudles/y_date](https://github.com/gnudles/y_date), `lib/src/hebrew_date.dart` (Dart) | Public domain (stated in the source file's header) |

Shapir posted his code to Usenet without a licence, as was common at the time. It's included here with attribution because later libraries (libhdate among them) build on it. Its inclusion here doesn't imply any licence. If you hold the rights and would like it removed, please get in touch.

The y_date repository's own `LICENSE` file is an unfilled template ("TODO: Add your license here."). The public-domain dedication comes from the header of `hebrew_date.dart` itself, which `ydate.hpp` reproduces, along with [`LICENSES/LicenseRef-PublicDomain.txt`](algorithms/LICENSES/LicenseRef-PublicDomain.txt).

## A note on the GPL files

`hdate.hpp`, `hdate-cached.hpp` and `libhdate.hpp` are GPL. They keep that licence as source files, and having them in the repository doesn't change the licence of anything else here.

Compiling them is a different matter. A program built with them is a combined work, and if you distribute that program, it has to be under the GPL. That covers `hebrew_test`, `hebrew_test_addmonths`, `hebrew_bench`, `hebrew_bench_inverse` and `hebrew_bench_monthlength`.

`hebrew_bench` has an extra catch. It includes both `libhdate.hpp` (GPL-3.0) and `gregorian/algorithms/openjdk.hpp` (GPL-2.0-*only*), and no single licence satisfies both, so a compiled `hebrew_bench` can't be distributed at all. Building and running it yourself is fine, because the GPL only restricts distribution. If you ever need a binary you can share, take out one of the two, or move the Gregorian comparisons into their own executable.

This repository only publishes source code, so none of this affects reading, building or running it.
