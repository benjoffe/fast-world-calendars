// SPDX-License-Identifier: Unicode-3.0

#ifndef HEBREW_ICU4X_CAPI_HPP
#define HEBREW_ICU4X_CAPI_HPP

#include <stdint.h>
#include <memory>

#include <icu4x/Calendar.hpp>
#include <icu4x/Date.hpp>

#include "hebrew/common.h"

struct hebrew_icu4x_capi {

    // Civil month numbering: Tishri=1 .. Elul=12; leap: AdarI=6, AdarII=7 .. Elul=13.
    static constexpr HebrewMonths MONTHS = HebrewMonths::civil;

    static inline const icu4x::Calendar& calendar() {
        static const std::unique_ptr<icu4x::Calendar> cal =
            icu4x::Calendar::create(icu4x::CalendarKind::Hebrew);
        return *cal;
    }

    static inline hebrew_date_t from_rd(int32_t rd) {
        auto res = icu4x::Date::from_rata_die(static_cast<int64_t>(rd), calendar());
        if (!res.is_ok()) {
            return hebrew_date_t{0, 0, 0};
        }
        auto d = std::move(res).ok().value();
        return hebrew_date_t{
            d->extended_year(),
            static_cast<uint32_t>(d->ordinal_month()),
            static_cast<uint32_t>(d->day_of_month()),
        };
    }

    static inline int32_t to_rd(int32_t year, uint32_t month, uint32_t day) {
        icu4x::DateFields fields{};
        fields.extended_year = year;
        fields.ordinal_month = static_cast<uint8_t>(month);
        fields.day = static_cast<uint8_t>(day);

        icu4x::DateFromFieldsOptions opts{};
        opts.overflow = icu4x::DateOverflow::Constrain;

        auto res = icu4x::Date::from_fields_in_calendar(fields, opts, calendar());
        if (!res.is_ok()) {
            return 0;
        }
        auto d = std::move(res).ok().value();
        return static_cast<int32_t>(d->to_rata_die());
    }

}; // struct hebrew_icu4x_capi

#endif // HEBREW_ICU4X_CAPI_HPP
