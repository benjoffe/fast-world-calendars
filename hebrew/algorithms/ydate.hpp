// SPDX-License-Identifier: LicenseRef-PublicDomain
// SPDX-SnippetCopyrightText: gnudles (y_date)

#ifndef HEBREW_YDATE_HPP
#define HEBREW_YDATE_HPP

// Faithful C++ port of gnudles/y_date, lib/src/hebrew_date.dart (Dart).
// Source: https://github.com/gnudles/y_date/blob/main/lib/src/hebrew_date.dart
//
// Only the code reached by setByGDN (from_rd) and setByYMD (to_rd) is ported.
// Names, structure and comments are kept as in the original. Changes:
//   - Everything is a static member of one struct, to match the other ports.
//     HebrewDate's fields (_year, _month, ...) become local variables of
//     from_rd / to_rd, starting from the values the original's empty
//     constructor gives them. The member methods _setMonthDay and
//     _calculateYearVariables become static, taking the fields they use by
//     reference; their bodies are unchanged apart from dropping `this.`.
//   - Dart `int` is 64-bit, so it becomes int64_t (gdn * DAY overflows 32 bits).
//     Dart `~/` truncates, so it becomes `/`. Dart `%` never returns a negative
//     value but C++ `%` can; they agree for every input inside the original's
//     bounds (years 4119..6000), and the port keeps the plain C++ `%`.
//   - The original's bounds checks, input clamping and UI-sync calls
//     (checkBounds, max/min, desired, stateChanged) are kept but commented out.
//   - `_yearLengthType` used a Dart map literal; here it's a switch with the
//     same keys and values. A missing key throws in Dart; here it returns 0
//     (only reachable outside the original's bounds).
//   - `_monthsDaysOffsets` was a ragged list; here it's padded to [6][14]. The
//     padding is never read.
//   - MONTH and MOLAD (Dart `static final`) are defined just after the struct,
//     because C++ can't call _HP in a constant initialiser inside the struct.
//
// GDN (the original's day count) is 1 on 1 Tishri 1, so RD = GDN + HEBREW_EPOCH.
// (Check: ADate.EPOCH_DAY = 2092591 is 1 Jan 1970 = RD 719163.)
//
// Month numbering is the original's ordinal month: Tishri=1 .. Elul=12/13,
// with AdarI=6, AdarII=7 in leap years (civil).

