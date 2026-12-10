#ifndef HEBREW_COMMON_H
#define HEBREW_COMMON_H

#include <stdint.h>
#include <stdbool.h>
#include "../util/_date.hpp"

typedef date32_t hebrew_date_t;

// RD 1 = 1 Jan 0001 proleptic Gregorian.
// HEBREW_EPOCH is the day before 1 Tishri 1 AM (which is RD -1373427).
#define HEBREW_EPOCH (-1373428)

// Month numbering used by an implementation's from_rd / to_rd.
// Each algorithm struct declares its own as `MONTHS`; the tests convert
// them all to civil numbering before comparing.
enum class HebrewMonths {
    civil,        // Tishri=1 .. Adar=6 .. Elul=12; leap: AdarI=6, AdarII=7 .. Elul=13
    traditional,  // Nisan=1 .. Elul=6, Tishri=7 .. Adar/AdarI=12; leap: AdarII=13
    icu,          // Tishri=0 .. Elul=12 in fixed slots: AdarI=5 (leap only), Adar/AdarII=6
    shapir,       // Tishri=0 .. Elul=11; leap: Tishri..Shevat=0..4, Nisan..Elul=6..11,
                  //   AdarI=12, AdarII=13
    libhdate,     // Tishri=1 .. Elul=12; leap: AdarI=13, AdarII=14 (6 unused)
};

#endif // HEBREW_COMMON_H
