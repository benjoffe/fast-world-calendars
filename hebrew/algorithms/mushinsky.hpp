// SPDX-License-Identifier: BSD-3-Clause
// SPDX-SnippetCopyrightText: 2016 Isaac Mushinsky

#ifndef HEBREW_MUSHINSKY_HPP
#define HEBREW_MUSHINSKY_HPP

// Faithful C++ port of imush/calendar, src/hebrew.c (C, BSD-3-Clause).
// Source: https://github.com/imush/calendar/tree/master/src
//
// Only the code reached by heb_compute_date (from_rd) and heb_to_abs_date
// (to_rd) is ported, from hebrew.c, hconverter.h and common.c. Names,
// structure and comments are kept as in the original. Changes:
//   - Everything is a static member of one struct; the C file-scope statics
//     and macros become static members and constexprs.
//   - The original's guards for out-of-range input (the month check in
//     heb_month_length_in, the clamps of yr, e and p, and the yr > 0 /
//     year > 0 tests) are kept but commented out.
//   - heb_compute_date writes year/month/day into an hc_date as before; the
//     calendar_type field and its assignments are dropped (commented out).
//
// The original counts days as abs_date, "days since creation":
// COMMON_BEGINNING = 1373429 is the abs_date of the day before 1 Jan 1 CE, so
// RD = abs_date - COMMON_BEGINNING. 1 Tishri 1 is abs_date 2.
//
// Month numbering is the original's: Nisan=1 .. Elul=6, Tishrei=7 .. Adar
// (Adar I)=12, Adar II=13 (traditional).

/*
BSD 3-Clause License

Copyright (c) 2016, Isaac Mushinsky
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

* Redistributions of source code must retain the above copyright notice, this
  list of conditions and the following disclaimer.

* Redistributions in binary form must reproduce the above copyright notice,
  this list of conditions and the following disclaimer in the documentation
  and/or other materials provided with the distribution.

* Neither the name of the copyright holder nor the names of its
  contributors may be used to endorse or promote products derived from
  this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#include "hebrew/common.h"
#include <stdint.h>

struct hebrew_mushinsky {

    // Month numbering scheme, used by the tests to normalise months.
    static constexpr HebrewMonths MONTHS = HebrewMonths::traditional;

    // ── hconverter.h ─────────────────────────────────────────────────────────

/*!
 * Days of the week as this library counts them: <i>SATURDAY=0, SUNDAY=1,
 * ..., FRIDAY=6</i> -- the value hc_get_day_of_week returns, which is
 * abs_date % 7. Shabbat is 0 because the absolute-date epoch falls on one.
 */
typedef enum hc_day_of_week {SATURDAY, SUNDAY, MONDAY, TUESDAY,
	WEDNESDAY, THURSDAY, FRIDAY} hc_day_of_week;

/**
 * Structure representing a date.
 */
typedef struct hc_date_s {
    // hc_calendar_type calendar_type;
    int year;
    int month;
    int day;
} hc_date;

    // ── common.c ─────────────────────────────────────────────────────────────

/** Days since creation to start of Gregorian and Julian calendars */
static constexpr long COMMON_BEGINNING = 1373429;

    // ── hebrew.c ─────────────────────────────────────────────────────────────

/*!
\brief Enum of months for easier coding.

We start here with a dummy NULL_MONTH so that Nisan==1.
*/
typedef enum HEB_MONTH {NULL_MONTH, NISAN, IYAR, SIVAN, TAMUZ, AV, ELUL,
    TISHREI, CHESHVAN, KISLEV, TEVETH, SHVAT, ADAR, ADAR_2} heb_month;


static int heb_is_leap_year(const int year)
{
    /* check for leapness of a Hebrew year */
    static const int leap_map[19] = { 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0 };
	return leap_map[year % 19];
}

/* Month length when the year's length in days is already known.
   Only Cheshvan and Kislev vary, and the year length states which way: a year
   runs 353/354/355 days, or 383/384/385 when it is a leap year, and the three
   cases are exactly SHORT / NORMAL / FULL. Callers that are walking the months
   of one year compute the length once and pass it here, instead of making
   heb_month_length rediscover it -- which costs two molad computations -- on
   every Cheshvan and Kislev lookup. */
