#include <stdlib.h>
#include <string.h>

#include "lib/view/pressfields/pressfields.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char fuzz_schema[] =
    "{\"type\":\"object\",\"properties\":{\"d\":{\"type\":\"string\"},\"m\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000},"
    "\"n\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":500},\"c\":{\"type\":\"string\",\"enum\":[\"cash\",\"bank\"]},"
    "\"w\":{\"type\":\"string\",\"maxLength\":60},\"y\":{\"type\":\"boolean\"},\"s\":{\"type\":\"boolean\"},\"t\":{\"type\":\"string\"}}}";

static const pressfields_hint fuzz_hints[] = {{.argument = "d", .kind = PRESSFIELDS_DAY},
                                              {.argument = "m", .kind = PRESSFIELDS_MONEY},
                                              {.argument = "s", .filled = PRESSFIELDS_SERVER},
                                              {.argument = "t", .kind = PRESSFIELDS_CLOCK}};

static unsigned char fuzz_arena[PRESSFIELDS_ARENA_BYTES * 4];
static char fuzz_text[4096];
static char fuzz_arguments[2048];
static pressfields fuzz_fields;
static pressfields_faults fuzz_faults;

static void fuzz_check(core_arena_t *arena, core_str_t arguments) {
    const json_value_t *back = NULL;
    if (json_parse(arena, arguments, NULL, (json_output_t){&back, NULL}) != JSON_OK || json_type(back) != JSON_OBJECT) abort();
    if (json_obj_get(back, core_str_from_cstr("s")) != NULL) abort();
    for (size_t index = 0; index < json_len(back); index++) {
        if (pressfields_named(&fuzz_fields, json_key_at(back, index)) == NULL) abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const pressfields_action action = {.schema = fuzz_schema, .hints = fuzz_hints, .hint_count = sizeof fuzz_hints / sizeof fuzz_hints[0]};
    core_arena_t arena;
    core_buf_t arguments;
    const json_value_t *root = NULL;
    if (size == 0 || size > sizeof fuzz_text) return 0;
    memcpy(fuzz_text, data, size);
    if (!core_arena_init(&arena, fuzz_arena, sizeof fuzz_arena) || !pressfields_describe(&fuzz_fields, &action, &arena)) abort();
    if (json_parse(&arena, (core_str_t){.ptr = fuzz_text, .len = size}, NULL, (json_output_t){&root, NULL}) != JSON_OK) return 0;
    core_buf_start(&arguments, fuzz_arguments, sizeof fuzz_arguments);
    pressfields_rc found = pressfields_read(&fuzz_fields, &(pressfields_given){.fields = root}, &arguments, &fuzz_faults);
    if (found == PRESSFIELDS_READ) fuzz_check(&arena, core_buf_str(&arguments));
    if ((found == PRESSFIELDS_FAULTS) != (fuzz_faults.count > 0)) abort();
    return 0;
}
