// SPDX-License-Identifier: Unicode-3.0
// SPDX-SnippetCopyrightText: 2016 and later: Unicode, Inc. and others.
// SPDX-SnippetCopyrightText: 2003-2016, International Business Machines Corporation and others.
// © 2016 and later: Unicode, Inc. and others.
// License & terms of use: http://www.unicode.org/copyright.html
/*
******************************************************************************
* Copyright (C) 2003-2016, International Business Machines Corporation
* and others. All Rights Reserved.
******************************************************************************
*
* File HEBRWCAL.CPP
*
* Modification History:
*
*   Date        Name        Description
*   12/03/2003  srl         ported from java HebrewCalendar
*****************************************************************************
*/

// Modified from original source (ICU 79.1):
// https://github.com/unicode-org/icu/blob/release-79.1/icu4c/source/i18n/hebrwcal.cpp
//
// Changes relate to mapping API to local conventions (RD days rather than
// Julian day, struct return rather than internalSet() fields) and isolating
// only the core algorithmic work (cache, error-status plumbing, locale
// handling, out-of-range-month normalisation loops and the string-name /
// exception machinery removed).

#ifndef HEBREW_ICU_HPP
#define HEBREW_ICU_HPP

#include <cmath>

#include "hebrew/common.h"

struct hebrew_icu {

    // Month numbering scheme, used by the tests to normalise months.
    static constexpr HebrewMonths MONTHS = HebrewMonths::icu;

    // Hebrew month ordinals (ICU `UCAL_*` constants, 0-based from Tishri).
    static constexpr uint32_t HESHVAN = 1;
    static constexpr uint32_t KISLEV  = 2;

    /**
    * The lengths of the Hebrew months.  This is complicated, because there
    * are three different types of years, or six if you count leap years.
    * Due to the rules for postponing the start of the year to avoid having
    * certain holidays fall on the sabbath, the year can end up being three
    * different lengths, called "deficient", "normal", and "complete".
    */
    static constexpr int8_t MONTH_LENGTH[13][3] = {
        // Deficient  Normal     Complete
        {   30,         30,         30     },           //Tishri
        {   29,         29,         30     },           //Heshvan
        {   29,         30,         30     },           //Kislev
        {   29,         29,         29     },           //Tevet
        {   30,         30,         30     },           //Shevat
        {   30,         30,         30     },           //Adar I (leap years only)
        {   29,         29,         29     },           //Adar
        {   30,         30,         30     },           //Nisan
        {   29,         29,         29     },           //Iyar
        {   30,         30,         30     },           //Sivan
        {   29,         29,         29     },           //Tammuz
        {   30,         30,         30     },           //Av
        {   29,         29,         29     },           //Elul
    };

    /**
    * The cumulative # of days to the end of each month in a non-leap year
    * Although this can be calculated from the MONTH_LENGTH table,
    * keeping it around separately makes some calculations a lot faster
    */
    static constexpr int16_t MONTH_START[14][3] = {
        // Deficient  Normal     Complete
        {    0,          0,          0  },          // (placeholder)
        {   30,         30,         30  },          // Tishri
        {   59,         59,         60  },          // Heshvan
        {   88,         89,         90  },          // Kislev
        {  117,        118,        119  },          // Tevet
        {  147,        148,        149  },          // Shevat
        {  147,        148,        149  },          // (Adar I placeholder)
        {  176,        177,        178  },          // Adar
        {  206,        207,        208  },          // Nisan
        {  235,        236,        237  },          // Iyar
        {  265,        266,        267  },          // Sivan
        {  294,        295,        296  },          // Tammuz
        {  324,        325,        326  },          // Av
        {  353,        354,        355  },          // Elul
    };

    /**
    * The cumulative # of days to the end of each month in a leap year
    */
    static constexpr int16_t LEAP_MONTH_START[14][3] = {
        // Deficient  Normal     Complete
        {    0,          0,          0  },          // (placeholder)
        {   30,         30,         30  },          // Tishri
        {   59,         59,         60  },          // Heshvan
        {   88,         89,         90  },          // Kislev
        {  117,        118,        119  },          // Tevet
        {  147,        148,        149  },          // Shevat
        {  177,        178,        179  },          // Adar I
        {  206,        207,        208  },          // Adar II
        {  236,        237,        238  },          // Nisan
        {  265,        266,        267  },          // Iyar
        {  295,        296,        297  },          // Sivan
        {  324,        325,        326  },          // Tammuz
        {  354,        355,        356  },          // Av
        {  383,        384,        385  },          // Elul
    };

