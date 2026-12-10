// Cross-check add_months implementations against a stepwise RD-space
// reference. The reference uses hebrew_hdate for all RD/month-size work so it
// is independent of benjoffe. Comparisons are done in RD-space: each impl
// converts its own result to RD with its own to_rd, and we diff those.
// Day is pinned to 1 so month-length mismatches don't introduce semantic
// ambiguity.

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

#include "hebrew/common.h"
#include "hebrew/algorithms/benjoffe.hpp"
#include "hebrew/algorithms/hdate.hpp"
#include "hebrew/algorithms/icu.hpp"

// Stepwise reference for add_months with day=1 inputs.
// Takes the start as an RD (so the caller does its own input conversion in its
// own month-convention) and returns the final RD. All stepwise work — walking
// months by their length, snapping back to day 1 — goes through hdate.hpp, so
// the per-step logic doesn't reuse benjoffe's month_size or from_rd.
// Forward:  rd(y, m, 1) + size(m) days = rd(y, m+1, 1).
// Backward: rd(y, m, 1) - 1 day = last day of (y, m-1); snap to day 1.
static int32_t reference_add_months_rd(int32_t rd, int32_t amount) {
    const int32_t sign = amount > 0 ? 1 : -1;
    amount = amount < 0 ? -amount : amount;
    for (int32_t i = 0; i < amount; i++) {
        if (sign > 0) {
            hebrew_date_t hd = hebrew_hdate::from_rd(rd);
            uint32_t dim = hebrew_hdate::month_size(hd.month, hebrew_hdate::year_size(hd.year));
            rd += int32_t(dim);
        } else {
            hebrew_date_t prev = hebrew_hdate::from_rd(rd - 1);
            rd = hebrew_hdate::to_rd(prev.year, prev.month, 1);
        }
    }
    return rd;
}

// benjoffe month numbering (Tishri=1): 1..12 non-leap, 1..13 leap (AdarI=6, AdarII=7).
// ICU      month numbering (Tishri=0): 0..4,6..12 non-leap (skips 5=AdarI), 0..12 leap.
static uint32_t ben_to_icu_month(uint32_t m_ben, bool leap) {
    if (leap) return m_ben - 1;
    return (m_ben <= 5) ? m_ben - 1 : m_ben;
}

// A single test case: inputs plus the reference RD, pre-anchored for both
// benjoffe and icu month-conventions (each impl's own to_rd gave us the
// start RD, and the walk through hdate gave us the target RD).
struct Case {
    int32_t  year;
    bool     leap;
    uint32_t m_ben;
    uint32_t m_icu;
    int32_t  amount;
    int32_t  ref_rd_ben;   // target RD when start was via benjoffe.to_rd
    int32_t  ref_rd_icu;   // target RD when start was via icu.to_rd
};

template <typename Run>
static uint64_t run_suite(const char* label, const std::vector<Case>& cases, Run run) {
    const uint64_t N = cases.size();
    uint64_t errs = 0;
    for (uint64_t i = 0; i < N; ++i) {
        if ((i & ((1ull << 12) - 1)) == 0) {
            std::printf("\r%s: %llu / %llu  errs=%llu   ",
                        label,
                        (unsigned long long)i, (unsigned long long)N,
                        (unsigned long long)errs);
            std::fflush(stdout);
        }
        if (!run(cases[i])) ++errs;
    }
    std::printf("\r%s: %llu / %llu  errs=%llu   \n",
                label,
                (unsigned long long)N, (unsigned long long)N,
                (unsigned long long)errs);
    return errs;
}

int main() {
    constexpr uint64_t N = 1ull << 14;
    // Months to add, in either direction.
    constexpr int32_t AMOUNT_RANGE = 10'000;
    // hdate's from_rd clamps year<1 to 1, so keep the stepwise walk well above
    // that floor: worst-case backward walk is AMOUNT_RANGE months ≈ 835 years.
    constexpr int32_t YEAR_LO      = 1000;
    constexpr int32_t YEAR_HI      = 100'000;

    std::mt19937_64 rng(0xC0FFEE);
    std::uniform_int_distribution<int32_t> year_dist(YEAR_LO, YEAR_HI);
    std::uniform_int_distribution<int32_t> amt_dist(-AMOUNT_RANGE, AMOUNT_RANGE);
    std::uniform_int_distribution<uint32_t> u32(0, UINT32_MAX);

    // Build the case list up front — each walks the hdate-backed reference
    // once per impl convention.
    std::vector<Case> cases;
    cases.reserve(N);
    for (uint64_t i = 0; i < N; ++i) {
        int32_t  year   = year_dist(rng);
        bool     leap   = hebrew_benjoffe::is_leap(year);
        uint32_t m_ben  = (u32(rng) % (leap ? 13u : 12u)) + 1;
        uint32_t m_icu  = ben_to_icu_month(m_ben, leap);
        int32_t  amount = amt_dist(rng);
        int32_t  start_ben = hebrew_benjoffe::to_rd(year, m_ben, 1);
        int32_t  start_icu = hebrew_icu::to_rd(year, m_icu, 1);
        int32_t  ref_ben = reference_add_months_rd(start_ben, amount);
        int32_t  ref_icu = reference_add_months_rd(start_icu, amount);
        cases.push_back({ year, leap, m_ben, m_icu, amount, ref_ben, ref_icu });
    }

    uint64_t ben_errs = run_suite("benjoffe ", cases, [](const Case& c) {
        hebrew_date_t out = hebrew_benjoffe::add_months(
            hebrew_date_t{ c.year, c.m_ben, 1 }, c.amount);
        int32_t rd = hebrew_benjoffe::to_rd(out.year, out.month, out.day);
        return rd == c.ref_rd_ben;
    });

    uint64_t icu_errs = run_suite("icu      ", cases, [](const Case& c) {
        hebrew_date_t out = hebrew_icu::add_months(
            hebrew_date_t{ c.year, c.m_icu, 1 }, c.amount);
        int32_t rd = hebrew_icu::to_rd(out.year, out.month, out.day);
        return rd == c.ref_rd_icu;
    });

    std::printf("result: benjoffe=%llu errors, icu=%llu errors (out of %llu)\n",
                (unsigned long long)ben_errs, (unsigned long long)icu_errs,
                (unsigned long long)N);
    return (ben_errs == 0 && icu_errs == 0) ? 0 : 1;
}