/* This is free and unencumbered software released into the public domain.
 *
 * THIS SOFTWARE IS PROVIDED THE CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; BUSINESS
 * INTERRUPTION; OR ANY SPIRITUAL DAMAGE) HOWEVER CAUSED
 * AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#include "hebrew/common.h"
#include <assert.h>
#include <stdint.h>

struct hebrew_ydate {

    // Month numbering scheme, used by the tests to normalise months.
    static constexpr HebrewMonths MONTHS = HebrewMonths::civil;

  // ── abstract_date.dart ─────────────────────────────────────────────────────

  enum class DayOfWeek {
    /// Sunday is named after the Sun - Sunne in old english
    Sunday,

    /// Monday is named after the Moon - Mōna in old english
    Monday,

    /// Tuesday is named after Mars - Tīw in old english
    Tuesday,

    /// Wednesday is named after Mercury - Wōden in old english
    Wednesday,

    /// Thursday is named after Jupiter - Þunor in old english
    Thursday,

    /// Friday is named after Venus - frig in old english
    Friday,

    /// Saturday is named after Saturn - Sætern in old english
    Saturday
  };

  // ── hebrew_date.dart: class HebrewDate ─────────────────────────────────────

  /// The first day of the year 4119 (GDN). This hebrew dates system was founded in the year 4119 (359CE).
  static constexpr int64_t DAYS_OF_4119 = 1504084;

  /// The first day of the year 6001 (GDN). Six thousand years the world shall exists.
  /// This is the upper bound of the jewish dating system.
  static constexpr int64_t DAYS_OF_6001 = 2191466;

  /// Length of hour in hour-parts (1080).
  static constexpr int64_t HOUR = 1080;

  /// Length of day in hour-parts (1080).
  static constexpr int64_t DAY = (24 * HOUR);

  /// Length of week in hour-parts (1080).
  static constexpr int64_t WEEK = (7 * DAY);

  /// Length of month in hour-parts (1080).
  static const int64_t MONTH;   // = 29 * DAY + _HP(12, 793); defined below the struct

  /// Molad of the estimated first month was on monday of the seven days of genesis, in the sixth hour (starting from sunset).
  static const int64_t MOLAD;   // = DayOfWeek.Monday.index * DAY + _HP(5, 204); defined below the struct

  /// The number of months in 19 years.
  /// The jewish dating system has cycles of 19 years where 7 of the 19 has 13 month in year, and the other 12 has 12 month in year.
  /// So the calculation is as follow: 12*12+7*13 = 235
  /// see also [MONTHS_DIVISION] for the distribution of years.
  static constexpr int64_t MONTHS_IN_19Y = 235;

  /// Molad Zaken happens when the Molad is in the last 6 hours of the day (before sunset).
  static constexpr int64_t MOLAD_ZAKEN_ROUNDING = 6 * HOUR;

  ///Number of months per year in a 19 years cycle.
  static constexpr int64_t MONTHS_DIVISION[19] = {
    12,
    12,
    13,
    12,
    12,
    13,
    12,
    13,
    12,
    12,
    13,
    12,
    12,
    13,
    12,
    12,
    13,
    12,
    13
  };

  static constexpr int64_t _HP(int64_t h, int64_t p) { return h * HOUR + p; }

  static int64_t monthLengthInYear(int64_t yearLength, int64_t month) {
    int64_t yearLenType = _yearLengthType(yearLength);
    return _monthsDaysOffsets[yearLenType][month] -
        _monthsDaysOffsets[yearLenType][month - 1];
  }

  static void _calculateYearVariables(int64_t _year, int64_t& _yearGParts,
                                      int64_t& _yearFirstDay, int64_t& _yearLength) {
    _yearGParts = partsSinceGenesis(_year);
    _yearFirstDay = _calcGdnOfYear(_year, _yearGParts);
    _yearLength = _calcGdnOfYear(_year + 1, partsSinceGenesis(_year + 1)) -
        _yearFirstDay;
  }

  static int64_t _calcGdnOfYear(int64_t year, int64_t parts) {
    int64_t days = ((parts + MOLAD_ZAKEN_ROUNDING) / DAY);
    int64_t parts_mod = (parts % DAY);
    int64_t year_type = ((year - 1) * 7 + 1) % 19;
    /* this magic gives us the following array:
         1, 8,15, 3,10,17, 5,12, 0, 7,14, 2, 9,16, 4,11,18, 6,13
         now if we compare it with the 235 months division:
         12,12,13,12,12,13,12,13,12,12,13,12,12,13,12,12,13,12,13
         we can see that all the leap years # >=12 and all the regular years # <12
         also, all the years that comes after a leap year have a number < 7
         */
    DayOfWeek week_day = static_cast<DayOfWeek>(days % 7);
    if (parts_mod < DAY - MOLAD_ZAKEN_ROUNDING) {
      if (year_type < 12) //regular year (non leap)
      {
        if (week_day == DayOfWeek::Tuesday && parts_mod >= _HP(9, 204)) {
          return days + 2; //we need to add 2 because Wednesday comes next (ADU)
        }
      }
      if (year_type < 7) //a year after a leap year
      {
        if (week_day == DayOfWeek::Monday && parts_mod >= _HP(15, 589)) {
          return days + 1; //we need to add only 1..
        }
      }
    }
    if (week_day == DayOfWeek::Sunday ||
        week_day == DayOfWeek::Wednesday ||
        week_day == DayOfWeek::Friday) {
      ++days;
    }
    return days;
  }

  /**
     * checks how many months are in a certain year
     *
     * @param year a hebrew year
     * @return the number of months in this year
     */
  static int64_t calculateYearMonths(int64_t year) {
    /*
         the loop:
         for x in range(0,19):
         &nbsp;&nbsp;print (235*(x+1)+1)/19-(235*x+1)/19
         gives exactly:
         12,12,13,12,12,13,12,13,12,12,13,12,12,13,12,12,13,12,13
         which is the 19-years period month's division
         */
    //return (235 * year + 1) / 19 - (235 * (year - 1) + 1) / 19;
    return MONTHS_DIVISION[(year - 1) % 19];
  }

  static int64_t partsSinceGenesis(int64_t year) {
    /*
         the loop:
         ```
         for x in range(0,19):
           print (235*(x+1)+1)~/19-(235*x+1)~/19
         ```
         gives exactly:
         12,12,13,12,12,13,12,13,12,12,13,12,12,13,12,12,13,12,13
         which is the 19-years period month's division
         */
    ///find out how many months have passed
    int64_t months = (235 * (year - 1) + 1) /
        19; //first year was year one. so we subtract one from year to start from 0.
    int64_t parts = MOLAD + MONTH * months;
    return parts;
  }

  static void _setMonthDay(int64_t days, int64_t _yearLength,
                           int64_t& _month, int64_t& _day) //finds the month by day in year.
  {
    int64_t yearLen_t = _yearLengthType(_yearLength);
    int64_t m = days * 2 / 59;
    if (_monthsDaysOffsets[yearLen_t][m] > days) {
      m--;
    } else if (_monthsDaysOffsets[yearLen_t][m + 1] <= days) {
      m++;
    }
    _month = m + 1;
    _day = days - _monthsDaysOffsets[yearLen_t][m] + 1;
  }

  static int64_t _yearLengthType(int64_t yearLength) {
    //0 hasera,1 kesidra,2 melea,3 meuberet hasera,4 meuberet kesidra,5 meuberet melea
    // return {353: 0, 354: 1, 355: 2, 383: 3, 384: 4, 385: 5}[yearLength]!;
    switch (yearLength) {
      case 353: return 0;
      case 354: return 1;
      case 355: return 2;
      case 383: return 3;
      case 384: return 4;
      case 385: return 5;
    }
    // Dart's `!` throws on a missing key. That only happens outside the
    // original's bounds; returning row 0 makes it a wrong answer instead of a
    // crash, so the test can find the edge of the range.
    return 0;
    //return ((year_length % 10) - 3) + (year_length - 350) ~/ 10;
  }

  static constexpr int64_t _monthsDaysOffsets[6][14] = {
    {0, 30, 59, 88, 117, 147, 176, 206, 235, 265, 294, 324, 353},
    {0, 30, 59, 89, 118, 148, 177, 207, 236, 266, 295, 325, 354},
    {0, 30, 60, 90, 119, 149, 178, 208, 237, 267, 296, 326, 355},
    {0, 30, 59, 88, 117, 147, 177, 206, 236, 265, 295, 324, 354, 383},
    {0, 30, 59, 89, 118, 148, 178, 207, 237, 266, 296, 325, 355, 384},
    {0, 30, 60, 90, 119, 149, 179, 208, 238, 267, 297, 326, 356, 385}
  };
  static int64_t _calculateDayInYear(int64_t yearLength, int64_t month, int64_t day) //0..385
  {
    int64_t yearLen_t = _yearLengthType(yearLength);
    return _monthsDaysOffsets[yearLen_t][month - 1] + day - 1;
  }

  // ── Harness wrappers ───────────────────────────────────────────────────────

    // HebrewDate.fromGDN(gdn): the empty constructor's field values, then the
    // body of setByGDN, read back as (year, month, dayInMonth).
    static inline hebrew_date_t from_rd(int32_t rd) {
        int64_t gdn = int64_t(rd) - HEBREW_EPOCH;

        // HebrewDate()
        bool _valid = false;
        int64_t _year = 1;
        int64_t _month = 1;
        int64_t _day = 1;
        int64_t _yearGParts = 0;
        int64_t _yearFirstDay = 0;
        int64_t _yearLength = 354;
        int64_t _dayInYear = 0;

        // setByGDN(gdn)
    // if (!checkBounds(gdn)) {
    //   desired = false;
    //   return false;
    // }

    /// if we want to go somewhere in current year
    if (_valid &&
        (gdn >= _yearFirstDay) &&
        (gdn < _yearFirstDay + _yearLength)) // the trivial case
    {
      _dayInYear = gdn - _yearFirstDay;
      _setMonthDay(_dayInYear, _yearLength, _month, _day);
      // desired = stateChanged();
      // return desired;
      return hebrew_date_t{ int32_t(_year), uint32_t(_month), uint32_t(_day) };
    }
    int64_t orig_parts = gdn * DAY;
    int64_t parts = orig_parts - MOLAD;
    int64_t months = parts / MONTH;
    parts = (parts % MONTH);
    int64_t years = 1; //first year was year one.
    years += 19 * (months / MONTHS_IN_19Y);
    months = months % MONTHS_IN_19Y;
    int64_t year_in_19 = ((months + 1) * 19 - 2) / 235;
    years += year_in_19;
    months = months - (235 * (year_in_19) + 1) / 19;
    parts += months * MONTH;
    _yearGParts = orig_parts - parts;
    _yearFirstDay = _calcGdnOfYear(years, _yearGParts);
    int64_t next_year_day = _calcGdnOfYear(years + 1, partsSinceGenesis(years + 1));
    int64_t months_in_year;
    if (gdn >= _yearFirstDay && gdn < next_year_day) {
      _year = years;
      _yearLength = next_year_day - _yearFirstDay;
    } else {
      if (gdn < _yearFirstDay) {
        _year = years - 1;
        months_in_year = calculateYearMonths(_year);
        _yearGParts -= months_in_year * MONTH;
        next_year_day = _yearFirstDay;
        _yearFirstDay = _calcGdnOfYear(_year, _yearGParts);
        _yearLength = next_year_day - _yearFirstDay;
      } else {
        assert(gdn >= next_year_day);
        _year = years + 1;
        months_in_year = calculateYearMonths(years);
        _yearGParts += months_in_year * MONTH;
        _yearFirstDay = next_year_day;
        _yearLength =
            _calcGdnOfYear(_year + 1, partsSinceGenesis(_year + 1)) -
                _yearFirstDay;
      }
    }
    _dayInYear = gdn - _yearFirstDay;
    _setMonthDay(_dayInYear, _yearLength, _month, _day);
    _valid = true;
    // desired = stateChanged();
    // return desired;

        return hebrew_date_t{ int32_t(_year), uint32_t(_month), uint32_t(_day) };
    }

    // HebrewDate().setByYMD(year, month, day): the empty constructor's field
    // values, then the body of setByYMD, read back as gdn.
    static inline int32_t to_rd(int32_t year_, uint32_t month_, uint32_t day_) {
        int64_t year = year_, month = month_, day = day_;

        // HebrewDate()
        bool _valid = false;
        int64_t _year = 1;
        int64_t _month = 1;
        int64_t _day = 1;
        int64_t _yearGParts = 0;
        int64_t _yearFirstDay = 0;
        int64_t _yearLength = 354;
        int64_t _dayInYear = 0;

        // setByYMD(year, month, day)
    // if (year >= 4119 && year < 7001) {
      if (_year != year || !_valid) {
        _year = year;
        _calculateYearVariables(_year, _yearGParts, _yearFirstDay, _yearLength);
      }
      // int monthsInYear = (_yearLength > 355) ? 13 : 12;
      // this._month = max(1, min(month, monthsInYear));
      _month = month;
      // int month_length = this.monthLength;
      // this._day = max(1, min(month_length, day));
      _day = day;
      _dayInYear =
          _calculateDayInYear(_yearLength, _month, _day);
      _valid = true;
      // desired = stateChanged();
      // return desired;
    // } else {
    //   desired = false;
    //   return false;
    // }

        // int get gdn => _yearFirstDay + _dayInYear;
        return int32_t(_yearFirstDay + _dayInYear + HEBREW_EPOCH);
    }

    // HebrewDate.monthLengthInYear(yearLength, month), with the arguments in
    // the (month, year_length) order the month-length test and bench expect.
    static inline uint32_t month_size(uint32_t month, uint32_t len) {
        return uint32_t(monthLengthInYear(len, month));
    }

}; // struct hebrew_ydate

constexpr int64_t hebrew_ydate::MONTH = 29 * DAY + _HP(12, 793);
constexpr int64_t hebrew_ydate::MOLAD = int64_t(DayOfWeek::Monday) * DAY + _HP(5, 204);

#endif // HEBREW_YDATE_HPP
