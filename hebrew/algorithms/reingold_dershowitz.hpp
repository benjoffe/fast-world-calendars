// SPDX-License-Identifier: Apache-2.0
// SPDX-SnippetCopyrightText: Edward M. Reingold and Nachum Dershowitz

#ifndef HEBREW_REINGOLD_DERSHOWITZ_HPP
#define HEBREW_REINGOLD_DERSHOWITZ_HPP

// Faithful C++ port of the lisp code found in Calendrical Calculations Ultimate Edition.
// The authors publish this lisp code under Apache-2.0 as calendar.l in:
// https://github.com/EdReingold/calendar-code2
// Traditional month numbering: Nisan=1, ..., Elul=6, Tishri=7, ..., Adar/AdarI=12, [AdarII=13 leap].
// 
// Changes from the lisp code as required for porting to C++ are:
// - Arbitrary-precision integers are int64_t, which covers the full 32-bit rata-die range.
// - quotient / mod are floor_div (util/_floor_div.hpp), and x - floor_div(x) * d.
// - The rational division by 35975351/98496 is written as (x * 98496) floor_div 35975351.
// - The sum, final and next macros are written as the loops they expand to.
// - hebrew-epoch is the precomputed constant rather than a call to fixed-from-julian.

#include "hebrew/common.h"
#include "util/_floor_div.hpp"

struct hebrew_reingold {

    // Month numbering scheme, used by the tests to normalise months.
    static constexpr HebrewMonths MONTHS = HebrewMonths::traditional;

    static constexpr int32_t NISAN      = 1;
    static constexpr int32_t IYYAR      = 2;
    static constexpr int32_t TAMMUZ     = 4;
    static constexpr int32_t ELUL       = 6;
    static constexpr int32_t TISHRI     = 7;
    static constexpr int32_t MARHESHVAN = 8;
    static constexpr int32_t KISLEV     = 9;
    static constexpr int32_t TEVET      = 10;
    static constexpr int32_t ADAR       = 12;
    static constexpr int32_t ADARII     = 13;

    // hebrew-epoch: (fixed-from-julian (julian-date (bce 3761) october 7))
    static constexpr int32_t EPOCH = -1373427;

    // hebrew-leap-year?
    static inline bool is_leap(int32_t year) {
        const int32_t x = 7 * year + 1;
        return x - floor_div<19>(x) * 19 < 7;
    }

    // last-month-of-hebrew-year
    static inline int32_t last_month_of_year(int32_t year) {
        return is_leap(year) ? ADARII : ADAR;
    }

    // hebrew-calendar-elapsed-days
    static inline int64_t elapsed_days(int32_t year) {
        const int64_t months_elapsed = floor_div<int64_t(19)>(235 * int64_t(year) - 234);
        const int64_t parts_elapsed  = 12084 + 13753 * months_elapsed;
        const int64_t days = 29 * months_elapsed + floor_div<int64_t(25920)>(parts_elapsed);
        const int64_t x = 3 * (days + 1);
        return (x - floor_div<int64_t(7)>(x) * 7 < 3) ? days + 1 : days;
    }

    // hebrew-year-length-correction
    static inline int64_t year_length_correction(int32_t year) {
        const int64_t ny0 = elapsed_days(year - 1);
        const int64_t ny1 = elapsed_days(year);
        const int64_t ny2 = elapsed_days(year + 1);
        if (ny2 - ny1 == 356) return 2;
        if (ny1 - ny0 == 382) return 1;
        return 0;
    }

    // hebrew-new-year
    static inline int64_t new_year(int32_t year) {
        return EPOCH + elapsed_days(year) + year_length_correction(year);
    }

    // days-in-hebrew-year
    static inline uint32_t year_size(int32_t year) {
        return new_year(year + 1) - new_year(year);
    }

    // long-marheshvan?
    static inline bool long_marheshvan(int32_t year) {
        const uint32_t days = year_size(year);
        return days == 355 || days == 385;
    }

    // short-kislev?
    static inline bool short_kislev(int32_t year) {
        const uint32_t days = year_size(year);
        return days == 353 || days == 383;
    }

    // last-day-of-hebrew-month
    static inline uint32_t last_day_of_month(int32_t year, int32_t month) {
        if (month == IYYAR || month == TAMMUZ || month == ELUL || month == TEVET || month == ADARII ||
            (month == ADAR && !is_leap(year)) ||
            (month == MARHESHVAN && !long_marheshvan(year)) ||
            (month == KISLEV && short_kislev(year)))
            return 29;
        return 30;
    }

    // fixed-from-hebrew
    static inline int64_t to_abs(int32_t month, int32_t day, int32_t year) {
        int64_t n = new_year(year) + day - 1;
        if (month < TISHRI) {
            for (int32_t m = TISHRI; m <= last_month_of_year(year); m++)
                n += last_day_of_month(year, m);
            for (int32_t m = NISAN; m < month; m++)
                n += last_day_of_month(year, m);
        } else {
            for (int32_t m = TISHRI; m < month; m++)
                n += last_day_of_month(year, m);
        }
        return n;
    }

    static inline int32_t to_rd(int32_t year, uint32_t month, uint32_t day) {
        return int32_t(to_abs(month, day, year));
    }

    // hebrew-from-fixed
    static inline hebrew_date_t from_rd(int32_t date) {
        const int64_t approx = 1 + floor_div<int64_t(35975351)>((int64_t(date) - EPOCH) * 98496);

        // (final y (1- approx) (<= (hebrew-new-year y) date))
        int32_t y = int32_t(approx - 1);
        while (new_year(y) <= date) y++;
        const int32_t year = y - 1;

        const int32_t start = date < to_abs(NISAN, 1, year) ? TISHRI : NISAN;

        // (next m start (<= date (fixed-from-hebrew (hebrew-date year m (last-day-of-hebrew-month year m)))))
        int32_t month = start;
        while (!(date <= to_abs(month, last_day_of_month(year, month), year))) month++;

        const int64_t day = 1 + date - to_abs(month, 1, year);

        return hebrew_date_t{ year, uint32_t(month), uint32_t(day) };
    }

}; // struct hebrew_reingold

#endif // HEBREW_REINGOLD_DERSHOWITZ_HPP
