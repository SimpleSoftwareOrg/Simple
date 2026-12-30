#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

typedef struct list_spec {
    const char *name;
    const char *wrong;
    const char *item;
    const char *total;
    uint32_t most;
    uint32_t item_max;
    uint32_t total_max;
    char separator;
    uint8_t reserved[3];
} list_spec;

static const list_spec steps_spec = {
    .name = "steps", .wrong = "steps must be a list of at most 64 strings",
    .item = "each step must be 1 to 1,000 bytes of UTF-8 text without control characters",
    .total = "the steps together must be at most 16,000 bytes", .most = KNOWHOW_ASK_STEPS_MOST, .item_max = KNOWHOW_ASK_STEP_MAX,
    .total_max = KNOWHOW_STEPS_MAX, .separator = '\n'};
static const list_spec tags_spec = {
    .name = "tags", .wrong = "tags must be a list of at most 16 strings",
    .item = "each tag must be 1 to 64 bytes of UTF-8 text without commas or control characters",
    .total = "the tags together must be at most 512 bytes", .most = KNOWHOW_ASK_TAGS_MOST, .item_max = KNOWHOW_ASK_TAG_MAX,
    .total_max = KNOWHOW_TAGS_MAX, .separator = ','};

static const args_field title_field = {.name = "title", .missing = "title is required", .wrong = "title must be a string"};
static const args_field body_field = {.name = "body", .wrong = "body must be a string"};
static const args_field category_field = {.name = "category", .wrong = "category must be a number from 0 to 255",
                                          .bad = "category must be a number from 0 to 255", .low = 0, .high = KNOWHOW_CATEGORY_MAX};
static const args_field access_field = {.name = "access", .wrong = "access must be staff or owners"};

static bool item_holds(const list_spec *spec, core_str_t item) {
    if (item.len == 0u || item.len > spec->item_max || !knowhow_columns_text_holds(item, false)) return false;
    return spec->separator != ',' || memchr(item.ptr, ',', item.len) == NULL;
}

static bool append_item(args_reader *reader, const list_spec *spec, core_str_t item, core_buf_t *joined) {
    if (!item_holds(spec, item)) {
        args_fail(reader, spec->item);
        return false;
    }
    if (joined->len + (joined->len > 0u ? 1u : 0u) + item.len > spec->total_max) {
        args_fail(reader, spec->total);
        return false;
    }
    if (joined->len > 0u) core_buf_put_str(joined, (core_str_t){&spec->separator, 1});
    core_buf_put_str(joined, item);
    return true;
}

static bool read_list(args_reader *reader, const list_spec *spec, char *buffer, core_str_t *value) {
    const json_value_t *member = args_value(reader, spec->name);
    core_buf_t joined;
    core_str_t item;
    if (member == NULL || args_failing(reader)) return false;
    core_buf_start(&joined, buffer, spec->total_max + KNOWHOW_ASK_ROOM);
    if (json_type(member) != JSON_ARRAY || json_len(member) > spec->most) {
        args_fail(reader, spec->wrong);
        return false;
    }
    for (size_t index = 0; index < json_len(member); index++) {
        if (!json_get_str(json_at(member, index), &item)) {
            args_fail(reader, spec->item);
            return false;
        }
        if (!append_item(reader, spec, item, &joined)) return false;
    }
    *value = core_buf_str(&joined);
    return true;
}

static bool read_title(args_reader *reader, bool creating, core_str_t *value) {
    args_field field = title_field;
    if (!creating) field.missing = NULL;
    if (args_string(reader, &field, value) != ARGS_GIVEN) return false;
    if (value->len >= KNOWHOW_TITLE_MIN && value->len <= KNOWHOW_TITLE_MAX && knowhow_columns_text_holds(*value, false)) return true;
    args_fail(reader, "title must be 1 to 160 bytes of UTF-8 text without control characters");
    return false;
}

static bool read_body(args_reader *reader, core_str_t *value) {
    if (args_string(reader, &body_field, value) != ARGS_GIVEN) return false;
    if (value->len <= KNOWHOW_TEXT_MAX && knowhow_columns_text_holds(*value, true)) return true;
    args_fail(reader, "body must be at most 60,000 bytes of UTF-8 text; new line and tab are its only control characters");
    return false;
}

static bool read_access(args_reader *reader, uint8_t *access) {
    core_str_t text = {NULL, 0};
    if (args_string(reader, &access_field, &text) != ARGS_GIVEN) return false;
    if (core_str_eq(text, core_str_from_cstr("staff"))) {
        *access = KNOWHOW_ACCESS_STAFF;
    } else if (core_str_eq(text, core_str_from_cstr("owners"))) {
        *access = KNOWHOW_ACCESS_OWNERS;
    } else {
        args_fail(reader, access_field.wrong);
        return false;
    }
    return true;
}

static bool read_category(args_reader *reader, uint16_t *category) {
    uint64_t read = 0;
    if (args_u64(reader, &category_field, &read) != ARGS_GIVEN) return false;
    if (!core_narrow_u16(read, category)) {
        args_fail(reader, category_field.wrong);
        return false;
    }
    return true;
}

static uint32_t total_of(const knowhow_ask_draft *draft) {
    uint64_t total = 0;
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) total += draft->parts[part].len;
    if (total > UINT32_MAX) return UINT32_MAX;
    return core_at_most_u32(total, UINT32_MAX);
}

static void set_sizes(knowhow_ask_draft *draft) {
    draft->event.title_bytes = core_at_most_u16(draft->parts[KNOWHOW_PART_TITLE].len, KNOWHOW_TITLE_MAX);
    draft->event.body_bytes = core_at_most_u16(draft->parts[KNOWHOW_PART_BODY].len, KNOWHOW_TEXT_MAX);
    draft->event.steps_bytes = core_at_most_u16(draft->parts[KNOWHOW_PART_STEPS].len, KNOWHOW_STEPS_MAX);
    draft->event.tags_bytes = core_at_most_u16(draft->parts[KNOWHOW_PART_TAGS].len, KNOWHOW_TAGS_MAX);
}

void knowhow_ask_read_draft(const knowhow_ask_run *run, knowhow_ask_draft *draft, bool creating) {
    uint32_t given = 0;
    given += read_title(run->reader, creating, &draft->parts[KNOWHOW_PART_TITLE]) ? 1u : 0u;
    given += read_body(run->reader, &draft->parts[KNOWHOW_PART_BODY]) ? 1u : 0u;
    given += read_list(run->reader, &steps_spec, run->scratch->steps, &draft->parts[KNOWHOW_PART_STEPS]) ? 1u : 0u;
    given += read_list(run->reader, &tags_spec, run->scratch->tags, &draft->parts[KNOWHOW_PART_TAGS]) ? 1u : 0u;
    given += read_category(run->reader, &draft->event.category) ? 1u : 0u;
    given += read_access(run->reader, &draft->event.access) ? 1u : 0u;
    if (total_of(draft) > KNOWHOW_TEXT_MAX) {
        knowhow_ask_fail_number(run->reader, "the title, body, steps and tags together are ", total_of(draft),
                                " bytes; at most 60,000");
    }
    if (!creating && given == 0u) args_fail(run->reader, "nothing to change: give title, body, steps, tags, category or access");
    set_sizes(draft);
}