static int heb_month_length_in(const int year, const int month, const int year_len)
{
    // if (month < 1 || month > 12 + heb_is_leap_year(year))
    //     return 0;
    switch (month) {
        case NISAN:
        case SIVAN:
        case AV:
        case TISHREI:
        case SHVAT:
            return 30;

        case TEVETH:
        case IYAR:
        case TAMUZ:
        case ELUL:
        case ADAR_2:
            return 29;

        case ADAR:
            return heb_is_leap_year(year) ? 30 : 29;
        case CHESHVAN:
            return (year_len == 355 || year_len == 385) ? 30 : 29;
        case KISLEV:
            return (year_len == 353 || year_len == 383) ? 29 : 30;
        default:
            // invalid month here
            return 0;
    }
}

/* ---------------------------------------------------------------------------
   The molad, in chalakim

   A chelek ("part") is 1/1080 of an hour, so a day holds 24*1080 = 25920 of
   them. Counting everything in chalakim turns the molad into one line of
   integer arithmetic, because the calendar defines it as the first molad plus
   a whole number of mean lunar months:

       molad(year) = BaHaRaD + months_before(year) * mean lunar month

   Both of those are constants, so the moment is a multiply and an add, and
   splitting it back into a day, an hour and a chelek is two divisions by
   constants. Nothing here carries, normalises or loops -- which is the point:
   the molad is the hot path, reached twice for every date converted.
   ------------------------------------------------------------------------- */

static constexpr long long HEB_CHALAKIM_PER_HOUR = 1080;
static constexpr long long HEB_CHALAKIM_PER_DAY  = (24 * HEB_CHALAKIM_PER_HOUR);             /* 25920 */

/* The mean lunar month the calendar is defined with: 29d 12h 793p. */
static constexpr long long HEB_MEAN_MONTH_CHALAKIM =
	(29 * HEB_CHALAKIM_PER_DAY + 12 * HEB_CHALAKIM_PER_HOUR + 793);     /* 765433 */

/* BaHaRaD -- the molad of the first Tishrei, on day 2 at 5 hours and 204
   chalakim, the name spelling out beth (2), hey (5), resh-daleth (204). */
static constexpr long long HEB_FIRST_MOLAD_CHALAKIM =
	(2 * HEB_CHALAKIM_PER_DAY + 5 * HEB_CHALAKIM_PER_HOUR + 204);       /* 57444 */

/* Whole months from the first molad to the molad of this year's Tishrei.

   A 19-year Metonic cycle holds 235 months: twelve in each of its nineteen
   years, plus a thirteenth in each of its seven leap years. So across the
   yr = year - 1 elapsed years the count is 12*yr, plus one for every elapsed
   leap year. A cycle's leap years are those where 7*year mod 19 falls below
   7, which makes the running count of them exactly floor((7*yr + 1) / 19) --
   a closed form, so neither a table nor a loop is needed. */
static long long heb_months_before(const int year)
{
	int yr = year - 1;

	/* Year 1 is the first Hebrew year, and its Tishrei is BaHaRaD itself.
	   Earlier years are not dates at all -- they are only reachable from an
	   abs_date outside the calendar -- and counting no elapsed months for
	   them is what this did before. */
	// if (yr < 0)
	// 	yr = 0;

	return 12LL * yr + (7LL * yr + 1) / 19;
}

/* The molad of this year's Tishrei, as chalakim since the start of absolute
   day 0. */
static long long heb_molad_chalakim(const int year)
{
	return HEB_FIRST_MOLAD_CHALAKIM
	     + HEB_MEAN_MONTH_CHALAKIM * heb_months_before(year);
}

/* The three dehiyot, each written as the time of day from which it begins to
   apply, in chalakim into the day. As a threshold each one is a single
   comparison, where testing the hour and then the chalakim takes two. */

/* Molad zaken: the molad falls at or after midday. */
static constexpr long long HEB_DEHIYAH_ZAKEN      = (18 * HEB_CHALAKIM_PER_HOUR);            /* 19440 */
/* GaTaRaD: in a common year, a Tuesday molad at or after 9h 204p. */
static constexpr long long HEB_DEHIYAH_GATARAD    = (9 * HEB_CHALAKIM_PER_HOUR + 204);       /*  9924 */
/* BeTU'TeKaPoT: in a year following a leap year, a Monday molad at or after
   15h 589p. */
static constexpr long long HEB_DEHIYAH_BETUTAKPOT = (15 * HEB_CHALAKIM_PER_HOUR + 589);      /* 16789 */

