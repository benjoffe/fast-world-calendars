#include "hebrew/common.h"
#include "hebrew/algorithms/_reference.hpp"
#include "hebrew/algorithms/benjoffe.hpp"
#include "hebrew/algorithms/hdate.hpp"
#include "hebrew/algorithms/hdate-cached.hpp"
#include "hebrew/algorithms/libhdate.hpp"
#include "hebrew/algorithms/mushinsky.hpp"
#include "hebrew/algorithms/shapir.hpp"
#include "hebrew/algorithms/ydate.hpp"
#include "hebrew/algorithms/reingold_dershowitz.hpp"
#include "hebrew/algorithms/icu.hpp"
#include "hebrew/algorithms/icu-cached.hpp"
#ifdef ENABLE_ICU4X
#include "hebrew/algorithms/icu4x_calc.hpp"
#include "hebrew/algorithms/icu4x_capi.hpp"
#endif
#include <stdio.h>
#include <string>
#include <type_traits>

static std::string ystr(int64_t n) {
    std::string s = std::to_string(n < 0 ? -n : n);
    for (int i = (int)s.size() - 3; i > 0; i -= 3)
        s.insert(i, ",");
    if (n < 0) s.insert(0, "-");
    return s;
}

static bool g_verbose = false;

// RD range scanned. -fast narrows it to Hebrew years that fit in an int16.
static int64_t g_rd_lo = INT32_MIN;
static int64_t g_rd_hi = INT32_MAX;

static bool is_leap(int32_t year) {
    int64_t r = (7 * int64_t(year) + 1) % 19;
    return (r < 0 ? r + 19 : r) < 7;
}

// Converts an implementation's native month to civil numbering (Tishri=1).
// Out-of-range months map to distinct invalid values so they never match.
static int32_t civil_month(HebrewMonths kind, int32_t m, bool leap) {
    switch (kind) {
    case HebrewMonths::civil:
        if (m < 1 || m > (leap ? 13 : 12)) return 100 + m;
        return m;
    case HebrewMonths::traditional:
        if (m < 1 || m > (leap ? 13 : 12)) return 200 + m;
        return m >= 7 ? m - 6 : m + (leap ? 7 : 6);
    case HebrewMonths::icu:
        if (m < 0 || m > 12 || (!leap && m == 5)) return 300 + m;
        if (leap) return m + 1;
        return m <= 4 ? m + 1 : m;
    case HebrewMonths::shapir:
        if (m < 0 || m > (leap ? 13 : 11) || (leap && m == 5)) return 400 + m;
        if (!leap) return m + 1;
        if (m >= 12) return m - 6;
        return m < 5 ? m + 1 : m + 2;
    case HebrewMonths::libhdate:
        if (m < 1 || m > (leap ? 14 : 12) || (leap && m == 6)) return 500 + m;
        if (!leap) return m;
        if (m >= 13) return m - 7;
        return m <= 5 ? m : m + 1;
    }
    return 600 + m;
}

// ─── Compact table output (matches the style of weekday/weekday_test.cpp) ────
static constexpr const char* RESET = "\033[0m";
static constexpr const char* AMBER = "\033[38;5;216m";
// ~65% luminosity of AMBER, same hue (truecolor).
static constexpr const char* DIM_AMBER = "\033[38;2;165;113;87m";
static constexpr const char* WHITE = "\033[97m";
static constexpr const char* GREEN = "\033[38;5;121m";
static constexpr const char* RED   = "\033[38;5;203m";

static std::string pad_left(std::string s, size_t w)  { while (s.size() < w) s = " " + s; return s; }
static std::string pad_right(std::string s, size_t w) { while (s.size() < w) s += " "; return s; }

// RD -> proleptic Gregorian "Y-MM-DD" (RD 1 = 0001-01-01).
static std::string greg_str(int64_t rd) {
    int64_t z   = rd - 719163 + 719468;   // days since 0000-03-01
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    int64_t doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y   = yoe + era * 400;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp  = (5 * doy + 2) / 153;
    int64_t d   = doy - (153 * mp + 2) / 5 + 1;
    int64_t m   = mp < 10 ? mp + 3 : mp - 9;
    if (m <= 2) y++;
    char buf[32];
    snprintf(buf, sizeof buf, "-%02d-%02d", (int)m, (int)d);
    return ystr(y) + buf;
}