    // There are 235 months in 19 years cycle.
    static constexpr int32_t MONTHS_IN_CYCLE = 235;
    static constexpr int32_t YEARS_IN_CYCLE  = 19;

    // Hebrew date calculations are performed in terms of days, hours, and
    // "parts" (or halakim), which are 1/1080 of an hour, or 3 1/3 seconds.
    static constexpr int32_t HOUR_PARTS = 1080;
    static constexpr int32_t DAY_PARTS  = 24 * HOUR_PARTS;

    // An approximate value for the length of a lunar month.
    // It is used to calculate the approximate year and month of a given
    // absolute date.
    static constexpr int32_t MONTH_DAYS  = 29;
    static constexpr int32_t MONTH_FRACT = 12 * HOUR_PARTS + 793;
    static constexpr int32_t MONTH_PARTS = MONTH_DAYS * DAY_PARTS + MONTH_FRACT;

    // The time of the new moon (in parts) on 1 Tishri, year 1 (the epoch)
    // counting from noon on the day before.  BAHARAD is an abbreviation of
    // Bet (Monday), Hey (5 hours from sunset), Resh-Daled (204).
    static constexpr int32_t BAHARAD = 11 * HOUR_PARTS + 204;

    /**
    * Determine whether a given Hebrew year is a leap year
    *
    * The rule here is that if (year % 19) == 0, 3, 6, 8, 11, 14, or 17.
    * The formula below performs the same test, believe it or not.
    */
    static inline bool is_leap(int32_t year) {
        int64_t x = ((year*12LL + 17) % YEARS_IN_CYCLE + YEARS_IN_CYCLE) % YEARS_IN_CYCLE;
        return x >= 12;
    }

    /**
    * Divide two integers, returning the floor of the quotient.
    * Unlike the built-in division, this is mathematically well-behaved.
    * E.g., -1/4 => 0 but floorDivide(-1,4) => -1.
    * Port of ICU's ClockMath::floorDivideInt64 (gregoimp.cpp).
    */
    static inline int64_t ClockMath_floorDivideInt64(int64_t numerator, int64_t denominator) {
        return (numerator >= 0) ?
            numerator / denominator : ((numerator + 1) / denominator) - 1;
    }

    /**
    * Divide two numbers, returning the floor of the quotient.
    * Port of ICU's inline ClockMath::floorDivide(double, double) (gregoimp.h).
    */
    static inline double ClockMath_floorDivide(double numerator, double denominator) {
        return std::floor(numerator / denominator);
    }

    /**
    * Finds the day # of the first day in the given Hebrew year.
    * To do this, we want to calculate the time of the Tishri 1 new moon
    * in that year.
    * <p>
    * The algorithm here is similar to ones described in a number of
    * references, including:
    * <ul>
    * <li>"Calendrical Calculations", by Nachum Dershowitz & Edward Reingold,
    *     Cambridge University Press, 1997, pages 85-91.
    *
    * <li>Hebrew Calendar Science and Myths,
    *     <a href="http://www.geocities.com/Athens/1584/">
    *     http://www.geocities.com/Athens/1584/</a>
    *
    * <li>The Calendar FAQ,
    *      <a href="http://www.faqs.org/faqs/calendars/faq/">
    *      http://www.faqs.org/faqs/calendars/faq/</a>
    * </ul>
    */
    static inline int32_t start_of_year(int32_t year) {
        // # of months before year
        int64_t months = ClockMath_floorDivideInt64(
            235LL * static_cast<int64_t>(year) - 234LL, 19LL);

        int64_t frac    = months * MONTH_FRACT + BAHARAD;      // Fractional part of day #
        int64_t fracDiv = ClockMath_floorDivideInt64(frac, DAY_PARTS);
        int64_t day     = months * 29LL + fracDiv;        // Whole # part of calculation
        frac            = frac - (fracDiv * DAY_PARTS);   // Time of day

        int32_t wd = static_cast<int32_t>((day % 7 + 7) % 7); // Day of week (0 == Monday)

        if (wd == 2 || wd == 4 || wd == 6) {
            // If the 1st is on Sun, Wed, or Fri, postpone to the next day
            day += 1;
            wd = static_cast<int32_t>((day % 7 + 7) % 7);
        } else if (wd == 1 && frac >= 15*HOUR_PARTS+204 && !is_leap(year) ) {
            // If the new moon falls after 3:11:20am (15h204p from the previous noon)
            // on a Tuesday and it is not a leap year, postpone by 2 days.
            // This prevents 356-day years.
            day += 2;
        }
        else if (wd == 0 && frac >= 21*HOUR_PARTS+589 && is_leap(year-1) ) {
            // If the new moon falls after 9:32:43 1/3am (21h589p from yesterday noon)
            // on a Monday and *last* year was a leap year, postpone by 1 day.
            // Prevents 382-day years.
            day += 1;
        }

        // Defensive INT32 range guard dropped — original raises
        // U_ILLEGAL_ARGUMENT_ERROR; omitted for more fair comparison.
        // if (day > INT32_MAX || day < INT32_MIN) { return 0; }

        return static_cast<int32_t>(day);
    }

