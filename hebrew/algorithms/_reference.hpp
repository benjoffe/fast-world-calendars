#ifndef HEBREW_REFERENCE_HPP
#define HEBREW_REFERENCE_HPP

#include "hebrew/common.h"
#include "hebrew/algorithms/shapir.hpp"
#include "util/_floor_div.hpp"

struct hebrew_reference {

    // Month numbering scheme, used by the tests to normalise months.
    static constexpr HebrewMonths MONTHS = HebrewMonths::shapir;

    static const int32_t CYCLE_Y = 689472;
    static const int32_t CYCLE_D = 251827457;

    // Shapir is the fastest reference algorithm known
    // Since it is not full range, we remap the inputs to
    // a known valid cycle of this implementation, being
    // the 2nd cycle.

    static inline hebrew_date_t from_rd(int32_t rd) {
        int32_t cycle = floor_div<CYCLE_D>(rd) - 1;
        int32_t cycle_rd = rd - cycle * CYCLE_D;
        hebrew_date_t ymd = hebrew_shapir::from_rd(cycle_rd);

        return hebrew_date_t{ ymd.year + cycle * CYCLE_Y, ymd.month, ymd.day};
    }

    static inline int32_t to_rd(int32_t year, uint32_t month, uint32_t day) {
        int32_t cycle = floor_div<CYCLE_Y>(year) - 1;
        int32_t cycle_year = year - cycle * CYCLE_Y;
        
        return hebrew_shapir::to_rd(cycle_year, month, day) + cycle * CYCLE_D;
    }

}; // struct hebrew_reference

#endif // HEBREW_REFERENCE_HPP
