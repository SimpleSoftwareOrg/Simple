#include <stdlib.h>
#include <string.h>

#include "lib/view/pressfields/pressfields.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char fuzz_rows_schema[] =
    "{\"type\":\"object\",\"properties\":{\"rows\":{\"type\":\"array\",\"maxItems\":64,\"items\":{\"type\":\"object\","
    "\"properties\":{\"id\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":64},"
    "\"note\":{\"type\":\"string\",\"maxLength\":24},"
    "\"amount\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000},"
    "\"kind\":{\"type\":\"string\",\"enum\":[\"cash\",\"card\"]},"
    "\"paid\":{\"type\":\"boolean\"},"
    "\"count\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":500}},"
    "\"required\":[\"id\"],\"additionalProperties\":false}}},\"required\":[\"rows\"]}";

static const pressfields_hint fuzz_rows_hints[] = {
    {.argument = "rows", .kind = PRESSFIELDS_ROWS},
    {.argument = "rows", .cell = "amount", .kind = PRESSFIELDS_MONEY},
};

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char fuzz_arena[PRESSFIELDS_ARENA_BYTES * 8];
static char fuzz_text[8192];
static char fuzz_arguments[16384];
static pressfields fuzz_fields;
static pressfields_faults fuzz_faults;

static void fuzz_check_row(const pressfields_field *field, const json_value_t *row) {
    if (json_type(row) != JSON_OBJECT) abort();
    if (json_obj_get(row, core_str_from_cstr("id")) == NULL) abort();
    for (size_t index = 0; index < json_len(row); index++) {
        if (pressfields_cell_named(field, json_key_at(row, index)) == NULL) abort();
    }
}

static void fuzz_check(core_arena_t *arena, core_str_t arguments) {
    const json_value_t *back = NULL;
    const pressfields_field *field = pressfields_named(&fuzz_fields, core_str_from_cstr("rows"));
    if (field == NULL || json_parse(arena, arguments, NULL, (json_output_t){&back, NULL}) != JSON_OK) abort();
    if (json_type(back) != JSON_OBJECT) abort();
    const json_value_t *rows = json_obj_get(back, core_str_from_cstr("rows"));
    if (json_type(rows) != JSON_ARRAY || json_len(rows) > PRESSFIELDS_ROWS_MAX) abort();
    for (size_t index = 0; index < json_len(rows); index++) fuzz_check_row(field, json_at(rows, index));
}

static void fuzz_run_one(core_arena_t *arena, const json_value_t *root, const json_value_t *sent) {
    core_buf_t arguments;
    core_buf_start(&arguments, fuzz_arguments, sizeof fuzz_arguments);
    pressfields_rc found = pressfields_read(&fuzz_fields, &(pressfields_given){.fields = root, .sent = sent}, &arguments, &fuzz_faults);
    if (found == PRESSFIELDS_READ) fuzz_check(arena, core_buf_str(&arguments));
    if (found == PRESSFIELDS_STRANGE && core_buf_len(&arguments) != 0) abort();
    if ((found == PRESSFIELDS_FAULTS) != (fuzz_faults.count > 0)) abort();
    for (uint32_t index = 0; index < fuzz_faults.count && index < PRESSFIELDS_FAULTS_MAX; index++) {
        if (fuzz_faults.rows[index].has_row && fuzz_faults.rows[index].row >= PRESSFIELDS_ROWS_MAX) abort();
        if (fuzz_faults.rows[index].said.text[0] == '\0') abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const pressfields_action action = {.schema = fuzz_rows_schema, .hints = fuzz_rows_hints, .hint_count = 2};
    core_arena_t arena;
    const json_value_t *root = NULL;
    const json_value_t *sent = NULL;
    if (size == 0 || size > sizeof fuzz_text) return 0;
    memcpy(fuzz_text, data, size);
    if (!core_arena_init(&arena, fuzz_arena, sizeof fuzz_arena) || !pressfields_describe(&fuzz_fields, &action, &arena)) abort();
    if (json_parse(&arena, (core_str_t){.ptr = fuzz_text, .len = size}, NULL, (json_output_t){&root, NULL}) != JSON_OK) return 0;
    fuzz_run_one(&arena, root, NULL);
    if (size > 2 && data[0] % 2 == 0) {
        size_t split = size / 2;
        if (json_parse(&arena, (core_str_t){.ptr = fuzz_text, .len = split}, NULL, (json_output_t){&root, NULL}) == JSON_OK &&
            json_parse(&arena, (core_str_t){.ptr = fuzz_text + split, .len = size - split}, NULL, (json_output_t){&sent, NULL}) == JSON_OK) {
            fuzz_run_one(&arena, root, sent);
        }
    }
    return 0;
}
