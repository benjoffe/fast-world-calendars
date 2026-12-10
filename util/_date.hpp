#ifndef UTIL_DATE_HPP
#define UTIL_DATE_HPP

#include <stdint.h>

// Generic calendar date shared by all calendars (Gregorian, Hebrew, ...).
// Month and day numbering are defined by each calendar; see its common header.
typedef struct date32_t {
    int32_t  year;
    uint32_t month;
    uint32_t day;
} date32_t;

#ifdef __cplusplus
inline bool operator==(const date32_t& a, const date32_t& b) {
    return a.year == b.year && a.month == b.month && a.day == b.day;
}
inline bool operator!=(const date32_t& a, const date32_t& b) {
    return !(a == b);
}
#endif

#endif // UTIL_DATE_HPP
