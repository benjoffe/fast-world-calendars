// Measures the optimised binary footprint of each Hebrew calendar
// algorithm's from_rd / to_rd. Each algorithm is compiled to its own small
// object file (see asmsize_stub.cpp.in), so the object contains *only* that
// algorithm's two wrappers plus whatever helpers/tables they inline — no
// unrelated anonymous rodata to inflate the measurement.
//
// For each .o we use:
//   - `size` to get the exact __TEXT and __DATA / __const section sizes.
//   - `nm`   to get the per-wrapper code size (gap-based inside the object,
//            which is reliable because the only text symbols in the .o are
//            the algorithm's own).
//
// Reporter prints one table: from_rd code, to_rd code, data, total.
//
// "data" = every byte in the object beyond the two wrapper functions
// themselves. That covers: helper function bodies the compiler emitted out
// of line (e.g. hdate's Tables ctor), static constexpr arrays (icu's
// MONTH_START), function-local statics (hdate's tables()::t), and guard
// variables. I.e. "additional bytes this algorithm contributes to a
// binary, on top of the two wrappers."

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifndef ASMSIZE_STUB_DIR
#error "ASMSIZE_STUB_DIR must be defined (points at the per-algorithm .o dir)"
#endif

// Algorithm tags, generated from ASMSIZE_ALGS in CMakeLists.txt. Each matches
// the asmsize_<tag>_from_rd / _to_rd symbols in <tag>.o.
static const char* const kAlgs[] = {
#include "asmsize_tags.inc"
};

static std::string run(const std::string& cmd) {
    std::string out;
    FILE* f = popen(cmd.c_str(), "r");
    if (!f) return out;
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    pclose(f);
    return out;
}

// Per-section byte counts. `code` = __text (instructions only), `rodata` =
// __const + __cstring (read-only constants), `data` = __data + __bss +
// anything else mutable. On Mach-O the plain `size` command lumps __text
// and __const together under "__TEXT", so we use `size -m` which prints
// each section individually.
struct SectionSizes {
    uint64_t code   = 0;  // __text
    uint64_t rodata = 0;  // __const / __cstring / __literal*
    uint64_t data   = 0;  // __data / __bss / __common / etc.
};
static SectionSizes read_section_sizes(const std::string& obj_path) {
    SectionSizes s;
    std::string out = run("size -m '" + obj_path + "' 2>/dev/null");
    // Lines look like:
    //   "\tSection (__TEXT, __text): 3168"
    //   "\tSection (__TEXT, __const): 168"
    // DWARF / LD / compact_unwind sections aren't loaded at runtime -- skip.
    size_t pos = 0;
    while (pos < out.size()) {
        size_t nl = out.find('\n', pos);
        std::string ln = out.substr(pos, nl - pos);
        pos = (nl == std::string::npos) ? out.size() : nl + 1;

        size_t open = ln.find('(');
        size_t comma = ln.find(',', open);
        size_t close = ln.find(')', comma);
        size_t colon = ln.find(':', close);
        if (open == std::string::npos || comma == std::string::npos ||
            close == std::string::npos || colon == std::string::npos) continue;

        auto trim = [](std::string v) {
            size_t a = v.find_first_not_of(" \t");
            size_t b = v.find_last_not_of(" \t");
            if (a == std::string::npos) return std::string();
            return v.substr(a, b - a + 1);
        };
        std::string seg  = trim(ln.substr(open + 1, comma - open - 1));
        std::string sect = trim(ln.substr(comma + 1, close - comma - 1));
        unsigned long long bytes = 0;
        if (std::sscanf(ln.c_str() + colon + 1, " %llu", &bytes) != 1) continue;

        // Skip debug / linker / unwind sections — they are not part of the
        // program's runtime footprint.
        if (seg == "__DWARF") continue;
        if (seg == "__LD")    continue;
        if (sect == "__compact_unwind" || sect == "__eh_frame") continue;

        if (sect == "__text") s.code += bytes;
        else if (seg == "__TEXT") s.rodata += bytes;   // __const, __cstring, __literal*
        else s.data += bytes;                           // __DATA, __DATA_CONST, __bss, ...
    }
    return s;
}

