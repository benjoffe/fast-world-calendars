#pragma once
#include "../util/_date.hpp"

// Gregorian date: year, month [1..12], day [1..31].
// The ports in gregorian/algorithms/ use date32_t directly.
typedef date32_t gregorian_date32_t;
