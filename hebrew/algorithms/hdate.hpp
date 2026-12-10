// SPDX-License-Identifier: GPL-2.0-or-later
// SPDX-SnippetCopyrightText: 2022 Michael J. Radwin
// SPDX-SnippetCopyrightText: 1994-2004 Danny Sadinoff

#ifndef HEBREW_HDATE_HPP
#define HEBREW_HDATE_HPP

// Faithful C++ port of https://github.com/hebcal/hdate (Go implementation by
// Michael J. Radwin, derived from Danny Sadinoff's C hebcal, GPL-2.0-or-later).
//
// Uses traditional month numbering: Nisan=1..Elul=6, Tishri=7..Adar/Adar1=12,
// Adar2=13 (leap years only).

#include "hebrew/common.h"
#include <utility>

struct hebrew_hdate {

    // Month numbering scheme, used by the tests to normalise months.
    static constexpr HebrewMonths MONTHS = HebrewMonths::traditional;

    // hdate's Epoch = -1373428, the R.D. of the day before 1 Tishri 1. This is
    // the same value as HEBREW_EPOCH in common.h; hdate keeps its own constant
    // so the code matches the Go original line-for-line.
    static constexpr int64_t EPOCH = -1373428;

    // IsLeapYear
    static inline bool is_leap(int32_t year) {
        return (1 + int64_t(year) * 7) % 19 < 7;
    }

    // elapsedDays0: days from the Sunday before the start of the Hebrew
    // calendar to the mean conjunction of Tishrei in the given Hebrew year.
    static inline int64_t elapsed_days(int32_t year) {
        int64_t prevYear = int64_t(year) - 1;
        int64_t mElapsed = 235 * (prevYear / 19) +
            12 * (prevYear % 19) +
            (((prevYear % 19) * 7 + 1) / 19);

        int64_t pElapsed = 204 + 793 * (mElapsed % 1080);

        int64_t hElapsed = 5 +
            12 * mElapsed +
            793 * (mElapsed / 1080) +
            (pElapsed / 1080);

        int64_t parts = (pElapsed % 1080) + 1080 * (hElapsed % 24);

        int64_t day = 1 + 29 * mElapsed + (hElapsed / 24);

        int64_t altDay = day;

        if ((parts >= 19440) ||
            (((day % 7) == 2) && (parts >= 9924) && !is_leap(year)) ||
            (((day % 7) == 1) && (parts >= 16789) && is_leap(int32_t(prevYear)))) {
            altDay = day + 1;
        }

        if (altDay % 7 == 0 || altDay % 7 == 3 || altDay % 7 == 5) {
            return altDay + 1;
        }
        return altDay;
    }

    // Year-type: 0..2 common (353,354,355), 3..5 leap (383,384,385).
    static constexpr int year_type(int daysInYear) {
        int t = daysInYear % 10 - 3;
        if (daysInYear > 355) t += 3;
        return t;
    }

    // month_size for traditional month numbering (1..13).
    static constexpr int days_in_month_t(int t, int m) {
        // Mirrors the init() loop in tables.go, computed inline.
        bool leap          = t >= 3;
        int  len           = 353 + (t % 3) + 30 * (t / 3);
        bool longCheshvan  = (len % 10) == 5;
        bool shortKislev   = (len % 10) == 3;
        int days = 30;
        switch (m) {
            case 2: case 4: case 6: case 10: case 13: days = 29; break;
            case 12: if (!leap) days = 29; break; // plain Adar
            case 8:  if (!longCheshvan) days = 29; break; // Cheshvan
            case 9:  if (shortKislev)   days = 29; break; // Kislev
            default: break;
        }
        return days;
    }

    // month_offset: days from Tishrei 1 (start of year) to the first of
    // month m (traditional numbering) in a year of type t.
    static constexpr int month_offset_t(int t, int m) {
        bool leap = t >= 3;
        int lastMonth = leap ? 13 : 12;
        int offset = 0;
        if (m < 7) {
            for (int x = 7; x <= lastMonth; x++) offset += days_in_month_t(t, x);
            for (int x = 1; x < m; x++)         offset += days_in_month_t(t, x);
        } else {
            for (int x = 7; x < m; x++)         offset += days_in_month_t(t, x);
        }
        return offset;
    }

    // Precomputed tables indexed by [year_type][month]. Months 1..13.
    struct Tables {
        int8_t  daysInMonth[6][14]  = {};
        int16_t monthOffset [6][15] = {};
        int8_t  monthByDoy  [6][385] = {}; // 0-based day-of-year -> traditional month
        constexpr Tables() {
            for (int t = 0; t < 6; t++) {
                bool leap = t >= 3;
                int lastMonth = leap ? 13 : 12;
                for (int m = 1; m <= 13; m++) {
                    daysInMonth[t][m] = int8_t(days_in_month_t(t, m));
                }
                for (int m = 0; m <= 14; m++) {
                    monthOffset[t][m] = int16_t(month_offset_t(t, m));
                }
                for (int i = 0; i < 385; i++) monthByDoy[t][i] = 0;
                auto fill = [&](int m) {
                    int off = monthOffset[t][m];
                    for (int i = 0; i < daysInMonth[t][m]; i++)
                        monthByDoy[t][off + i] = int8_t(m);
                };
                for (int m = 7; m <= lastMonth; m++) fill(m);
                for (int m = 1; m <= 6; m++)         fill(m);
            }
        }
    };
    static inline const Tables& tables() {
        static constexpr Tables t{};
        return t;
    }

    static constexpr double avgHebrewYearDays = 365.24682220597794;

    // monthOffset
    static inline int64_t month_offset(int t, int m) {
        if (m < 0 || m > 14) {
            // Out of the tabulated range; Go falls back to summing.
            return month_offset_t(t, m);
        }
        return tables().monthOffset[t][m];
    }

    // yearInfo
    static inline std::pair<int64_t, int> year_info(int32_t year) {
        int64_t elapsed = elapsed_days(year);
        return { elapsed, year_type(int(elapsed_days(year + 1) - elapsed)) };
    }

    // newYear
    static inline int64_t new_year(int32_t year) {
        return EPOCH + elapsed_days(year);
    }

    static inline uint32_t year_size(int32_t year) {
        return int32_t(elapsed_days(year + 1) - elapsed_days(year));
    }

    static inline uint32_t month_size(uint32_t month, uint32_t len) {
        int t = year_type(len);
        return tables().daysInMonth[t][month];
    }

    // ToRD
    static inline int32_t to_rd(int32_t year, uint32_t month, uint32_t day) {
        auto [elapsed, t] = year_info(year);
        return int32_t(EPOCH + elapsed + month_offset(t, int(month)) + int64_t(day) - 1);
    }

    // FromRD
    static inline hebrew_date_t from_rd(int32_t rd) {
        int64_t rataDie = rd;
        // Estimate year by mean year length, then correct.
        int32_t year = int32_t(double(rataDie - EPOCH) / avgHebrewYearDays);
        if (year < 1) year = 1;
        while (year > 1 && new_year(year) > rataDie) year--;
        while (new_year(year + 1) <= rataDie) year++;

        auto [elapsed, t] = year_info(year);
        int dayOfYear = int(rataDie - (EPOCH + elapsed)); // 0-based
        int month = tables().monthByDoy[t][dayOfYear];
        int day   = dayOfYear - tables().monthOffset[t][month] + 1;
        return hebrew_date_t{ year, uint32_t(month), uint32_t(day) };
    }

}; // struct hebrew_hdate

#endif // HEBREW_HDATE_HPP
