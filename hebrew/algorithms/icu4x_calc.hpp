// SPDX-License-Identifier: Apache-2.0

#ifndef HEBREW_ICU4X_CALC_HPP
#define HEBREW_ICU4X_CALC_HPP

#include <stdint.h>

#include "hebrew/common.h"

extern "C" {
hebrew_date_t icu4x_calc_hebrew_from_rd(int32_t rd);
int32_t icu4x_calc_hebrew_to_rd(int32_t year, uint32_t month, uint32_t day);
}

struct hebrew_icu4x_calc {

    // Civil month numbering: Tishri=1 .. Elul=12; leap: AdarI=6, AdarII=7 .. Elul=13.
    static constexpr HebrewMonths MONTHS = HebrewMonths::civil;

    static inline hebrew_date_t from_rd(int32_t rd) {
        return icu4x_calc_hebrew_from_rd(rd);
    }

    static inline int32_t to_rd(int32_t year, uint32_t month, uint32_t day) {
        return icu4x_calc_hebrew_to_rd(year, month, day);
    }

}; // struct hebrew_icu4x_calc

#endif // HEBREW_ICU4X_CALC_HPP
