#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/kernkeys/kernkeys.h"

static char fuzz_text[4096];

static const char *const fuzz_words[] = {
    "\n",
    "\n",
    " ",
    "some",
    "file",
    ":",
    " kB",
    " avg10=0.00",
    " total=",
    "1",
    "7",
    "0",
    "99999999999",
    "max",
    "100000",
    ",",
    "-",
    "1023",
    "0::/",
    "/a",
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void kernkeys_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool kernkeys_fuzz_find(core_str_t text, const char *name) {
    uint64_t value = 77;
    uint64_t total = 77;
    bool found = kernkeys_find(text, core_str_from_cstr(name), &value);
    bool read = kernkeys_pressure(text, core_str_from_cstr(name), &total);
    kernkeys_fuzz_require(found || value == 77u);
    kernkeys_fuzz_require(read || total == 77u);
    kernkeys_fuzz_require(!found || !read);
    return found || read;
}

static bool kernkeys_fuzz_limit(core_str_t text) {
    kernlimit limit = {77, 78, false};
    bool read = kernkeys_limit(text, &limit);
    kernkeys_fuzz_require(read || (limit.amount == 77u && limit.period_us == 78u && !limit.none));
    kernkeys_fuzz_require(!limit.none || limit.amount == 0u);
    return read;
}

static bool kernkeys_fuzz_cpus(core_str_t text) {
    kerncpus set = {.count = 0};
    bool read = kernkeys_cpus(text, &set);
    uint32_t bits = 0;
    for (uint32_t cpu = 0; cpu < KERNKEYS_CPUS_MAX; cpu++) {
        bits += (set.word[cpu / 64u] >> (cpu % 64u)) & 1u;
    }
    kernkeys_fuzz_require(bits == set.count);
    kernkeys_fuzz_require(read == (set.count > 0u));
    return read;
}

static bool kernkeys_fuzz_own_group(core_str_t text) {
    core_str_t path = {NULL, 0};
    bool read = kernkeys_own_group(text, &path);
    kernkeys_fuzz_require(read == (path.len > 0u));
    kernkeys_fuzz_require(!read || (path.ptr[0] == '/' && path.ptr > text.ptr && path.ptr + path.len < text.ptr + text.len));
    return read;
}

static core_str_t kernkeys_fuzz_spell(const uint8_t *data, size_t size) {
    core_buf_t into;
    kernkeys_fuzz_require(core_buf_init(&into, fuzz_text, sizeof fuzz_text));
    for (size_t index = 0; index < size && !core_buf_overflow(&into); index++) {
        core_buf_put_str(&into, core_str_from_cstr(fuzz_words[data[index] % (sizeof fuzz_words / sizeof fuzz_words[0])]));
    }
    return core_buf_str(&into);
}

static void kernkeys_fuzz_all(core_str_t text) {
    bool read = kernkeys_fuzz_find(text, "some");
    read = kernkeys_fuzz_find(text, "file") || read;
    read = kernkeys_fuzz_limit(text) || read;
    read = kernkeys_fuzz_cpus(text) || read;
    read = kernkeys_fuzz_own_group(text) || read;
    kernkeys_fuzz_require(!read || text.ptr[text.len - 1u] == '\n');
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    kernkeys_fuzz_all((core_str_t){(const char *)data, size});
    kernkeys_fuzz_all(kernkeys_fuzz_spell(data, size));
    return 0;
}
