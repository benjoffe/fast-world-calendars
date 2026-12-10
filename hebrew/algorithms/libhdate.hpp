// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-SnippetCopyrightText: 1984-2003 Amos Shapir
// SPDX-SnippetCopyrightText: 2004-2007 Yaacov Zamir

#ifndef HEBREW_LIBHDATE_HPP
#define HEBREW_LIBHDATE_HPP

// Faithful C++ port of libhdate's hdate_julian.c (GPL-3.0-or-later).
// Source: https://sourceforge.net/p/libhdate/code/HEAD/tree/trunk/libhdate/src/hdate_julian.c
// Copyright (C) 1984-2003 Amos Shapir, 2004-2007 Yaacov Zamir.
//
// libhdate works internally in Julian Day Numbers (JD). RD = JD - 1721425.
// (Verified: hdate_gdate_to_jd(1,1,1) = 1721426 → RD 1 = 1 Jan 0001 Gregorian.)
//
// Month numbering is libhdate's native convention (as emitted by
// hdate_jd_to_hdate):
//     non-leap:  Tishrei=1, Cheshvan=2, Kislev=3, ..., Adar=6,
//                Nisan=7, ..., Elul=12
//     leap:      Tishrei=1, ..., Shevat=5, Nisan=7, ..., Elul=12,
//                AdarI=13, AdarII=14           (month 6 unused in leap)

#include "hebrew/common.h"
#include <stdint.h>

struct hebrew_libhdate {

    // Month numbering scheme, used by the tests to normalise months.
    static constexpr HebrewMonths MONTHS = HebrewMonths::libhdate;

    static constexpr int32_t HOUR  = 1080;
    static constexpr int32_t DAY   = 24 * HOUR;
    static constexpr int32_t WEEK  = 7 * DAY;
    static constexpr int32_t MONTH = DAY + 12 * HOUR + 793;   // Tikun

    static constexpr int32_t Mparts(int32_t h, int32_t p) { return h * HOUR + p; }

    // JD of RD 1 is 1721426; so RD = JD - 1721425.
    static constexpr int32_t JD_OFFSET = 1721425;

    // Days since 1 Tishri 3744 (anchor molad). Faithful to the original.
    static inline int32_t days_from_3744(int32_t hebrew_year) {
        int32_t years_from_3744;
        int32_t molad_3744;
        int32_t leap_months;
        int32_t leap_left;
        int32_t months;
        int32_t parts;
        int32_t days;
        int32_t parts_left_in_week;
        int32_t parts_left_in_day;
        int32_t week_day;

        /* Start point for calculation is Molad new year 3744 (16BC) */
        years_from_3744 = hebrew_year - 3744;
        molad_3744 = Mparts(1 + 6, 779);                     /* Molad 3744 + 6 hours */

        /* Time in months */
        leap_months = (years_from_3744 * 7 + 1) / 19;        /* Number of leap months */
        leap_left   = (years_from_3744 * 7 + 1) % 19;        /* Months left of leap cycle */
        months      = years_from_3744 * 12 + leap_months;    /* Total number of months */

        /* Time in parts and days */
        parts = months * MONTH + molad_3744;                 /* Molad This year + 3744 */
        days  = months * 28 + parts / DAY - 2;               /* 28 days in month + corrections */

        /* Time left for round date in corrections */
        parts_left_in_week = parts % WEEK;                   /* 28 % 7 = 0 so only corrections count */
        parts_left_in_day  = parts % DAY;
        week_day = parts_left_in_week / DAY;

        /* Special cases of Molad Zaken */
        if ((leap_left < 12 && week_day == 3 && parts_left_in_day >= Mparts(9 + 6, 204)) ||
            (leap_left < 7  && week_day == 2 && parts_left_in_day >= Mparts(15 + 6, 589))) {
            days++, week_day++;
        }

        /* ADU */
        if (week_day == 1 || week_day == 4 || week_day == 6) {
            days++;
        }

        return days;
    }