    static inline int32_t days_in_year(int32_t eyear) {
        return start_of_year(eyear + 1) - start_of_year(eyear);
    }

    /**
    * Returns the type of a given year.
    *  0   "Deficient" year with 353 or 383 days
    *  1   "Normal"    year with 354 or 384 days
    *  2   "Complete"  year with 355 or 385 days
    */
    static inline int32_t year_type(int32_t year) {
        int32_t yearLength = days_in_year(year);

        if (yearLength > 380) {
            yearLength -= 30;        // Subtract length of leap month.
        }

        switch (yearLength) {
            case 353: return 0;
            case 354: return 1;
            case 355: return 2;
            // Illegal year length — original throws; we fall through to 1.
            default:  return 1;
        }
    }

    static inline int32_t months_in_year(int32_t year) {
        return is_leap(year) ? 13 : 12;
    }

    /**
    * Returns the length of the given month in the given year.
    * (ICU's handleGetMonthLength; out-of-range month normalisation loops
    * dropped — valid input is 0..12.)
    */
    static inline uint32_t month_size(uint32_t month, int32_t year) {
        switch (month) {
        case HESHVAN:
        case KISLEV:
            // These two month lengths can vary
            return MONTH_LENGTH[month][year_type(year)];

        default:
            // The rest are a fixed length
            return MONTH_LENGTH[month][0];
        }
    }

    /**
    * Subclasses may override this method to compute several fields
    * specific to each calendar system.  These are:
    *
    * <ul><li>ERA
    * <li>YEAR
    * <li>MONTH
    * <li>DAY_OF_MONTH
    * <li>DAY_OF_YEAR
    * <li>EXTENDED_YEAR</ul>
    *
    * Subclasses can refer to the DAY_OF_WEEK and DOW_LOCAL fields,
    * which will be set when this method is called.  Subclasses can
    * also call the getGregorianXxx() methods to obtain Gregorian
    * calendar equivalents for the given Julian day.
    */
    static inline hebrew_date_t from_rd(int32_t rd) {
        int32_t d = rd - HEBREW_EPOCH;
        double  m = ClockMath_floorDivide((d * static_cast<double>(DAY_PARTS)), static_cast<double>(MONTH_PARTS)); // Months (approx)
        int32_t year = static_cast<int32_t>(ClockMath_floorDivide((19. * m + 234.), 235.) + 1.);                   // Years (approx)
        int32_t ys   = start_of_year(year);                                                              // 1st day of year
        int32_t dayOfYear = d - ys;

        // Because of the postponement rules, it's possible to guess wrong.  Fix it.
        while (dayOfYear < 1) {
            year--;
            ys = start_of_year(year);
            dayOfYear = d - ys;
        }

        // Now figure out which month we're in, and the date within that month
        int32_t type   = year_type(year);
        bool    isLeap = is_leap(year);

        uint32_t month = 0;
        constexpr int32_t momax = sizeof(MONTH_START) / sizeof(MONTH_START[0]);
        while (month < momax &&
               dayOfYear > (isLeap ? LEAP_MONTH_START[month][type] : MONTH_START[month][type])) {
            month++;
        }
        // Out-of-range month guard dropped — original raises
        // U_ILLEGAL_ARGUMENT_ERROR; valid input (RDs in the normal range)
        // never trips it, so it is omitted for more fair comparison.
        // if (month >= momax || month <= 0) { return hebrew_date_t{0, 0, 0}; }
        month--;
        uint32_t dayOfMonth = dayOfYear - (isLeap ? LEAP_MONTH_START[month][type] : MONTH_START[month][type]);

        return hebrew_date_t{ year, month, dayOfMonth };
    }

