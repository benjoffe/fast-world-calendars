// SPDX-License-Identifier: Unicode-3.0
// SPDX-SnippetCopyrightText: 2016 and later: Unicode, Inc. and others.
// SPDX-SnippetCopyrightText: 2003-2016, International Business Machines Corporation and others.

#ifndef HEBREW_ICU_CACHED_HPP
#define HEBREW_ICU_CACHED_HPP

// icu variant with the year-start cache from ICU 79.1. On every call,
// ICU's startOfYear():
//   1. calls ucln_i18n_registerCleanup(), which locks ICU's global mutex;
//   2. calls CalendarCache::get(), which locks ccLock and looks up the year;
//   3. on a miss, computes the year start and calls CalendarCache::put(),
//      which locks ccLock again.
// ICU's uhash table is stood in for by std::unordered_map (initial size 32,
// as in CalendarCache); a missing year reads as 0, as with uhash_igeti.
// Everything else is inherited from hebrew_icu.

#include <mutex>
#include <unordered_map>

#include "hebrew/algorithms/icu.hpp"

struct hebrew_icu_cached : public hebrew_icu {

    using Cache = std::unordered_map<int32_t, int32_t>;

    static inline std::mutex globalMutex;     // icu::Mutex's default mutex
    static inline std::mutex ccLock;
    static inline Cache*     gCache = nullptr;
    static inline void     (*hebrewCleanup)() = nullptr;

    static inline void calendar_hebrew_cleanup() {
        delete gCache;
        gCache = nullptr;
    }

    // ucln_i18n_registerCleanup
    static inline void register_cleanup() {
        std::lock_guard<std::mutex> m(globalMutex);
        hebrewCleanup = calendar_hebrew_cleanup;
    }

    // CalendarCache::get
    static inline int32_t cache_get(int32_t key) {
        std::lock_guard<std::mutex> lock(ccLock);
        if (gCache == nullptr) gCache = new Cache(32);
        auto it = gCache->find(key);
        return it == gCache->end() ? 0 : it->second;
    }

    // CalendarCache::put
    static inline void cache_put(int32_t key, int32_t value) {
        std::lock_guard<std::mutex> lock(ccLock);
        if (gCache == nullptr) gCache = new Cache(32);
        (*gCache)[key] = value;
    }

    // startOfYear, with its cache.
    static inline int32_t start_of_year(int32_t year) {
        register_cleanup();
        int64_t day = cache_get(year);
        if (day == 0) {
            day = hebrew_icu::start_of_year(year);
            cache_put(year, int32_t(day));
        }
        return int32_t(day);
    }

    // Re-expose the icu entry points so they resolve start_of_year to the
    // cached override above rather than the base-class one.
    static inline int32_t days_in_year(int32_t eyear) {
        return start_of_year(eyear + 1) - start_of_year(eyear);
    }

    static inline int32_t year_type(int32_t year) {
        int32_t yearLength = days_in_year(year);

        if (yearLength > 380) {
            yearLength -= 30;
        }

        switch (yearLength) {
            case 353: return 0;
            case 354: return 1;
            case 355: return 2;
            default:  return 1;
        }
    }

    static inline hebrew_date_t from_rd(int32_t rd) {
        int32_t d = rd - HEBREW_EPOCH;
        double  m = ClockMath_floorDivide((d * static_cast<double>(DAY_PARTS)), static_cast<double>(MONTH_PARTS));
        int32_t year = static_cast<int32_t>(ClockMath_floorDivide((19. * m + 234.), 235.) + 1.);
        int32_t ys   = start_of_year(year);
        int32_t dayOfYear = d - ys;

        while (dayOfYear < 1) {
            year--;
            ys = start_of_year(year);
            dayOfYear = d - ys;
        }

        int32_t type   = year_type(year);
        bool    isLeap = is_leap(year);

        uint32_t month = 0;
        constexpr int32_t momax = sizeof(MONTH_START) / sizeof(MONTH_START[0]);
        while (month < momax &&
               dayOfYear > (isLeap ? LEAP_MONTH_START[month][type] : MONTH_START[month][type])) {
            month++;
        }
        month--;
        uint32_t dayOfMonth = dayOfYear - (isLeap ? LEAP_MONTH_START[month][type] : MONTH_START[month][type]);

        return hebrew_date_t{ year, month, dayOfMonth };
    }

    static inline int32_t to_rd(int32_t eyear, uint32_t month, uint32_t day) {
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

}; // struct hebrew_icu_cached

#endif // HEBREW_ICU_CACHED_HPP
