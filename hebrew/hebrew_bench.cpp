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
#include "gregorian/algorithms/baum.hpp"
#include "gregorian/algorithms/benjoffe_fast32_v2.hpp"
#include "gregorian/algorithms/boost.hpp"
#include "gregorian/algorithms/fliegel_flandern.hpp"
#include "gregorian/algorithms/hatcher.hpp"
#include "gregorian/algorithms/libcxx.hpp"
#include "gregorian/algorithms/neri_schneider.hpp"
#include "gregorian/algorithms/openjdk.hpp"

#ifdef __clang__
#define NOVECTOR  _Pragma("clang loop vectorize(disable)")
#else
#define NOVECTOR  _Pragma("GCC novector")
#endif

static constexpr int32_t TODAY_RD = 739732; // 2026-04-26
static constexpr int32_t RANGE    = 146097; // ~400 years in days
static constexpr int32_t UNIX_EPOCH_RD = 719163; // Gregorian algorithms take days since 1970
static size_t COUNT = 1 << 24;
static bool latency_mode = false;

static std::vector<int32_t> rata_dies;

static void init_data() {
    std::uniform_int_distribution<int32_t> dist(TODAY_RD - RANGE, TODAY_RD + RANGE);
    std::mt19937 rng;
    rata_dies.resize(COUNT);
    for (auto& n : rata_dies) n = dist(rng);
}

// Throughput loop: the asm barrier keeps each result live in registers without
// a store, so iterations stay independent (DoNotOptimize would spill to memory).
#define SCALARLOOP(name, expr)                                                   \
__attribute__((noinline)) static void name##_scalarloop() {                      \
NOVECTOR                                                                          \
    for (int32_t rd : rata_dies) {                                               \
        hebrew_date_t r = expr;                                                  \
        asm volatile("" :: "r"(r.year), "r"(r.month), "r"(r.day));               \
    }                                                                            \
}

// Each input = array value XOR previous result, forcing a serial dependency
// chain that measures per-call latency rather than throughput. The carry is
// masked to the low 8 bits so rd stays well inside the valid input range
// (±255 days of perturbation around the original ±400-year window) for every
// algorithm, including those with narrower domains.
#define LATENCYLOOP(name, expr)                                                  \
__attribute__((noinline)) static void name##_latencyloop() {                     \
    int32_t carry = 0;                                                           \
NOVECTOR                                                                          \
    for (int32_t rd_base : rata_dies) {                                          \
        int32_t rd = rd_base ^ (carry & 0xFF);                                   \
        hebrew_date_t r = expr;                                                  \
        carry ^= r.year ^ int32_t(r.month) ^ int32_t(r.day);                     \
        benchmark::DoNotOptimize(carry);                                         \
    }                                                                            \
}

#define BENCH(name, expr)                                                        \
SCALARLOOP(name, expr)                                                           \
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

BENCH(bench_baseline,                        (hebrew_date_t{rd, 0, 0}))
BENCH(bench_benjoffe_from_rd,                hebrew_benjoffe::from_rd(rd))
BENCH(bench_hdate_from_rd,                   hebrew_hdate::from_rd(rd))
BENCH(bench_hdate_cached_from_rd,            hebrew_hdate_cached::from_rd(rd))
BENCH(bench_icu_from_rd,                     hebrew_icu::from_rd(rd))
BENCH(bench_icu_cached_from_rd,              hebrew_icu_cached::from_rd(rd))
#ifdef ENABLE_ICU4X
BENCH(bench_icu4x_calc_from_rd,              hebrew_icu4x_calc::from_rd(rd))
BENCH(bench_icu4x_capi_from_rd,              hebrew_icu4x_capi::from_rd(rd))
#endif
BENCH(bench_libhdate_from_rd,                hebrew_libhdate::from_rd(rd))
BENCH(bench_mushinsky_from_rd,               hebrew_mushinsky::from_rd(rd))
BENCH(bench_reingold_from_rd,                hebrew_reingold::from_rd(rd))
BENCH(bench_shapir_from_rd,                  hebrew_shapir::from_rd(rd))
BENCH(bench_ydate_from_rd,                   hebrew_ydate::from_rd(rd))
BENCH(compare____gregorian_baum,             baum::to_date(rd - UNIX_EPOCH_RD))
BENCH(compare____gregorian_benjoffe_fast32_v2, benjoffe_fast32_v2::to_date(rd - UNIX_EPOCH_RD))
BENCH(compare____gregorian_boost,            boost::to_date(rd - UNIX_EPOCH_RD))
BENCH(compare____gregorian_fliegel_flandern, fliegel_flandern::to_date(rd - UNIX_EPOCH_RD))
BENCH(compare____gregorian_hatcher,          hatcher::to_date(rd - UNIX_EPOCH_RD))
BENCH(compare____gregorian_hinnant,          libcxx::to_date(rd - UNIX_EPOCH_RD))
BENCH(compare____gregorian_openjdk,          openjdk::to_date(rd - UNIX_EPOCH_RD))
BENCH(compare____gregorian_neri_schneider,   neri_schneider::to_date(rd - UNIX_EPOCH_RD))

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
