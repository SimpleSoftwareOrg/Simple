#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/buckread/tests/buckread_kit.h"

enum { FUZZ_BYTES = 65536 };

static const char *const fuzz_words[] = {
    "load(\"@gate//rules:c.bzl\", \"c_library\", \"c_test\")\n",
    "c_test(",
    "c_library(",
    "name = ",
    "srcs = ",
    "deps = ",
    "size = ",
    "\"x\"",
    "\":x\"",
    "\"//lib/a\"",
    "\"y\"",
    "_A",
    "_A = ",
    "glob(",
    "exclude = ",
    "[",
    "]",
    ")",
    ", ",
    " + ",
    "\n",
    "#",
    "True",
    "12",
    "if ",
    "c_test(name = \"x\", ",
    "\")\nc_test(name = \"",
};

static const char fuzz_package[] = "lib/a";
static char fuzz_text[FUZZ_BYTES];
static char fuzz_first[BUCKREAD_BYTES + 1];
static char fuzz_second[BUCKREAD_BYTES + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool fuzz_inside(core_str_t part, core_str_t whole) {
    return part.len == 0u || (part.ptr >= whole.ptr && part.len <= whole.len && (size_t)(part.ptr - whole.ptr) <= whole.len - part.len);
}

static void fuzz_check_item(const buckread_item *item, core_str_t text) {
    const core_str_t package = core_str_from_cstr(fuzz_package);
    fuzz_require(item->sort <= BUCKREAD_TRUTH);
    fuzz_require(fuzz_inside(item->text, text));
    fuzz_require(fuzz_inside(item->cell, text));
    fuzz_require(fuzz_inside(item->package, text) || fuzz_inside(item->package, package));
    fuzz_require((item->glob != 0u) == (item->sort == BUCKREAD_PATTERN || item->sort == BUCKREAD_LEFT_OUT));
}

static void fuzz_check_rows(const buckread_answer *answer, core_str_t text) {
    const buckread_memory *memory = buckread_kit_memory();
    uint32_t next = 0;
    for (uint32_t index = 0; index < answer->targets; index++) {
        const buckread_target *target = &memory->targets[index];
        fuzz_require(target->kind < BUCKREAD_KINDS && target->name.len > 0u && fuzz_inside(target->name, text));
        fuzz_require(target->first_argument == next && target->argument_count <= answer->arguments - next);
        next += target->argument_count;
    }
    fuzz_require(next == answer->arguments);
    for (uint32_t index = 0; index < answer->arguments; index++) {
        const buckread_argument *argument = &memory->arguments[index];
        fuzz_require(argument->name.len > 0u && fuzz_inside(argument->name, text));
        fuzz_require(argument->first_item <= answer->items && argument->item_count <= answer->items - argument->first_item);
        fuzz_require(argument->list || argument->item_count == 1u);
    }
    for (uint32_t index = 0; index < answer->items; index++) {
        fuzz_check_item(&memory->items[index], text);
    }
}

static void fuzz_check_refusal(const buckread_answer *answer, core_str_t text) {
    size_t lines = 1;
    for (size_t place = 0; place < text.len; place++) {
        lines += text.ptr[place] == '\n' ? 1u : 0u;
    }
    fuzz_require(answer->targets == 0u && answer->arguments == 0u && answer->items == 0u);
    fuzz_require(answer->line > 0u && answer->line <= lines && fuzz_inside(answer->word, text));
}

static void fuzz_read_again(const buckread_answer *answer) {
    const core_str_t package = core_str_from_cstr(fuzz_package);
    buckread_answer again;
    if (!buckread_kit_write(fuzz_first, sizeof fuzz_first)) {
        return;
    }
    again = buckread_kit_read(core_str_from_cstr(fuzz_first), package);
    fuzz_require(again.code == BUCKREAD_READ && again.targets == answer->targets && again.arguments == answer->arguments);
    fuzz_require(buckread_kit_write(fuzz_second, sizeof fuzz_second));
    fuzz_require(strcmp(fuzz_first, fuzz_second) == 0);
}

static void fuzz_read(core_str_t text) {
    buckread_answer answer = buckread_kit_read(text, core_str_from_cstr(fuzz_package));
    if (answer.code != BUCKREAD_READ) {
        fuzz_check_refusal(&answer, text);
        return;
    }
    fuzz_check_rows(&answer, text);
    fuzz_read_again(&answer);
}

static core_str_t fuzz_at_the_end(core_str_t text) {
    char *start = fuzz_text + (sizeof fuzz_text - text.len);
    memmove(start, text.ptr, text.len);
    return (core_str_t){start, text.len};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t into;
    if (size > FUZZ_BYTES) {
        return 0;
    }
    fuzz_read((core_str_t){(const char *)data, size});
    (void)core_buf_init(&into, fuzz_text, sizeof fuzz_text);
    for (size_t place = 0; place < size && !core_buf_overflow(&into); place++) {
        core_buf_put_str(&into, core_str_from_cstr(fuzz_words[data[place] % (sizeof fuzz_words / sizeof fuzz_words[0])]));
    }
    fuzz_read(fuzz_at_the_end(core_buf_str(&into)));
    return 0;
}