template <class H>
static std::string heb_str(int32_t rd) {
    hebrew_date_t h = H::from_rd(rd);
    char buf[32];
    snprintf(buf, sizeof buf, "-%02d-%02d", civil_month(H::MONTHS, h.month, is_leap(h.year)), h.day);
    return ystr(h.year) + buf;
}

static void table_sep() {
    printf("%s+------------------------+--------------------+--------------------+---------+%s\n", AMBER, RESET);
}

static void table_header() {
    table_sep();
    printf("%s| ALGORITHM              |           MIN DATE |           MAX DATE |  RESULT |%s\n", AMBER, RESET);
    table_sep();
}

// Draws a row. In-progress rows (final == false) have no trailing newline so
// the next draw overwrites them; final rows end the line.
static void table_row(const char* a, const std::string& mn, const std::string& mx,
                      const std::string& result, const char* col,
                      const char* res_col, bool final) {
    printf("\r%s| %s | %s | %s | %s%s%s |%s%s", col,
           pad_right(a, 22).c_str(),
           pad_left(mn, 18).c_str(), pad_left(mx, 18).c_str(),
           res_col, pad_left(result, 7).c_str(), col,
           RESET, final ? "\n" : "");
    fflush(stdout);
}

// Finds the range of RDs over which algorithm H agrees with the reference
// (from_rd, to_rd round-trip and year/month/day). Scans up from RD 0 and down
// from RD -1 to the first mismatch in each direction. A mismatch just marks the
// edge of H's supported range; details are only shown with -verbose.
template <class H>
static void run(const char* name) {
    using R = hebrew_reference;
    const int32_t report = 1 << 16;
    int64_t lo = 0, hi = -1;   // last good RD in each direction
    std::string detail;        // diagnostics for the two boundary mismatches

    // Returns true if H and the reference agree at rd; otherwise appends diagnostics.
    auto check = [&](int32_t rd, const char* edge) {
        char buf[512];
        std::string d;
        hebrew_date_t a = H::from_rd(rd);
        hebrew_date_t b = R::from_rd(rd);
        int32_t ma = civil_month(H::MONTHS, a.month, is_leap(a.year));
        int32_t mb = civil_month(R::MONTHS, b.month, is_leap(b.year));
        bool ok = true;
        if (a.year != b.year || ma != mb || a.day != b.day) {
            ok = false;
            snprintf(buf, sizeof buf, "  from_rd MISMATCH at %s RD %d:\n", edge, rd); d += buf;
            snprintf(buf, sizeof buf, "    %s: %s-%02d-%02d (year-leap=%d, native_month=%d)\n", name, ystr(a.year).c_str(), ma, a.day, is_leap(a.year), a.month); d += buf;
            snprintf(buf, sizeof buf, "    reference: %s-%02d-%02d (year-leap=%d, native_month=%d)\n", ystr(b.year).c_str(), mb, b.day, is_leap(b.year), b.month); d += buf;
        }
        int32_t back_a = H::to_rd(a.year, a.month, a.day);
        int32_t back_b = R::to_rd(b.year, b.month, b.day);
        if (back_a != rd) {
            ok = false;
            snprintf(buf, sizeof buf, "  to_rd ROUND-TRIP FAIL (%s) at %s RD %d -> %d\n", name, edge, rd, back_a); d += buf;
        }
        if (back_b != rd) {
            ok = false;
            snprintf(buf, sizeof buf, "  to_rd ROUND-TRIP FAIL (reference) at %s RD %d -> %d\n", edge, rd, back_b); d += buf;
        }
        if (!ok) detail += d;
        return ok;
    };

    // One row printer for both progress and the final result. Progress is white;
    // the final row is amber (RESULT green at 100%, red below 0.1%).
    auto emit = [&](bool final) {
        int64_t days  = hi - lo + 1;
        int64_t milli = days * 100000 / (g_rd_hi - g_rd_lo + 1);   // thousandths of a percent
        // Share of the scanned RD range, rounded down to 0.001%.
        char pct[16];
        if (milli >= 100000) snprintf(pct, sizeof pct, "100%%");
        else snprintf(pct, sizeof pct, "%d.%03d%%", int(milli / 1000), int(milli % 1000));
        table_row(name, heb_str<H>(int32_t(lo)), heb_str<H>(int32_t(hi)), pct,
                  final ? AMBER : WHITE,
                  !final ? WHITE : milli >= 100000 ? GREEN
                                 : milli < 100 ? RED : AMBER, final);
    };

    // Search both directions together, in batches so each direction keeps a
    // sequential access pattern (friendly to the cached algorithms).
    int64_t up = 0, dn = -1;
    bool up_ok = true, dn_ok = true;
    while (up_ok || dn_ok) {
        for (int i = 0; i < report && up_ok; i++) {
            if (up > g_rd_hi || !check(int32_t(up), "upper")) up_ok = false;
            else hi = up++;
        }
        for (int i = 0; i < report && dn_ok; i++) {
            if (dn < g_rd_lo || !check(int32_t(dn), "lower")) dn_ok = false;
            else lo = dn--;
        }
        emit(false);
    }

    emit(true);
    // Second row: the same range in the Gregorian calendar.
    table_row("  (Gregorian)", greg_str(lo), greg_str(hi), "", DIM_AMBER, DIM_AMBER, true);
    // Third row: the raw RD bounds, with the 32-bit limits named.
    table_row("  (Rata Die)", lo == INT32_MIN ? "-2^31" : ystr(lo),
              hi == INT32_MAX ? "2^31-1" : ystr(hi), "", DIM_AMBER, DIM_AMBER, true);
    // Fourth row: month_size consistency over the six valid year lengths
    // {353,354,355,383,384,385}, for algorithms with month_size(month, year_length).
    // Each month must be 29 or 30 and the months must sum to the year length.
    std::string dim_result = "-";
    if constexpr (requires { requires std::is_same_v<decltype(&H::month_size), uint32_t (*)(uint32_t, uint32_t)>; }) {
        static constexpr uint32_t LENS[6] = { 353, 354, 355, 383, 384, 385 };
        bool dim_pass = true;
        for (uint32_t len : LENS) {
            const int maxm = len > 360 ? 13 : 12;
            uint32_t sum = 0;
            for (int m = 1; m <= maxm; m++) {
                uint32_t dim = H::month_size((uint32_t)m, len);
                if (dim != 29 && dim != 30) dim_pass = false;
                sum += dim;
            }
            if (sum != len) dim_pass = false;
        }
        dim_result = dim_pass ? "Pass" : "Fail";
    }
    table_row("  (Days in Month)", "", "", dim_result, DIM_AMBER,
              dim_result == "Pass" ? GREEN : AMBER, true);
    table_sep();
    if (g_verbose && !detail.empty()) printf("%s%s%s", RED, detail.c_str(), RESET);
}

int main(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        if (std::string(argv[i]) == "-verbose") g_verbose = true;
        if (std::string(argv[i]) == "-fast") {
            // 1 Tishri of year -32768 through the day before 1 Tishri 32768.
            g_rd_lo = hebrew_reference::to_rd(INT16_MIN, 0, 1);
            g_rd_hi = hebrew_reference::to_rd(INT16_MAX + 1, 0, 1) - 1;
        }
    }

    table_header();

    run<hebrew_benjoffe>("benjoffe");
    run<hebrew_hdate>("hdate");
    run<hebrew_hdate_cached>("hdate_cached");
    run<hebrew_icu>("icu");
    run<hebrew_icu_cached>("icu_cached");
#ifdef ENABLE_ICU4X
    run<hebrew_icu4x_calc>("icu4x_calc");
    run<hebrew_icu4x_capi>("icu4x_capi");
#endif
    run<hebrew_libhdate>("libhdate");
    run<hebrew_mushinsky>("mushinsky");
    run<hebrew_reingold>("reingold");
    run<hebrew_shapir>("shapir");
    run<hebrew_ydate>("ydate");

    return 0;
}