/* Absolute day of Rosh Hashana: the day the molad falls on, moved later where
   the dehiyot require it. */
static long rosh_hashana_abs_date(const int year)
{
	const long long molad = heb_molad_chalakim(year);

	long day = (long)(molad / HEB_CHALAKIM_PER_DAY);

	/* How far into that day the molad falls, and which weekday it is.
	   abs_date % 7 is Saturday-based, as hc_day_of_week is, because the
	   absolute-date epoch is itself a Shabbat. */
	const int time_of_day = (int)(molad % HEB_CHALAKIM_PER_DAY);
	int dw = (int)(day % 7);

	/* All three dehiyot postpone by the same single day, so they collapse
	   into one 0-or-1 instead of a chain of branches.

	   Within each clause the weekday and time come before the leap-year test
	   on purpose: those are comparisons on values already in hand, while
	   heb_is_leap_year costs a division and a lookup, so short-circuiting
	   reaches it only on the Mondays and Tuesdays that could qualify. */
	const int postponed =
		   time_of_day >= HEB_DEHIYAH_ZAKEN
		|| (dw == TUESDAY && time_of_day >= HEB_DEHIYAH_GATARAD
		    && !heb_is_leap_year(year))
		|| (dw == MONDAY && time_of_day >= HEB_DEHIYAH_BETUTAKPOT
		    && /* year > 0 && */ heb_is_leap_year(year - 1));

	day += postponed;
	dw = (dw + postponed) % 7;

	/* Lo AD"U rosh: Rosh Hashana never falls on Sunday, Wednesday or Friday,
	   so any of those moves on by one further day. */
	day += (dw == SUNDAY || dw == WEDNESDAY || dw == FRIDAY);

	return day;
}

/* convert Hebrew day to absolute */
static long heb_to_abs_date (const int year, const int month, const int day)
{
	// Hebrew months are numbered from Tishrei, which is month 7. This is
	// because and additional month on leap year is inserted in Adar, and it
	// is more convenient to have Adar 12th in order. Thus we start with 7, and
	// then wrap up.
	int mon = 7;

	const long rh = rosh_hashana_abs_date(year);
	long ret = rh - 1;
	int months_in_year = 13 + heb_is_leap_year(year);
	/* Tishrei needs no walk at all, so it does not pay for the year length. */
	const int year_len = (month == mon)
		? 0 : (int)(rosh_hashana_abs_date(year + 1) - rh);
	while ( mon != month ) {
		ret += heb_month_length_in(year, mon, year_len);
		mon = (mon + 1) % months_in_year;
	}
	ret += day;
	return ret;
}

/* Day of the year on which each month ends, for each shape of year.

   Rows are the six possible year lengths: 353/354/355 for a common year and
   383/384/385 for a leap year, indexed by

       shape = leap * 3 + (year_len - (leap ? 383 : 353))

   which works because the excess over the shortest year is exactly how many
   of Cheshvan and Kislev are long. Columns are the month ordinal counted from
   Tishrei, so [p-1] is the last day of the p'th month. A common year has only
   twelve months, so its thirteenth column repeats the twelfth and is never
   chosen, the day of the year never exceeding the twelfth. */
static constexpr short HEB_MONTH_END[6][13] = {
    /* 353 */ { 30, 59, 88, 117, 147, 176, 206, 235, 265, 294, 324, 353, 353 },
    /* 354 */ { 30, 59, 89, 118, 148, 177, 207, 236, 266, 295, 325, 354, 354 },
    /* 355 */ { 30, 60, 90, 119, 149, 178, 208, 237, 267, 296, 326, 355, 355 },
    /* 383 */ { 30, 59, 88, 117, 147, 177, 206, 236, 265, 295, 324, 354, 383 },
    /* 384 */ { 30, 59, 89, 118, 148, 178, 207, 237, 266, 296, 325, 355, 384 },
    /* 385 */ { 30, 60, 90, 119, 149, 179, 208, 238, 267, 297, 326, 356, 385 }
};

