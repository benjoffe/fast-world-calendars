// MIT License

// Copyright (c) 2026 - Ben Joffe <https://www.benjoffe.com/>

// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:

// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.

// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#ifndef HEBREW_BENJOFFE_HPP
#define HEBREW_BENJOFFE_HPP

#include <tuple>

#include "hebrew/common.h"

struct hebrew_benjoffe {

    // Month numbering scheme, used by the tests to normalise months.
    static constexpr HebrewMonths MONTHS = HebrewMonths::civil;

    /*****************/
    /**  Constants  **/
    /*****************/

    // The day before 1 Tishri 1 AM (which is RD -1373427).
    // RD 1 = 1 Jan 0001 proleptic Gregorian.
    static constexpr int32_t EPOCH = -1373428;

    // Chalakim per-day (per definition)
    static constexpr uint32_t CPDAY = 24 * 1080; // 25920
    // Excess Chalakim per lunar month above 29 days (per definition)
    static constexpr uint32_t MFRAC = 12 * 1080 + 793; // 13753
    // Whole weeks, measured in days of 2^16 months of excess chalakim
    static constexpr uint32_t CHREM = (MFRAC << 16) / (CPDAY * 7) * 7; // 34769

    // Fixed-point multiplier to estimate a year from a day.
    // Per definition:
    // * 235 months per 19 years.
    // * 29 days and MFRAC parts.
    static constexpr uint64_t YEAR_NUM = 235ull * (29 * CPDAY + MFRAC);
    static constexpr uint64_t YEAR_DEN = 19ull * CPDAY;
    static constexpr uint32_t D_TO_YEAR = (YEAR_DEN << 40) / YEAR_NUM + 1;

    // CYCLES_M and CYCLES_D relate to the periods separating Hebrew calendar
    // years that begin on a Monday with d_r = 0.
    // There are 47 such years per full cycle of the Hebrew calendar.
    // 9 cycles puts everything we need into the positive domain.
    static constexpr uint32_t CYCLES = 47 * 9;
    static constexpr uint32_t CYCLES_M = 181440 * 19;
    static constexpr uint32_t CYCLES_D = 5358031;

    // Constants below shift the epoch back to Hebrew year:
    // -8031 - CYCLES_M * CYCLES / 235. Such a year starts on a Monday
    // with d_r = 0, which removes the need for any additive constants
    // required in the Chalakim calculation.
    // SHIFT_M = 1,460,120,658; SHIFT_D = 2,269,380,917
    static constexpr int32_t SHIFT_M = 1887378 + CYCLES_M * CYCLES;
    static constexpr int32_t SHIFT_D = 2933804 + CYCLES_D * CYCLES;

    /*****************************/
    /**  Helper Math Functions  **/
    /*****************************/

    // Faster: x % 7
    // Accurate for d: 0..178,956,972
    // i.e. about 4.16% of the 32-bit range, but sufficient for
    // the algorithm, the input scales lower than that as we feed
    // in the month + remainder, rather than the actual day number
    // (i.e. ~d/29 ~= 3.45% scale).
    // See: https://www.benjoffe.com/fast-day-of-week#fn=u32_narrow
    static inline uint32_t fast_mod_7(uint32_t d) {
       const uint32_t M = (1ull << 32) / 7 + 1; // 613,566,757
       return (d * M) >> 29; // top 3 bits
    }

    // Faster: x / 19
    // Only accurate over ~88% of 32-bit range, but sufficient
    // for the algorithm as the input scales at less than ~65% of
    // the day-count (235 / mean-year-length).
    static inline uint32_t fast_div_19(uint32_t x) {
        const uint32_t M = (1ull << 35) / 19 + 1; // 1,808,407,283
        return (uint64_t) x * M >> 35;
    }

    /********************************/
    /**  Helper Utility Functions  **/
    /********************************/

    // Days from EPOCH to the first day of `year`
    static inline int32_t year_to_rd(int32_t year) {

        // Metonic cycle (235 months per 19 years):
        const uint32_t m   = year * 235 + SHIFT_M;
        const uint32_t mon = fast_div_19(m);
        const uint32_t m_r = m - 19 * mon;

        // Chalakim cycle:
        const uint32_t mhi = mon / 65536; // upper 16 bits
        const uint32_t d   = mon * MFRAC - mhi * (CHREM * CPDAY);
        const uint32_t d_d = d / CPDAY;
        const uint32_t d_r = d % CPDAY;

        // Weekday cycle (Mon..Sun -> 0..6):
        const uint32_t weekday = fast_mod_7(mon + d_d);

        // Molad (lunar logic), only for Mon/Tue but always check both:
        const uint32_t mon_bump = (m_r <  7 && d_r >= 23269);
        const uint32_t tue_bump = (m_r < 12 && d_r >= 16404) * 2;

        // Shift by weekday or lunar logic:
        const uint32_t wkd_bump = 1 - (weekday % 2);
        const uint32_t mol_bump = weekday ? tue_bump : mon_bump;
        const uint32_t bump = weekday > 1 ? wkd_bump : mol_bump;

        // Day constructed off the critical path:
        const uint32_t day = mon * 29 + mhi * CHREM + d_d;

        // Combine results:
        return day - SHIFT_D + bump;
    }

