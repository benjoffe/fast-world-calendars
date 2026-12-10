# gregorian

Gregorian calendar conversions between dates and day counts, used to compare against other calendar algorithms in this repository (for example, Hebrew).

- `_common.hpp`: Gregorian date type. It uses this repository's own generic `date32_t` from `util/_date.hpp`, shared with the other calendars, and is MIT like the rest of the repository.
- `algorithms/`: third-party Gregorian algorithms. **These files are not covered by the repository's MIT licence.** See below.

## Third-party algorithms (`algorithms/`)

These files come from the supplementary code of:

> Cassio Neri and Lorenz Schneider, "Euclidean Affine Functions and their Application to Calendar Algorithms", *Software: Practice and Experience* (2022).
> Code: https://github.com/cassioneri/eaf (commit `84a9a9f`)

Neri and Schneider ported each algorithm to C++ with a common interface (`to_date` / `to_rata_die`, with Unix epoch day counts). The algorithms belong to the authors and projects listed below. Each file keeps its original header, licence identifier and copyright notice.

| File | Original source | Licence |
|---|---|---|
| `neri_schneider.hpp` | Cassio Neri and Lorenz Schneider | MIT ([LICENSES/MIT.txt](algorithms/LICENSES/MIT.txt)) |
| `dotnet.hpp` | .NET runtime, .NET Foundation | MIT ([LICENSES/MIT.txt](algorithms/LICENSES/MIT.txt)) |
| `glibc.hpp` | GNU C Library, Free Software Foundation | MIT, as stated in eaf ([LICENSES/MIT.txt](algorithms/LICENSES/MIT.txt)) |
| `boost.hpp` | Boost.Date_Time, Jeff Garland | BSL-1.0 ([LICENSES/BSL-1.0.txt](algorithms/LICENSES/BSL-1.0.txt)) |
| `libcxx.hpp` | LLVM libc++ (`<chrono>`), based on Howard Hinnant's algorithms | Apache-2.0 WITH LLVM-exception ([LICENSES/Apache-2.0-WITH-LLVM-exception.txt](algorithms/LICENSES/Apache-2.0-WITH-LLVM-exception.txt)) |
| `firefox.hpp` | Mozilla Firefox (SpiderMonkey), Mozilla Foundation | MPL-2.0 ([LICENSES/MPL-2.0.txt](algorithms/LICENSES/MPL-2.0.txt)) |
| `openjdk.hpp` | OpenJDK (`java.time.LocalDate`), Oracle; originally Stephen Colebourne and Michael Nascimento Santos (ThreeTen) | **GPL-2.0-only** ([LICENSES/GPL-2.0-only.txt](algorithms/LICENSES/GPL-2.0-only.txt)) |
| `baum.hpp` | Peter Baum | No licence stated in eaf |
| `fliegel_flandern.hpp` | H. F. Fliegel and T. C. Van Flandern, *Communications of the ACM* 11(10), 1968 | No licence stated in eaf |
| `hatcher.hpp` | D. A. Hatcher, *Quarterly Journal of the Royal Astronomical Society* 26(2), 1985 | No licence stated in eaf |
| `reingold_dershowitz.hpp` | E. M. Reingold and N. Dershowitz, *Calendrical Calculations: The Ultimate Edition*, 2018 | No licence stated in eaf |

The four files marked "No licence stated in eaf" have no licence identifier in the eaf repository. They are included with attribution, and clarification of their licence has been requested from the eaf authors.

### Changes from eaf

- In each file, the `#include "eaf/date.hpp"` line is replaced with `#include "../_common.hpp"`, which supplies this repository's own `date32_t` (defined in `util/_date.hpp`). No GPL-licensed eaf code (`eaf/*.hpp`, `algorithms/definitions.cpp`) is included.
- Each file has an added comment pointing to eaf as the source of the port, and a comment on the changed `#include`.
- Otherwise the files are unchanged.

### Note on `openjdk.hpp`

`openjdk.hpp` is licensed GPL-2.0-only. Any program compiled with it is a combined work, and if distributed it must be distributed under GPL-2.0. Code that must remain MIT-only should not include it. Its presence in this repository does not change the license of any other file.

## Ben Joffe's algorithms (`algorithms/`)

| File | Source | Licence |
|---|---|---|
| `benjoffe_fast32_v2.hpp` | Ben Joffe, https://github.com/benjoffe/fast-date-benchmarks ([article](https://www.benjoffe.com/fast-date-64)) | BSL-1.0 ([LICENSES/BSL-1.0.txt](algorithms/LICENSES/BSL-1.0.txt)) |

Only change from the original: `#include "eaf/date.hpp"` replaced with `#include "../_common.hpp"`.
