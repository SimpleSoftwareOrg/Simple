#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/measure/parts/tests/measureparts_kit.h"

enum { FUZZ_TEXT_BYTES = 65536, FUZZ_OUT_BYTES = 3145728 };

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char fuzz_arena_bytes[MEASUREPARTS_ARENA_BYTES];
static char fuzz_text[FUZZ_TEXT_BYTES];
static char fuzz_first[FUZZ_OUT_BYTES];
static char fuzz_second[FUZZ_OUT_BYTES];
static char fuzz_diff[FUZZ_OUT_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool write_buf(void *context, const char *text, size_t length) {
    core_buf_t *buf = context;
    core_buf_put(buf, text, length);
    return !core_buf_overflow(buf);
}

static core_str_t write_to(const measureparts_list *list, char *storage, size_t capacity) {
    core_buf_t buf;
    measureparts_out out = {&buf, write_buf};
    measureparts_kit_require(core_buf_init(&buf, storage, capacity));
    measureparts_kit_require(measureparts_write(list, &out));
    return core_buf_str(&buf);
}

static void check_bounds(const measureparts_list *list) {
    measureparts_kit_require(list->screen_count <= MEASUREPARTS_SCREENS);
    measureparts_kit_require(list->row_count <= MEASUREPARTS_ELEMENTS);
}

static core_str_t make_pieces(const uint8_t *data, size_t size) {
    static const char *const pieces[16] = {
        "names 1\n",
        "counts\t59ffbb85\tnote\t919a0c3d\tTextField\tyes\tsystems/demo_tally\n",
        "counts\t59ffbb85\tplus\tc4adc675\tButton\tyes\tsystems/demo_tally\n",
        "counts\t59ffbb85\ttotal\t04d092fd\tText\tyes\tsystems/demo_tally\n",
        "door",
        "21f5b729",
        "plus",
        "c4adc675",
        "Text",
        "Button",
        "yes",
        "no",
        "apps/one",
        "\t",
        "\n",
        "7",
    };
    core_buf_t buf;
    measureparts_kit_require(core_buf_init(&buf, fuzz_text, sizeof fuzz_text));
    for (size_t index = 0; index < size; index++) {
        core_buf_put_str(&buf, core_str_from_cstr(pieces[data[index] & 15u]));
        if (core_buf_overflow(&buf)) return core_buf_str(&buf);
    }
    return core_buf_str(&buf);
}

static void check_roundtrip(const measureparts_list *first) {
    measureparts_list *second = measureparts_kit_list(1);
    core_str_t first_text = write_to(first, fuzz_first, sizeof fuzz_first);
    core_str_t second_text;
    core_buf_t diff;
    measureparts_out out = {&diff, write_buf};
    measureparts_kit_require(measureparts_read_list(second, first_text).fault == MEASUREPARTS_GOOD);
    second_text = write_to(second, fuzz_second, sizeof fuzz_second);
    measureparts_kit_require(core_str_eq(first_text, second_text));
    measureparts_kit_require(core_buf_init(&diff, fuzz_diff, sizeof fuzz_diff));
    measureparts_kit_require(measureparts_write_changes(first, second, &out));
    measureparts_kit_require(core_buf_len(&diff) == 0);
}

static void check_screens(core_str_t text) {
    measureparts_list *first = measureparts_kit_list(0);
    core_arena_t arena;
    measureparts_answer answer;
    core_buf_t diff;
    measureparts_out out = {&diff, write_buf};
    measureparts_kit_require(core_arena_init(&arena, fuzz_arena_bytes, sizeof fuzz_arena_bytes));
    answer = measureparts_read_screens(first, &arena, core_str_from_cstr("apps/one"), text);
    check_bounds(first);
    if (answer.fault != MEASUREPARTS_GOOD) return;
    if (first->refusal_count == 0) {
        check_roundtrip(first);
        return;
    }
    measureparts_kit_require(core_buf_init(&diff, fuzz_diff, sizeof fuzz_diff));
    measureparts_kit_require(!measureparts_write(first, &out));
}

static void check_list(core_str_t text) {
    measureparts_list *list = measureparts_kit_list(0);
    measureparts_answer answer = measureparts_read_list(list, text);
    core_str_t written;
    check_bounds(list);
    if (answer.fault != MEASUREPARTS_GOOD) return;
    written = write_to(list, fuzz_first, sizeof fuzz_first);
    measureparts_kit_require(core_str_eq(written, text));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {(const char *)data, size};
    check_screens(input);
    check_list(input);
    check_list(make_pieces(data, size));
    return 0;
}