    // Convert a rata-die and year to day-of-year.
    // Result is unsigned. If year is correct: [0, year_size-1]
    // If the rata-die fell the year before, then the return value
    // will be a large wrap-around value (2^32 - 1 - k), where k < 385.
    static inline uint32_t rd_year_to_doy(int32_t rd, int32_t year) {
        // Cast inputs to unsigned first to avoid undefined behaviour in C++
        return (uint32_t)rd - (uint32_t)EPOCH - (uint32_t)year_to_rd(year);
    }

    // Hebrew `rd` (rata-die) to:
    // `year` (Hebrew year), `len` (year length), `doy` (day-of-year)
    static inline auto rd_to_year_len_doy(int32_t rd) {

        // Obtain an estimate of the year.
        // Does not need to be 100% accurate, it can undershoot slightly as the
        // later steps correct for that case; but it should never overshoot.
        // Add approx. one year to `days` due to day 0 corresponding to year 1.
        // Full 32-bit range working offsets: 333..362; near mid-point chosen.
        // SHIFT = 962873
        static constexpr int32_t SHIFT = ((347ll - EPOCH) * D_TO_YEAR) >> 32;
        const int32_t offset = (int64_t)rd * D_TO_YEAR >> 32;
        const int32_t est_year = (offset + SHIFT) >> 8;

        // The below two function calls can be auto-vectorised by the compiler,
        // as they are branchless, 32-bit, and independent.
        const uint32_t doy0 = rd_year_to_doy(rd, est_year);
        const uint32_t doy1 = rd_year_to_doy(rd, est_year + 1);

        // Determine if our estimated year was correct:
        // (doy1 underflows to a huge value if was not)
        const bool undershot = doy1 < 385;

        const int32_t year = est_year + undershot;
        const uint32_t len = doy0 - doy1;
        const uint32_t doy = undershot ? doy1 : doy0;

        return std::tuple<int32_t, uint32_t, uint32_t>{ year, len, doy };
    }
    
    // Hebrew `doy` (day-of-year) and `len` (year length)
    // to Hebrew `mon` (month) and `day` (day of month).
    //
    // Modulus of 256 and 65536 are bit-shifts of 8 and 16 respectively,
    // chosen specifically as they provide speed benefits on x86.
    //
    // Valid range of various constants:
    // +------------+---------------------------------+
    // | Scale      |  Addition (for calculating `n`) |
    // +------------+---------------------------------+
    // | 2217       |  62090 .. 62138                 |
    // | 2218       |  62048 .. 62059                 |
    // +------------+---------------------------------+
    static inline auto get_month_day(uint32_t doy, uint32_t len) {
        const uint32_t k = doy < 88 ? 239 : 187;
        const uint32_t p = (len * k) % 256;
        const uint32_t n = doy * 2218 + 62048 + p * 32;
        const uint32_t mon = (n / 65536);
        const uint32_t day = (n % 65536) / 2218 + 1;
        return std::pair<uint32_t, uint32_t>{ mon, day };
    }

    /*****************************/
    /**  Main Public Functions  **/
    /*****************************/

    // Convert a rata-die to year, month, day
    // Accurate over full 32-bit range.
    static inline hebrew_date_t from_rd(int32_t rd) {

        auto [year, len, doy] = rd_to_year_len_doy(rd);

        auto [mon, day] = get_month_day(doy, len);

        return hebrew_date_t{ year, mon, day };
    }

    // Hebrew year to year-length [353, 354, 355, 383, 384, 385]
    static inline uint32_t year_size(int32_t year) {
        return year_to_rd(year + 1) - year_to_rd(year);
    }
 
    // Hebrew month and year-length to days-in-month
    // Follows an alternating pattern of 30, 29, 30, 29... etc.
    // except for the following cases which have inverted month lengths:
    // A) Month 6 onwards for "leap" years (month count: 13)
    // B) Anomolous months, being:
    //    - Month 2 for "complete" years (year lengths: 355 & 385)
    //    - Month 3 for "deficient" years (year lengths: 353 & 383)
    static inline uint32_t month_size(uint32_t month, uint32_t len) {

        // Adjust Adar I onwards
        const bool leap_adj = month >= 6 && len > 355;

        // Anomalous month: 353/383 → 3, 355/385 → 2, 354/384 → 0 (none)
        const bool type_adj = month == (len * 0x44280000u >> 30);
        
        return 29 + ((month & 1) ^ (leap_adj || type_adj));
    }