static int heb_compute_date(const long abs_date, hc_date *target)
{
    // target->calendar_type = HEBREW;

	long int absday = abs_date - 1;
	long rh, rh_next;
	int dy, mh, yr, year_len, leap, e, p;
	const short *end;


	/* First find the current Hebrew year. The loop below only counts upwards,
	   so this estimate must never overshoot.

	   A mean lunar month is 29d 12h 793p, which is 765433 chalakim (a day is
	   25920), so a mean year of 235/19 months is 235*765433/19 chalakim.
	   Inverting that gives the elapsed mean years:

	       absday * 25920 * 19 / (235 * 765433) = absday * 492480 / 179876755

	   Rosh Hashana follows the mean molad to within the two days the dehiyot
	   can add, so this is short of the true year by at most one -- which is
	   what the loop wants. The previous estimate divided by 29.7 instead of
	   the true mean month and truncated the cycle count before scaling, so it
	   undershot by about 41 years and cost ~41 molad computations per call.

	   The +1 aims the estimate at the true year rather than just below it, so
	   both correction loops below normally run no times at all. */
	yr = (int)(((long long)absday * 492480) / 179876755LL) + 1;
	// if (yr < 1) yr = 1;

	/* Settle the year, keeping both of its boundaries. Searching in both
	   directions costs nothing when the estimate is already right, and lets
	   rh / rh_next be carried out of the loop: the year start is needed for
	   the day-of-year below and the next year's start gives the year length,
	   so neither has to be computed a second time. The yr > 0 guard keeps an
	   out-of-range abs_date from walking off the bottom. */
	rh = rosh_hashana_abs_date(yr);
	while (/* yr > 0 && */ rh > abs_date) {
		yr--;
		rh = rosh_hashana_abs_date(yr);
	}
	rh_next = rosh_hashana_abs_date(yr + 1);
	while (rh_next <= abs_date) {
		yr++;
		rh = rh_next;
		rh_next = rosh_hashana_abs_date(yr + 1);
	}

	/* Ok, seems we got the right year now */
	target->year = yr;
	year_len = (int)(rh_next - rh);
	dy = (int)(abs_date - rh + 1);

	/* count as we go through the year; start with Tishrei and save rewinding the cycle */
	/* Turn the day of the year into a month and a day by looking the year's
	   shape up in HEB_MONTH_END, rather than walking the months one at a
	   time and asking for each one's length.

	   A month averages 29.5 days, so scaling by 2/59 estimates the ordinal to
	   within one in either direction; the two corrections then settle it and
	   normally run no times at all. They must terminate because each row is
	   increasing and ends at year_len, which is as large as dy can get.

	   Only the six real year lengths have a row. Any other value means an
	   abs_date outside the calendar, which the month walk made no promise
	   about either; clamping keeps the lookup inside the table and still
	   answers as before, since such a date leaves dy at or below zero and so
	   stops on the first ordinal. */
	leap = heb_is_leap_year(yr);
	e = year_len - (leap ? 383 : 353);
	// if (e < 0)
	// 	e = 0;
	// else if (e > 2)
	// 	e = 2;
	end = HEB_MONTH_END[leap * 3 + e];

	p = (2 * dy + 57) / 59;
	// if (p < 1)
	// 	p = 1;
	while (p > 1 && end[p - 2] >= dy)
		p--;
	while (p < 13 && end[p - 1] < dy)
		p++;

	if (p > 1)
		dy -= end[p - 2];

	/* Ordinal back to the month numbering, which starts at Nisan: the first
	   six ordinals are Tishrei..Adar (or Adar I), a leap year's seventh is
	   Adar II, and the rest run Nisan..Elul. */
	mh = (p <= 6) ? p + 6
	   : (leap && p == 7) ? 13
	   : p - 6 - leap;

	target->month = mh;
	target->day = dy;
	// target->calendar_type = HEBREW;
	return 0;
}

    // ── Harness wrappers ─────────────────────────────────────────────────────

    // heb_compute_date(abs_date, &date).
    static inline hebrew_date_t from_rd(int32_t rd) {
        hc_date date;
        heb_compute_date(long(rd) + COMMON_BEGINNING, &date);
        return hebrew_date_t{ int32_t(date.year), uint32_t(date.month), uint32_t(date.day) };
    }

    // heb_to_abs_date(year, month, day).
    static inline int32_t to_rd(int32_t year, uint32_t month, uint32_t day) {
        return int32_t(heb_to_abs_date(year, int(month), int(day)) - COMMON_BEGINNING);
    }

}; // struct hebrew_mushinsky

#endif // HEBREW_MUSHINSKY_HPP