    /**
    * Return JD of start of given month/year.
    */
    static inline int32_t to_rd(int32_t eyear, uint32_t month, uint32_t day) {
        // The original ICU has out-of-range month normalisation here
        // (handleComputeMonthStart, "Resolve out-of-range months"), but it only
        // exists for calendar-field flexibility. Valid input (0..12, as produced
        // by from_rd) never enters those paths, so they are dropped for benching.
        //   if (month <= -MONTHS_IN_CYCLE || month >= MONTHS_IN_CYCLE) { ... }
        //   while (month < 0)  month += months_in_year(--eyear);
        //   while (month > 12) month -= months_in_year(eyear++);

        int32_t d = start_of_year(eyear);

        if (month != 0) {
            int32_t type = year_type(eyear);
            if (is_leap(eyear)) {
                d += LEAP_MONTH_START[month][type];
            } else {
                d += MONTH_START[month][type];
            }
        }

        return HEBREW_EPOCH + d + day;
    }

    // Month ordinals used by the UCAL_MONTH / UCAL_ORDINAL_MONTH branch of add().
    static constexpr int32_t ADAR_1 = 5;
    static constexpr int32_t ELUL   = 12;

    // Overflow-checked 32-bit add; stand-in for ICU's uprv_add32_overflow.
    // Returns true on overflow.
    static inline bool add32_overflow(int32_t a, int32_t b, int32_t* out) {
        return __builtin_add_overflow(a, b, out);
    }

    /**
    * add(UCAL_MONTH / UCAL_ORDINAL_MONTH) from HebrewCalendar::add.
    *
    * We can't just do a set(MONTH, get(MONTH) + amount).  The
    * reason is ADAR_1.  Suppose amount is +2 and we land in
    * ADAR_1 -- then we have to bump to ADAR_2 aka ADAR.  But
    * if amount is -2 and we land in ADAR_1, then we have to
    * bump the other way -- down to SHEVAT.  - Alan 11/00
    *
    * Returns {0, 0, 0} where the original raises U_ILLEGAL_ARGUMENT_ERROR
    * (year overflow in the cycle fast-forward).
    */
    static inline hebrew_date_t add_months(hebrew_date_t d, int32_t amount) {
        int32_t  year  = d.year;
        int64_t  month = static_cast<int64_t>(d.month);
        uint32_t day   = d.day;
        bool    acrossAdar1;
        if (amount > 0) {
            acrossAdar1 = (month < ADAR_1); // started before ADAR_1?
            month += amount;
            // We know there are total 235 months in every 19 years. To speed
            // up the iteration, we first fast forward in the multiple of 235
            // months for 19 years before the iteration which check the leap year.
            if (month >= MONTHS_IN_CYCLE) {
                int32_t delta = static_cast<int32_t>((month / MONTHS_IN_CYCLE) * YEARS_IN_CYCLE);
                if (add32_overflow(year, delta, &year)) {
                    return hebrew_date_t{0, 0, 0};
                }
                month %= MONTHS_IN_CYCLE;
            }

            for (;;) {
                if (acrossAdar1 && month >= ADAR_1 && !is_leap(year)) {
                    ++month;
                }
                if (month <= ELUL) {
                    break;
                }
                month -= ELUL + 1;
                ++year;
                acrossAdar1 = true;
            }
        } else {
            acrossAdar1 = (month > ADAR_1); // started after ADAR_1?
            month += amount;
            // Same 235-months-in-19-years fast-forward on the negative side.
            if (month <= -MONTHS_IN_CYCLE) {
                int32_t delta = static_cast<int32_t>((month / MONTHS_IN_CYCLE) * YEARS_IN_CYCLE);
                if (add32_overflow(year, delta, &year)) {
                    return hebrew_date_t{0, 0, 0};
                }
                month %= MONTHS_IN_CYCLE;
            }
            for (;;) {
                if (acrossAdar1 && month <= ADAR_1 && !is_leap(year)) {
                    --month;
                }
                if (month >= 0) {
                    break;
                }
                month += ELUL + 1;
                --year;
                acrossAdar1 = true;
            }
        }
        // pinField(UCAL_DAY_OF_MONTH): clamp day to the new month's length.
        uint32_t m = static_cast<uint32_t>(month);
        uint32_t len = month_size(m, year);
        if (day > len) day = len;
        return hebrew_date_t{ year, m, day };
    }

}; // struct hebrew_icu

#endif // HEBREW_ICU_HPP
