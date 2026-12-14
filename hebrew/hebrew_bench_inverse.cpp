#include <benchmark/benchmark.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "hebrew/algorithms/reingold_dershowitz.hpp"
#include "hebrew/algorithms/icu.hpp"
#include "hebrew/algorithms/icu-cached.hpp"
#ifdef ENABLE_ICU4X
#include "hebrew/algorithms/icu4x_calc.hpp"
#include "hebrew/algorithms/icu4x_capi.hpp"
#endif
#include "hebrew/algorithms/benjoffe.hpp"
#include "hebrew/algorithms/hdate.hpp"
#include "hebrew/algorithms/hdate-cached.hpp"
#include "hebrew/algorithms/libhdate.hpp"
#include "hebrew/algorithms/mushinsky.hpp"
#include "hebrew/algorithms/shapir.hpp"
#include "hebrew/algorithms/ydate.hpp"

#ifdef __clang__
#define NOVECTOR  _Pragma("clang loop vectorize(disable)")
#else
#define NOVECTOR  _Pragma("GCC novector")
#endif

static constexpr int32_t TODAY_RD = 739732; // 2026-04-26
static constexpr int32_t RANGE    = 146097; // ~400 years in days
static size_t COUNT = 1 << 16;
static bool latency_mode = false;

static std::vector<hebrew_date_t> hebrew_dates;
static std::vector<int32_t>       results;

static void init_data() {
    std::uniform_int_distribution<int32_t> dist(TODAY_RD - RANGE, TODAY_RD + RANGE);
    std::mt19937 rng;
    hebrew_dates.resize(COUNT);
    for (auto& d : hebrew_dates) d = hebrew_reingold::from_rd(dist(rng));
    results.resize(COUNT);
}

// Results go to an output array (rather than a per-element DoNotOptimize),
// so iterations stay independent.
#define ARRAYLOOP(name, suffix, pragma, expr)                                    \
__attribute__((noinline)) static void name##_##suffix() {                        \
    const hebrew_date_t* in  = hebrew_dates.data();                              \
    int32_t*             out = results.data();                                   \
    const size_t         n   = hebrew_dates.size();                              \
pragma                                                                            \
    for (size_t i = 0; i < n; ++i) {                                             \
        const hebrew_date_t& d = in[i];                                          \
        out[i] = expr;                                                           \
    }                                                                            \
    benchmark::DoNotOptimize(out);                                               \
}

// Each input = array value with its year XOR'd by the previous result's low 8
// bits, forcing a serial dependency chain that measures per-call latency rather
// than throughput. Perturbing only the year by up to 255 keeps (year, month,
// day) a valid Hebrew date for every algorithm, including those with narrower
// domains.
#define LATENCYLOOP(name, expr)                                                  \
__attribute__((noinline)) static void name##_latencyloop() {                     \
    int32_t carry = 0;                                                           \
NOVECTOR                                                                          \
    for (const hebrew_date_t& d_base : hebrew_dates) {                           \
        hebrew_date_t d = d_base;                                                \
        d.year ^= (carry & 0xFF);                                                \
        carry = expr;                                                            \
        benchmark::DoNotOptimize(carry);                                         \
    }                                                                            \
}

#define BENCH(name, expr)                                                        \
ARRAYLOOP(name, scalarloop, NOVECTOR,  expr)                                     \
LATENCYLOOP(name, expr)                                                          \
static void name(benchmark::State& state) {                                      \
    auto t0 = std::chrono::steady_clock::now();                                  \
    for (auto _ : state) {                                                       \
        if (latency_mode)     name##_latencyloop();                              \
        else                  name##_scalarloop();                               \
    }                                                                            \
    double ns = std::chrono::duration<double, std::nano>(                        \
        std::chrono::steady_clock::now() - t0).count();                          \
    state.counters["ns/rd"] = ns / (double(state.iterations()) * double(COUNT)); \
}                                                                                \
BENCHMARK(name);

BENCH(bench_baseline,                     int32_t(d.year ^ d.month ^ d.day))
BENCH(bench_benjoffe_to_rd,   hebrew_benjoffe::to_rd(d.year, d.month, d.day))
BENCH(bench_hdate_to_rd,                  hebrew_hdate::to_rd(d.year, d.month, d.day))
BENCH(bench_hdate_cached_to_rd,           hebrew_hdate_cached::to_rd(d.year, d.month, d.day))
BENCH(bench_icu_to_rd,                    hebrew_icu::to_rd(d.year, d.month, d.day))
BENCH(bench_icu_cached_to_rd,             hebrew_icu_cached::to_rd(d.year, d.month, d.day))
#ifdef ENABLE_ICU4X
BENCH(bench_icu4x_calc_to_rd,             hebrew_icu4x_calc::to_rd(d.year, d.month, d.day))
BENCH(bench_icu4x_capi_to_rd,             hebrew_icu4x_capi::to_rd(d.year, d.month, d.day))
#endif
BENCH(bench_libhdate_to_rd,               hebrew_libhdate::to_rd(d.year, d.month, d.day))
BENCH(bench_mushinsky_to_rd,              hebrew_mushinsky::to_rd(d.year, d.month, d.day))
BENCH(bench_reingold_to_rd,               hebrew_reingold::to_rd(d.year, d.month, d.day))
BENCH(bench_shapir_to_rd,                 hebrew_shapir::to_rd(d.year, d.month, d.day))
BENCH(bench_ydate_to_rd,                  hebrew_ydate::to_rd(d.year, d.month, d.day))

int main(int argc, char** argv) {
    std::vector<char*> bm_argv;
    bm_argv.push_back(argv[0]);

    auto parse_val = [&](int& i, const char* key) -> const char* {
        size_t klen = std::strlen(key);
        if (std::strncmp(argv[i], key, klen) == 0) {
            if (argv[i][klen] == '=' ) return argv[i] + klen + 1;
            if (argv[i][klen] == '\0' && i + 1 < argc) return argv[++i];
        }
        return nullptr;
    };

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "-latency") == 0)
            latency_mode = true;
        else if (const char* v = parse_val(i, "-count"))
            COUNT = std::stoul(v);
        else if (const char* v = parse_val(i, "-repeat")) {
            static char buf[64];
            std::snprintf(buf, sizeof(buf), "--benchmark_repetitions=%s", v);
            bm_argv.push_back(buf);
        } else
            bm_argv.push_back(argv[i]);
    }
    init_data();
    int bm_argc = int(bm_argv.size());
    benchmark::Initialize(&bm_argc, bm_argv.data());
    if (benchmark::ReportUnrecognizedArguments(bm_argc, bm_argv.data())) return 1;
    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
    return 0;
}
