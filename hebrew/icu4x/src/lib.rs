// SPDX-License-Identifier: Apache-2.0

use calendrical_calculations::hebrew_keviyah::YearInfo;
use calendrical_calculations::rata_die::RataDie;

#[repr(C)]
pub struct Icu4xHebrewDate {
    pub year: i32,
    pub month: u32,
    pub day: u32,
}

#[no_mangle]
pub extern "C" fn icu4x_calc_hebrew_from_rd(rd: i32) -> Icu4xHebrewDate {
    let rd = RataDie::new(i64::from(rd));
    let (year_info, year) = YearInfo::year_containing_rd(rd);
    let new_year = year_info.new_year();
    let clamped = rd.clamp(
        new_year,
        new_year + i64::from(year_info.keviyah.year_length()) - 1,
    );
    let (month, day) = year_info
        .keviyah
        .month_day_for((clamped - new_year) as u16 + 1);
    Icu4xHebrewDate {
        year,
        month: u32::from(month),
        day: u32::from(day),
    }
}

#[no_mangle]
pub extern "C" fn icu4x_calc_hebrew_to_rd(year: i32, month: u32, day: u32) -> i32 {
    let year_info = YearInfo::compute_for(year);
    let rd = year_info.new_year()
        + i64::from(year_info.keviyah.days_preceding(month as u8))
        + i64::from(day)
        - 1;
    rd.to_i64_date() as i32
}

// Keep icu_capi's C ABI symbols live in the staticlib when LTO runs.
#[repr(transparent)]
struct SyncPtr(*const ());
unsafe impl Sync for SyncPtr {}

#[used]
static KEEP_ICU_CAPI_CALENDAR_AND_DATE: [SyncPtr; 8] = [
    SyncPtr(icu_capi::unstable::calendar::ffi::Calendar::create as *const ()),
    SyncPtr(icu_capi::unstable::calendar::ffi::Calendar::kind as *const ()),
    SyncPtr(icu_capi::unstable::date::ffi::Date::from_rata_die as *const ()),
    SyncPtr(icu_capi::unstable::date::ffi::Date::from_fields_in_calendar as *const ()),
    SyncPtr(icu_capi::unstable::date::ffi::Date::to_rata_die as *const ()),
    SyncPtr(icu_capi::unstable::date::ffi::Date::extended_year as *const ()),
    SyncPtr(icu_capi::unstable::date::ffi::Date::ordinal_month as *const ()),
    SyncPtr(icu_capi::unstable::date::ffi::Date::day_of_month as *const ()),
];