    // JD → Gregorian (Fliegel–Van Flandern).
    static inline void jd_to_gdate(int32_t jd, int32_t& d, int32_t& m, int32_t& y) {
        int32_t l, n, i, j;
        l = jd + 68569;
        n = (4 * l) / 146097;
        l = l - (146097 * n + 3) / 4;
        i = (4000 * (l + 1)) / 1461001;
        l = l - (1461 * i) / 4 + 31;
        j = (80 * l) / 2447;
        d = l - (2447 * j) / 80;
        l = j / 11;
        m = j + 2 - (12 * l);
        y = 100 * (n - 49) + i + l;
    }

    // Hebrew → JD. Month 1..14 (libhdate native, 13=AdarI, 14=AdarII).
    static inline int32_t hdate_to_jd(int32_t day, int32_t month, int32_t year) {
        int32_t length_of_year;
        int32_t jd;
        int32_t days_from_3744_;

        /* Adjust for leap year */
        if (month == 13) {
            month = 6;
        }
        if (month == 14) {
            month = 6;
            day += 30;
        }

        /* Calculate days since 1,1,3744 */
        days_from_3744_ = days_from_3744(year);
        day = days_from_3744_ + (59 * (month - 1) + 1) / 2 + day;

        /* length of year */
        length_of_year = days_from_3744(year + 1) - days_from_3744_;

        /* Special cases for this year */
        if (length_of_year % 10 > 4 && month > 2) day++;   /* long Heshvan */
        if (length_of_year % 10 < 4 && month > 3) day--;   /* short Kislev */
        if (length_of_year > 365 && month > 6)    day += 30; /* leap year */

        /* adjust to julian */
        jd = day + 1715118;

        return jd;
    }

    static inline int32_t to_rd(int32_t year, uint32_t month, uint32_t day) {
        return hdate_to_jd(int32_t(day), int32_t(month), year) - JD_OFFSET;
    }

    // JD → Hebrew (libhdate native numbering).
    static inline hebrew_date_t from_rd(int32_t rd) {
        const int32_t jd = rd + JD_OFFSET;

        int32_t gd_day, gd_month, gd_year;
        jd_to_gdate(jd, gd_day, gd_month, gd_year);

        /* Guess Hebrew year is Gregorian year + 3760 */
        int32_t year = gd_year + 3760;

        int32_t internal_jd_tishrey1           = days_from_3744(year)     + 1715119;
        int32_t internal_jd_tishrey1_next_year = days_from_3744(year + 1) + 1715119;

        /* Check if computed year was underestimated */
        if (internal_jd_tishrey1_next_year <= jd) {
            year = year + 1;
            internal_jd_tishrey1 = internal_jd_tishrey1_next_year;
            internal_jd_tishrey1_next_year = days_from_3744(year + 1) + 1715119;
        }

        const int32_t size_of_year = internal_jd_tishrey1_next_year - internal_jd_tishrey1;

        /* days into this year, first month 0..29 */
        int32_t days = jd - internal_jd_tishrey1;

        int32_t month, day;

        /* last 8 months always have 236 days */
        if (days >= (size_of_year - 236)) {
            days = days - (size_of_year - 236);
            month = days * 2 / 59;
            day = days - (month * 59 + 1) / 2 + 1;

            month = month + 4 + 1;

            /* if leap */
            if (size_of_year > 355 && month <= 6) {
                month = month + 8;
            }
        } else {
            /* Special cases for this year */
            if (size_of_year % 10 > 4 && days == 59) {              /* long Heshvan (day 30) */
                month = 1;
                day = 30;
            } else if (size_of_year % 10 > 4 && days > 59) {        /* long Heshvan */
                month = (days - 1) * 2 / 59;
                day = days - (month * 59 + 1) / 2;
            } else if (size_of_year % 10 < 4 && days > 87) {        /* short Kislev */
                month = (days + 1) * 2 / 59;
                day = days - (month * 59 + 1) / 2 + 2;
            } else {                                                /* regular months */
                month = days * 2 / 59;
                day = days - (month * 59 + 1) / 2 + 1;
            }

            month = month + 1;
        }

        return hebrew_date_t{ year, uint32_t(month), uint32_t(day) };
    }

}; // struct hebrew_libhdate

#endif // HEBREW_LIBHDATE_HPP