    // Fast path to check if a year is a leap year (13 months)
    // Implements: (7 * year + 1) MOD 19 < 7;
    // Provides accurate results over the year range:
    // -536,838,161 ... 536,903,679
    // This exceeds the 32-bit rata-die range (approx. ±5.88m years).
    // Tested and benched separately in the `metonic` folder.
    // For full range: add (year >> 2) to the left-hand side.
    static inline bool is_leap(int32_t year) {
        constexpr uint32_t MUL = (7ull << 32) / 19;
        constexpr uint32_t A = 0x14360000;
        return (uint32_t) year * MUL + A < MUL;
    }

    // Hebrew year, month and day to rata-die
    static inline int32_t to_rd(int32_t year, uint32_t month, uint32_t day) {
        
        // Below two calls are auto-vectorised, and form the critical path:
        const int32_t  y    = year_to_rd(year);
        const uint32_t len  = year_to_rd(year + 1) - y;

        // `m` computed off the critical path:
        const bool     leap = is_leap(year);
        const uint32_t m    = (month * 945 - 926 + leap * 8) / 32;

        // `(5 - month*2)` computed off the critical path:
        const int32_t  type = len - (leap ? 384 : 354); // -1, 0, +1
        const int32_t  d    = (int32_t)(5 - month*2) < type ? day + type : day;

        // Sum of contributions from year, month and day, where:
        // - month (`m`) absorbs the leap adjustment;
        // - day (`d`) absorbs the deficient/complete adjustment;
        // - the constant absorbs the 1-indexed day.
        return (EPOCH-1) + y + m + d;
    }


    /*************************/
    /**  Date Manipulation  **/
    /*************************/

    static inline hebrew_date_t clamp_day(hebrew_date_t ymd) {
        const uint32_t max_day = month_size(ymd.month, year_size(ymd.year));
        const uint32_t day = ymd.day > max_day ? max_day : ymd.day;

        return hebrew_date_t{ymd.year, ymd.month, day};
    }

    static inline hebrew_date_t add_years(hebrew_date_t ymd, int32_t delta) {
        const int32_t new_year = ymd.year + delta;
        const bool old_leap = is_leap(ymd.year);
        const bool new_leap = is_leap(new_year);
        const uint32_t new_month = ymd.month + (ymd.month >= 6 + old_leap ?
                                                new_leap - old_leap : 0);
        
        return clamp_day(hebrew_date_t{new_year, new_month, ymd.day});
    }

    /** Additional math functions for `add_months` functions. **/

    // Fast floor division by 19.
    // (rounds towards negative infinity).
    // Accurate over the full signed 32-bit range.
    // https://www.benjoffe.com/fast-floordiv#fn=i32_19
    static inline int32_t floordiv_19(int32_t x) {
        const int32_t M = ((1ll << 35) / 19 + 1); // 1808407283
        const int32_t m = M + (x >> 31);
        return (int64_t) x * m >> 35;
    }

    // Fast floor division by 235.
    // (rounds towards negative infinity).
    // Accurate over the full signed 32-bit range.
    // See: https://www.benjoffe.com/fast-floordiv#fn=i32_235
    static inline int32_t floordiv_235(int32_t x) {
        const int32_t M = ((1ll << 38) / 235); // 1169693221
        const int32_t t = x + (uint32_t(x) < 0x7FFFFFFF);
        return (int64_t) t * M >> 38;
    }

    static inline uint32_t floormod_235(int32_t x) {
        return x - floordiv_235(x) * 235;
    }

    static inline hebrew_date_t add_months(hebrew_date_t ymd, int32_t delta) {

        const int32_t  n = floordiv_19(235 * ymd.year + 469);
        const int32_t  t = (n + ymd.month + delta) * 19;
        const int32_t  q = floordiv_235(t);
        const uint32_t r = floormod_235(t);

        const int32_t  new_year = q - 2;
        const uint32_t new_month = r / 19 + 1;

        return clamp_day(hebrew_date_t{new_year, new_month, ymd.day});
    }

    static inline hebrew_date_t add_days(hebrew_date_t ymd, int32_t delta) {
        const int32_t rd = to_rd(ymd.year, ymd.month, ymd.day);
        return from_rd(rd + delta);
    }

}; // struct hebrew_benjoffe

#endif // HEBREW_BENJOFFE_HPP
