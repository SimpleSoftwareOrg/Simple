#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/kerntables/kerntables.h"

typedef bool (*kerntables_fuzz_reader)(kernrows *rows, core_str_t *name);

static char fuzz_text[4096];

static const char *const fuzz_words[] = {
    "\n",
    "\n",
    " ",
    "cpu",
    "1",
    "cpu0 1 2 3 4 5 6 7 8 9 10",
    "8:0 ",
    "8 0 sda",
    " 1 2 3 4 5 6 7 8",
    " 9 10 11",
    "lo:",
    " | ",
    "rbytes=1 ",
    "wbytes=2 ",
    "rios=3 ",
    "wios=4 ",
    "x=5 ",
    "99999999999",
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void kerntables_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool kerntables_fuzz_cpu(kernrows *rows, core_str_t *name) {
    kerncpu_row row = {0};
    *name = (core_str_t){NULL, 0};
    return kerntables_cpu(rows, &row);
}

static bool kerntables_fuzz_disk(kernrows *rows, core_str_t *name) {
    kerndisk_row row = {0};
    bool read = kerntables_disk(rows, &row);
    *name = row.name;
    kerntables_fuzz_require(read == (name->len > 0u));
    return read;
}

static bool kerntables_fuzz_card(kernrows *rows, core_str_t *name) {
    kerncard_row row = {0};
    bool read = kerntables_card(rows, &row);
    *name = row.name;
    kerntables_fuzz_require(read == (name->len > 0u));
    return read;
}

static bool kerntables_fuzz_group(kernrows *rows, core_str_t *name) {
    kerngroup_row row = {0};
    *name = (core_str_t){NULL, 0};
    return kerntables_group(rows, &row);
}

static void kerntables_fuzz_read(core_str_t text, kerntables_fuzz_reader reader) {
    kernrows rows;
    core_str_t name;
    size_t before = text.len;
    bool was_broken;
    kerntables_open(&rows, text);
    while (reader(&rows, &name)) {
        kerntables_fuzz_require(!rows.broken && rows.rest.len < before);
        kerntables_fuzz_require(rows.rest.ptr + rows.rest.len == text.ptr + text.len);
        kerntables_fuzz_require(name.len == 0u || (name.ptr >= text.ptr && name.ptr + name.len < rows.rest.ptr));
        before = rows.rest.len;
    }
    was_broken = rows.broken;
    kerntables_fuzz_require(!reader(&rows, &name) && rows.broken == was_broken);
}

static core_str_t kerntables_fuzz_spell(const uint8_t *data, size_t size) {
    core_buf_t into;
    kerntables_fuzz_require(core_buf_init(&into, fuzz_text, sizeof fuzz_text));
    for (size_t index = 0; index < size && !core_buf_overflow(&into); index++) {
        core_buf_put_str(&into, core_str_from_cstr(fuzz_words[data[index] % (sizeof fuzz_words / sizeof fuzz_words[0])]));
    }
    return core_buf_str(&into);
}

static void kerntables_fuzz_all(core_str_t text) {
    kerntables_fuzz_read(text, kerntables_fuzz_cpu);
    kerntables_fuzz_read(text, kerntables_fuzz_disk);
    kerntables_fuzz_read(text, kerntables_fuzz_card);
    kerntables_fuzz_read(text, kerntables_fuzz_group);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    kerntables_fuzz_all((core_str_t){(const char *)data, size});
    kerntables_fuzz_all(kerntables_fuzz_spell(data, size));
    return 0;
}