// From a single .o, return the sizes of the two wrapper functions. Mach-O's
// nm reports size=0, so we compute from the gap to the next text symbol in
// the same object. In a stub .o the only text symbols are the algorithm's,
// so this is unambiguous.
struct WrapperSizes {
    uint64_t from_code = 0;
    uint64_t to_code   = 0;
};
static WrapperSizes read_wrapper_sizes(const std::string& obj_path,
                                       const char* tag,
                                       uint64_t text_total) {
    WrapperSizes w;
    std::string out = run("nm --print-size --radix=d -n '" +
                          obj_path + "' 2>/dev/null");
    struct Row { uint64_t addr; uint64_t size; std::string name; };
    std::vector<Row> text_syms;
    char line[1024];
    size_t pos = 0;
    while (pos < out.size()) {
        size_t nl = out.find('\n', pos);
        std::string ln = out.substr(pos, nl - pos);
        pos = (nl == std::string::npos) ? out.size() : nl + 1;
        if (ln.empty()) continue;

        // Parse "<addr> [<size>] <type> <name>"
        std::snprintf(line, sizeof(line), "%s", ln.c_str());
        char* saveptr = nullptr;
        char* tok1 = strtok_r(line, " \t", &saveptr);
        char* tok2 = strtok_r(nullptr, " \t", &saveptr);
        char* tok3 = strtok_r(nullptr, " \t", &saveptr);
        char* tok4 = strtok_r(nullptr, " \t", &saveptr);
        if (!tok1 || !tok2 || !tok3) continue;

        char* end = nullptr;
        unsigned long long t2 = std::strtoull(tok2, &end, 10);
        bool t2_is_num = (end && *end == 0);

        uint64_t addr = std::strtoull(tok1, nullptr, 10);
        uint64_t size = 0;
        char type = 0;
        const char* name = nullptr;
        if (t2_is_num && tok4) {
            size = t2;
            type = tok3[0];
            name = tok4;
        } else {
            type = tok2[0];
            name = tok3;
        }
        // Keep text symbols only. Both 'T' (global) and 't' (local) sit in
        // __text — both can mark function boundaries. Skip Mach-O's
        // synthetic "ltmp*" section markers; they share an address with
        // the real symbol and would zero out gap-based sizing.
        if (type != 'T' && type != 't') continue;
        if (!name) continue;
        std::string n = name;
        if (!n.empty() && n[0] == '_') n.erase(0, 1);
        if (n.rfind("ltmp", 0) == 0) continue;
        text_syms.push_back({ addr, size, n });
    }
    std::sort(text_syms.begin(), text_syms.end(),
              [](const Row& a, const Row& b){ return a.addr < b.addr; });
    for (size_t i = 0; i < text_syms.size(); ++i) {
        if (text_syms[i].size != 0) continue;
        for (size_t j = i + 1; j < text_syms.size(); ++j) {
            if (text_syms[j].addr > text_syms[i].addr) {
                text_syms[i].size = text_syms[j].addr - text_syms[i].addr;
                break;
            }
        }
        // Last symbol: use __TEXT section end.
        if (text_syms[i].size == 0 && text_total > text_syms[i].addr) {
            text_syms[i].size = text_total - text_syms[i].addr;
        }
    }

    std::string from_sym = std::string("asmsize_") + tag + "_from_rd";
    std::string to_sym   = std::string("asmsize_") + tag + "_to_rd";
    for (const auto& r : text_syms) {
        if (r.name == from_sym) w.from_code = r.size;
        else if (r.name == to_sym) w.to_code = r.size;
    }
    return w;
}

static void print_rule(size_t name_w, const std::vector<int>& cols) {
    std::printf("%-*s", (int)name_w, std::string(name_w, '-').c_str());
    for (int w : cols) std::printf("  %*s", w, std::string(w, '-').c_str());
    std::printf("\n");
}

int main() {
    const std::string dir = ASMSIZE_STUB_DIR;

    struct Row {
        uint64_t from_code;
        uint64_t to_code;
        uint64_t data;   // bytes beyond the measured wrappers themselves
    };
    std::vector<Row> rows;
    rows.reserve(sizeof(kAlgs)/sizeof(kAlgs[0]));

    for (const char* tag : kAlgs) {
        std::string obj = dir + "/" + tag + ".o";
        auto sz = read_section_sizes(obj);
        auto w  = read_wrapper_sizes(obj, tag, sz.code);
        // "data" column: everything in the object that isn't one of the
        // measured wrapper function bodies. Includes out-of-line helper
        // code (e.g. hdate's Tables ctor), read-only tables, and mutable data.
        uint64_t wrappers = w.from_code + w.to_code;
        uint64_t shared_code = (sz.code > wrappers) ? sz.code - wrappers : 0;
        uint64_t data = shared_code + sz.rodata + sz.data;
        rows.push_back({ w.from_code, w.to_code, data });
    }

    size_t name_w = std::strlen("Algorithm");
    for (const char* tag : kAlgs) {
        name_w = std::max(name_w, std::strlen(tag));
    }
    const int cw = 10;

    std::printf("%-*s  %*s  %*s  %*s  %*s\n",
                (int)name_w, "Algorithm",
                cw, "from_rd", cw, "to_rd",
                cw, "data", cw, "total");
    print_rule(name_w, {cw, cw, cw, cw});
    for (size_t i = 0; i < rows.size(); ++i) {
        uint64_t total = rows[i].from_code + rows[i].to_code + rows[i].data;
        std::printf("%-*s  %*llu  %*llu  ", (int)name_w, kAlgs[i],
                    cw, (unsigned long long)rows[i].from_code,
                    cw, (unsigned long long)rows[i].to_code);
        std::printf("%*llu  %*llu\n",
                    cw, (unsigned long long)rows[i].data,
                    cw, (unsigned long long)total);
    }
    return 0;
}
