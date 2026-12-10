#pragma once
#include <stdint.h>
#include <type_traits>

// Simple implementation of Granlund Montgomery floor division.
// https://gmplib.org/~tege/divcnst-pldi94.pdf (page 6).
// Floor division by a positive compile-time constant: rounds towards
// negative infinity (unlike C++ `/`, which truncates towards zero).
template <auto D>
constexpr decltype(D) floor_div(decltype(D) x) {
    static_assert(std::is_integral_v<decltype(D)> &&
        std::is_signed_v<decltype(D)> && D != 0,
        "divisor must be a signed non-zero integer");
    if constexpr (D > 0)
        return (x + (x < 0)) / D - (x < 0);
    else
        return (x - (x > 0)) / D - (x > 0);
}
