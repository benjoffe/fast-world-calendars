// SPDX-License-Identifier: GPL-2.0-or-later
// SPDX-SnippetCopyrightText: 2022 Michael J. Radwin
// SPDX-SnippetCopyrightText: 1994-2004 Danny Sadinoff

#ifndef HEBREW_HDATE_CACHED_HPP
#define HEBREW_HDATE_CACHED_HPP

// hdate variant with the elapsed_days memoization from the Go original
// (edCache, Hebrew years 5000..6999). Everything else is inherited from
// hebrew_hdate; only elapsed_days is overridden.

#include <atomic>

#include "hebrew/algorithms/hdate.hpp"

struct hebrew_hdate_cached : public hebrew_hdate {

    // elapsedDays, with Go's atomic edCache.
    static inline int64_t elapsed_days(int32_t year) {
        constexpr int32_t MIN = 5000;
        constexpr int32_t MAX = 6999;
        static std::atomic<int32_t> cache[MAX - MIN + 1];
        if (year >= MIN && year <= MAX) {
            int32_t idx = year - MIN;
            if (int32_t n = cache[idx].load(); n != 0) return int64_t(n);
            int64_t v = hebrew_hdate::elapsed_days(year);
            cache[idx].store(int32_t(v));
            return v;
        }
        return hebrew_hdate::elapsed_days(year);
    }

    // Re-expose the hdate entry points so they resolve elapsed_days to the
    // cached override above rather than the base-class one.
    static inline std::pair<int64_t, int> year_info(int32_t year) {
        int64_t elapsed = elapsed_days(year);
        return { elapsed, year_type(int(elapsed_days(year + 1) - elapsed)) };
    }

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

    static inline int32_t to_rd(int32_t year, uint32_t month, uint32_t day) {
        auto [elapsed, t] = year_info(year);
        return int32_t(EPOCH + elapsed + month_offset(t, int(month)) + int64_t(day) - 1);
    }

    static inline hebrew_date_t from_rd(int32_t rd) {
        int64_t rataDie = rd;
        int32_t year = int32_t(double(rataDie - EPOCH) / avgHebrewYearDays);
        if (year < 1) year = 1;
        while (year > 1 && new_year(year) > rataDie) year--;
        while (new_year(year + 1) <= rataDie) year++;

        auto [elapsed, t] = year_info(year);
        int dayOfYear = int(rataDie - (EPOCH + elapsed));
        int month = tables().monthByDoy[t][dayOfYear];
        int day   = dayOfYear - tables().monthOffset[t][month] + 1;
        return hebrew_date_t{ year, uint32_t(month), uint32_t(day) };
    }

}; // struct hebrew_hdate_cached

#endif // HEBREW_HDATE_CACHED_HPP
