#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/factname/tests/factname_kit.h"

enum { FUZZ_WAYS = 3, FUZZ_WIDTHS = 9, FUZZ_LINES = 5 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void factname_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool factname_fuzz_event(core_str_t text) {
    char again[FACTNAME_TEXT_BYTES];
    factname_event event;
    if (!factname_event_read(text, &event)) {
        factname_fuzz_require(factname_kit_event_refused(text));
        return false;
    }
    factname_fuzz_require(factname_kit_event_good(&event));
    factname_fuzz_require(factname_event_write(again, &event) && core_str_eq(core_str_from_cstr(again), text));
    factname_kit_event_text(again, &event);
    factname_fuzz_require(core_str_eq(core_str_from_cstr(again), text));
    return true;
}

static bool factname_fuzz_run(core_str_t text) {
    char again[FACTNAME_TEXT_BYTES];
    factname_run run;
    if (!factname_run_read(text, &run)) {
        factname_fuzz_require(factname_kit_run_refused(text));
        return false;
    }
    factname_fuzz_require(factname_kit_run_good(&run));
    factname_fuzz_require(factname_run_write(again, &run) && core_str_eq(core_str_from_cstr(again), text));
    factname_kit_run_text(again, &run);
    factname_fuzz_require(core_str_eq(core_str_from_cstr(again), text));
    return true;
}

static void factname_fuzz_text(core_str_t text) {
    uint8_t key[FACTNAME_KEY_BYTES];
    bool is_event = factname_fuzz_event(text);
    bool is_run = factname_fuzz_run(text);
    factname_fuzz_require(!is_event || !is_run);
    factname_fuzz_require(factname_key(text, key) == (is_event || is_run));
}

static uint64_t factname_fuzz_take(core_str_t *input) {
    uint64_t value = 0;
    size_t width;
    if (input->len == 0u) return 0;
    width = (uint8_t)input->ptr[0] % FUZZ_WIDTHS;
    input->ptr++;
    input->len--;
    for (size_t place = 0; place < width && input->len > 0u; place++) {
        value = value << 8 | (uint8_t)input->ptr[0];
        input->ptr++;
        input->len--;
    }
    return value;
}

static factname_run factname_fuzz_fields(core_str_t input) {
    factname_run run = {0};
    run.event.cluster = factname_fuzz_take(&input) & UINT32_MAX;
    run.event.list = factname_fuzz_take(&input) & UINT32_MAX;
    run.event.writer = factname_fuzz_take(&input) & UINT32_MAX;
    run.event.system = factname_fuzz_take(&input) & UINT32_MAX;
    run.event.number = factname_fuzz_take(&input);
    run.project = factname_fuzz_take(&input) & UINT32_MAX;
    run.line = (factname_line)(factname_fuzz_take(&input) % FUZZ_LINES);
    run.change = factname_fuzz_take(&input);
    run.machine = factname_fuzz_take(&input) & UINT32_MAX;
    run.boot = factname_fuzz_take(&input);
    return run;
}

static void factname_fuzz_struct(core_str_t input) {
    const factname_run run = factname_fuzz_fields(input);
    char text[FACTNAME_TEXT_BYTES];
    char plain[FACTNAME_TEXT_BYTES];
    factname_run back;
    bool good = factname_kit_run_good(&run);
    factname_fuzz_require(factname_event_write(text, &run.event) == factname_kit_event_good(&run.event));
    factname_fuzz_require(factname_run_write(text, &run) == good);
    if (!good) {
        factname_fuzz_require(text[0] == '\0');
        return;
    }
    factname_kit_run_text(plain, &run);
    factname_fuzz_require(strcmp(text, plain) == 0);
    factname_fuzz_require(factname_run_read(core_str_from_cstr(text), &back));
    factname_fuzz_require(factname_kit_run_same(&run, &back) && factname_run_other(&run, &back) == FACTNAME_SAME);
}

static void factname_fuzz_changed(uint8_t choice, core_str_t input) {
    core_str_t name = core_str_from_cstr(factname_kit_names[choice % FACTNAME_KIT_NAMES].text);
    char text[FACTNAME_TEXT_BYTES];
    memcpy(text, name.ptr, name.len);
    for (size_t place = 0; place + 1u < input.len; place += 2u) {
        text[(uint8_t)input.ptr[place] % name.len] = input.ptr[place + 1u];
    }
    factname_fuzz_text((core_str_t){text, name.len});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {"", 0};
    if (size > 1u) input = (core_str_t){(const char *)data + 1, size - 1u};
    if (size == 0u || data[0] % FUZZ_WAYS == 0u) {
        factname_fuzz_text(input);
    } else if (data[0] % FUZZ_WAYS == 1u) {
        factname_fuzz_struct(input);
    } else {
        factname_fuzz_changed(data[0] / FUZZ_WAYS, input);
    }
    return 0;
}
