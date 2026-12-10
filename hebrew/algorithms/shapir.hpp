// SPDX-License-Identifier: NOASSERTION
// SPDX-SnippetCopyrightText: 1978-1985 Amos Shapir

#ifndef HEBREW_SHAPIR_HPP
#define HEBREW_SHAPIR_HPP

// Faithful C++ port of Amos Shapir's 1978/1985 hdate.c, posted to
// comp.sources.unix in Feb 1987, archived at:
// https://www.tuhs.org/Usenet/comp.sources.unix/1987-February/001631.html
// The posting does not state a license (hence NOASSERTION above).
//
// Shapir wrote this on a VAX (32-bit int) and used `double` in hdate() and
// dysiz() for the multiplications that need ~34+ bits, as C had no 64-bit
// integer type then. We keep the same shape: int32 everywhere, int64 on
// those expressions.
//
// Changes from the original:
// - from_rd takes an RD; the original hdate() takes a Gregorian date and
//   converts it to its day count first.
// - from_rd returns a 1-based day; the original's is 0-based.
// - to_rd maps from_rd's month numbering to gdate()'s, and returns the day
//   count rather than converting it back to a Gregorian date.
// - The `double` arithmetic (used only for integer precision beyond 32 bits)
//   is int64.
//
// Shapir's internal "day 0" sits at a fixed offset from RD, so the
// Julian/Gregorian conversion the original did on input/output is
// unnecessary -- we work on RD directly.
//
// Month numbering is Shapir's native (as in the original hdate()):
//   Tishri=0..Elul=11; in leap years AdarI=12, AdarII=13 (Shvat stays 4).

#include "hebrew/common.h"
#include <stdint.h>

struct hebrew_shapir {

    // Month numbering scheme, used by the tests to normalise months.
    static constexpr HebrewMonths MONTHS = HebrewMonths::shapir;

    // hdate() builds its internal `d` by adding a full Julian/Gregorian
    // day-count (~6k days from the Mar-year-0 epoch to 1 Jan 0001 Greg), so
    // RD -> hdate's internal d is: d = RD + 6306.
    //
    // gdate()'s pre-decode `d` is on a different scale -- it's the input to
    // Shapir's inline Gregorian decoder, which treats d=0 as 1 Mar year 0
    // (shifted-month-year form). That decoder gives "1 Jan 1" at d=306 and
    // "31 Dec 0" at d=305, so decode_d = RD + 305.
    static constexpr int32_t RD_OFFSET_HDATE = 6306;  // for from_rd
    static constexpr int32_t RD_OFFSET_GDATE = 305;   // for to_rd

    static constexpr int32_t HOUR  = 1080;
    static constexpr int32_t DAY   = 24 * HOUR;
    static constexpr int32_t WEEK  = 7 * DAY;
    static constexpr int32_t MONTH = 29*DAY + 12*HOUR + 793; // mean synodic

    static constexpr int32_t M(int32_t d, int32_t h, int32_t p) {
        return d*DAY + h*HOUR + p;
    }

    // Number of months in y Hebrew years (19-year Metonic cycle).
    static inline int32_t msiz(int32_t y) {
        return y*12 + (y*7 + 1)/19;
    }

    // Days from Shapir's "day 0" to 1 Tishri of year (y + 3744).
    static inline int32_t dysiz(int32_t y) {
        int32_t m   = msiz(y);
        int64_t nmt = int64_t(m) * MONTH + M(0, 1, 779);    // molad at 197 cycles + M(2,5,204)
        int32_t nm  = int32_t(nmt - (nmt / WEEK) * WEEK);    // actually nmt%WEEK
        int32_t s   = int32_t(nmt / DAY) - 2;
        int32_t dw  = nm/DAY;
        nm %= DAY;
        // Molad Zaken + leap-year adjustments
        if (nm >= 18*HOUR
            || (msiz(y+1) - m == 12 && dw == 3 && nm >= M(0,  9, 204))
            || (m - msiz(y-1) == 13 && dw == 2 && nm >= M(0, 15, 589))) {
            s++;
            dw++;
        }
        // ADU: Rosh Hashanah can't fall on Sun(1), Wed(4), Fri(6)
        if (dw == 1 || dw == 4 || dw == 6) s++;
        return s;
    }

    static inline hebrew_date_t from_rd(int32_t rd) {
        int32_t d = rd + RD_OFFSET_HDATE;

        int32_t m_est = int32_t(int64_t(d) * DAY / MONTH);     // needs ~34 bits
        int32_t y     = (m_est + 38) * 19 / 235 - 3;
        int32_t s     = dysiz(y);
        d -= s;
        s = dysiz(y + 1) - s;
        y += 3744;

        if (d < 0) {        // overestimated
            d += s;
            y--;
        } else if (d >= s) { // underestimated
            d -= s;
            y++;
        }

        int32_t m_i;
        if (d >= s - 236) {   // last 8 months are regular (Shvat..Elul)
            d -= s - 236;
            m_i = d * 2 / 59;
            d  -= (m_i * 59 + 1) / 2;
            m_i += 4;
            if (s > 365 && m_i <= 5) m_i += 8;   // Adar I / Adar II
        } else {
            int32_t s4 = 114 + s % 10;
            m_i = d * 4 / s4;
            d  -= (m_i * s4 + 3) / 4;
        }

        return hebrew_date_t{ y, uint32_t(m_i), uint32_t(d + 1) };
    }

    static inline int32_t to_rd(int32_t year, uint32_t month, uint32_t day) {
        // from_rd's native month (Tishri=0..Elul=11; leap: AdarI=12,
        // AdarII=13) -> gdate's 1-based month. AdarII encoded as m=6, d += 30.
        // (The original gdate() has no such mapping.)
        int32_t m;
        int32_t d = day;
        if (month == 13)      { m = 6; d += 30; }
        else if (month == 12) { m = 6; }
        else                  { m = month + 1; }

        int32_t y_rel = year - 3744;
        int32_t s0    = dysiz(y_rel);
        d += s0;
        int32_t s = dysiz(y_rel + 1) - s0;
        d += (59 * (m - 1) + 1) / 2;         // regular months
        if (s % 10 > 4 && m > 2) d++;        // long Cheshvan
        if (s % 10 < 4 && m > 3) d--;        // short Kislev
        if (s > 365      && m > 6) d += 30;  // leap: AdarII shift
        d -= 6002;
        return d - RD_OFFSET_GDATE;
    }

}; // struct hebrew_shapir

#endif // HEBREW_SHAPIR_HPP
