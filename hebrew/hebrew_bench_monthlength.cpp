#include <benchmark/benchmark.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "hebrew/algorithms/reingold_dershowitz.hpp"
#include "hebrew/algorithms/benjoffe.hpp"
#include "hebrew/algorithms/hdate.hpp"
#include "hebrew/algorithms/hdate-cached.hpp"
#include "hebrew/algorithms/ydate.hpp"

#ifdef __clang__
#define NOVECTOR  _Pragma("clang loop vectorize(disable)")
#else
#define NOVECTOR  _Pragma("GCC novector")
#endif

static size_t COUNT = 1 << 24;
static bool latency_mode = false;

// Pre-chosen (month, year_size) pairs drawn uniformly from the six valid
// Hebrew year lengths {353, 354, 355, 383, 384, 385}, with month ranging 1..12
// for non-leap years and 1..13 for leap years.
struct month_len_t { uint32_t month; uint32_t len; };
static std::vector<month_len_t> inputs;
static std::vector<int32_t>     results;

static void init_data() {
    static constexpr uint32_t LENS[6] = { 353, 354, 355, 383, 384, 385 };
    std::uniform_int_distribution<uint32_t> len_dist(0, 5);
    std::mt19937 rng;
    inputs.resize(COUNT);
    for (auto& e : inputs) {
        uint32_t len = LENS[len_dist(rng)];
        uint32_t maxm = len > 360 ? 13 : 12;
        std::uniform_int_distribution<uint32_t> mon_dist(1, maxm);
        e = { mon_dist(rng), len };
    }
    results.resize(COUNT);
}

#define ARRAYLOOP(name, suffix, pragma, expr)                                    \
__attribute__((noinline)) static void name##_##suffix() {                        \
    const month_len_t* in  = inputs.data();                                      \
    int32_t*           out = results.data();                                     \
    const size_t       n   = inputs.size();                                      \
pragma                                                                            \
    for (size_t i = 0; i < n; ++i) {                                             \
        const month_len_t& d = in[i];                                            \
        out[i] = expr;                                                           \
    }                                                                            \
    benchmark::DoNotOptimize(out);                                               \
}

// Latency loop: each iteration's month depends on the previous result, forcing
// a serial dependency chain. The carry is folded into month and masked to keep
// month in [1,8] so all algorithms (including hdate's table lookup) stay in
// their valid input domain.
#define LATENCYLOOP(name, expr)                                                  \
__attribute__((noinline)) static void name##_latencyloop() {                     \
    int32_t carry = 0;                                                           \
    const month_len_t* in = inputs.data();                                       \
    const size_t       n  = inputs.size();                                       \
NOVECTOR                                                                          \
    for (size_t i = 0; i < n; ++i) {                                             \
        const month_len_t base = in[i];                                          \
        const month_len_t d    = { 1u + ((base.month + uint32_t(carry)) & 7u),   \
                                   base.len };                                   \
        int32_t r = expr;                                                        \
        carry ^= r;                                                              \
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

BENCH(bench_baseline,                              int32_t(d.len ^ d.month))
BENCH(bench_benjoffe_days_in_month,    hebrew_benjoffe::month_size(d.month, d.len))
BENCH(bench_hdate_days_in_month,                   hebrew_hdate::month_size(d.month, d.len))
BENCH(bench_hdate_cached_days_in_month,            hebrew_hdate_cached::month_size(d.month, d.len))
BENCH(bench_ydate_days_in_month,                   hebrew_ydate::month_size(d.month, d.len))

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
