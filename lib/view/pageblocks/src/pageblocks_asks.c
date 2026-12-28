#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/pageblocks/src/pageblocks_internal.h"

enum { ASKS_DAY_BYTES = 16 };
enum { LIST_NAME_BYTES = 48 };

static bool setting_find(const pageblocks_value *values, uint32_t count, core_str_t name, core_str_t *value) {
    for (uint32_t index = 0; index < count; index++) {
        if (!core_str_eq(values[index].name, name)) continue;
        *value = values[index].value;
        return true;
    }
    return false;
}

bool pageblocks_value_of(const pageblocks *look, uint32_t block, const char *parameter, core_str_t *value) {
    const pageblocks_block *own = &look->plan.blocks[block];
    core_str_t name = core_str_from_cstr(parameter);
    const screenblock_setting *setting = pageblocks_setting_named(own->bound->part, name);
    if (setting == NULL) return setting_find(look->plan.values, look->plan.value_count, name, value);
    bool found = setting_find(own->values, own->value_count, name, value) || setting_find(look->plan.values, look->plan.value_count, name, value);
    if (!found || !pageblocks_setting_takes(setting, *value)) *value = core_str_from_cstr(setting->first);
    return true;
}

static const face_source *asks_source(const pageblocks *look, uint32_t index) {
    return &pageblocks_bound_of(look, index / SCREENBLOCK_SOURCES)->part->drawn->sources[index % SCREENBLOCK_SOURCES];
}

static bool asks_number(core_str_t text, int32_t *number) {
    uint64_t size = 0;
    bool minus = text.len > 0 && text.ptr[0] == '-';
    core_str_t digits = minus ? (core_str_t){.ptr = text.ptr + 1, .len = text.len - 1} : text;
    if (!core_parse_u64(digits, &size) || size > INT32_MAX) return false;
    *number = size & INT32_MAX;
    if (minus) *number = -*number;
    return true;
}

static void asks_put(json_writer_t *writer, const face_look *look, const char *name, core_str_t value) {
    uint8_t kind = FACE_ARGUMENT_WORDS;
    int32_t number = 0;
    for (uint32_t index = 0; index < look->argument_count; index++) {
        if (core_str_eq(core_str_from_cstr(look->arguments[index].name), core_str_from_cstr(name))) kind = look->arguments[index].kind;
    }
    json_w_key(writer, core_str_from_cstr(name));
    if (kind == FACE_ARGUMENT_NUMBER && asks_number(value, &number)) {
        json_w_i64(writer, number);
    } else {
        json_w_string(writer, value);
    }
}

static bool asks_chosen(const face_argument *argument, core_str_t value) {
    for (uint32_t index = 0; index < argument->choice_count; index++) {
        if (core_str_eq(core_str_from_cstr(argument->choices[index]), value)) return true;
    }
    return false;
}

static bool asks_fits(const face_look *look, const char *name, core_str_t value) {
    int32_t number = 0;
    const face_argument *argument = look->arguments;
    while (!core_str_eq(core_str_from_cstr(argument->name), core_str_from_cstr(name))) argument++;
    if (value.len == 0) return !argument->required;
    if (value.len > SCREENDOC_ARGUMENT_BYTES) return false;
    if (argument->kind == FACE_ARGUMENT_NIGHT) return eutime_day_from_text(value, &number);
    if (argument->kind == FACE_ARGUMENT_MONTH) return eutime_month_from_text(value, &number);
    if (argument->kind == FACE_ARGUMENT_CHOICE) return asks_chosen(argument, value);
    if (argument->kind != FACE_ARGUMENT_NUMBER) return true;
    return asks_number(value, &number) && number >= argument->least && number <= argument->most;
}

static bool asks_given(const pageblocks *look, uint32_t index_of, json_writer_t *writer) {
    const face_look *read = asks_source(look, index_of)->look;
    const pageblocks_bound_source *bound = &pageblocks_bound_of(look, index_of / SCREENBLOCK_SOURCES)->sources[index_of % SCREENBLOCK_SOURCES];
    for (uint32_t index = 0; index < bound->given_count; index++) {
        const pageblocks_given *given = &bound->given[index];
        core_str_t text = {.ptr = bound->text + given->from, .len = given->bytes};
        if (given->parameter != NULL) {
            if (!pageblocks_value_of(look, index_of / SCREENBLOCK_SOURCES, given->parameter, &text)) return false;
            if (!asks_fits(read, given->name, text)) return false;
            if (text.len == 0) continue;
        }
        asks_put(writer, read, given->name, text);
    }
    return true;
}

bool pageblocks_ask_text(const pageblocks *look, uint32_t index, core_buf_t *out) {
    json_writer_t writer;
    const face_source *source = asks_source(look, index);
    const pageblocks_slot *slot = &look->slots[index];
    if (!json_w_init(&writer, out)) return false;
    json_w_begin_object(&writer);
    if (!asks_given(look, index, &writer)) return false;
    for (uint32_t place = 0; place < source->from_count; place++) {
        asks_put(&writer, source->look, source->from[place].argument, (core_str_t){.ptr = slot->handed[place], .len = slot->handed_bytes[place]});
    }
    json_w_end_object(&writer);
    return json_w_done(&writer);
}

static uint32_t asks_earlier(const pageblocks *look, uint32_t index, const char *name) {
    uint32_t first = index - index % SCREENBLOCK_SOURCES;
    uint32_t place = first;
    while (place < index && !core_str_eq(core_str_from_cstr(asks_source(look, place)->name), core_str_from_cstr(name))) place++;
    return place;
}

bool pageblocks_handed(const pageblocks *look, uint32_t index, uint8_t *state) {
    const face_source *source = asks_source(look, index);
    const pageblocks_slot *slot = &look->slots[index];
    *state = SCREENFRAME_ROWS;
    for (uint32_t place = 0; place < source->from_count; place++) {
        const pageblocks_slot *earlier = &look->slots[asks_earlier(look, index, source->from[place].source)];
        if (earlier->phase == PAGEBLOCKS_WAITING || earlier->phase == PAGEBLOCKS_ASKED) return false;
        uint8_t one = earlier->state;
        if (one == SCREENFRAME_ROWS && slot->handed_bytes[place] == 0) one = SCREENFRAME_NONE;
        if (one == SCREENFRAME_ROWS && slot->handed_bytes[place] == PAGEBLOCKS_HANDED_LONG) one = SCREENFRAME_FAILED;
        if (one != SCREENFRAME_ROWS && *state != SCREENFRAME_FAILED) *state = one;
    }
    return true;
}

static core_str_t asks_day(core_str_t digits, char text[ASKS_DAY_BYTES]) {
    int32_t day = 0;
    if (!asks_number(digits, &day)) return (core_str_t){0};
    return (core_str_t){.ptr = text, .len = eutime_day_to_text(day, text, ASKS_DAY_BYTES)};
}

static void asks_keep(pageblocks_slot *slot, uint32_t place, core_str_t value) {
    if (value.len > SCREENDOC_ARGUMENT_BYTES) {
        slot->handed_bytes[place] = PAGEBLOCKS_HANDED_LONG;
        return;
    }
    if (value.len > 0) memcpy(slot->handed[place], value.ptr, value.len);
    slot->handed_bytes[place] = value.len & UINT8_MAX;
}

static bool asks_row(const rows_data *data, uint64_t kept, rows_place *row) {
    for (uint32_t index = 0; index < ROWS_BOUND_ROWS && rows_data_next(data, row); index++) {
        if ((kept >> index & 1) == 1) return true;
    }
    return false;
}

void pageblocks_hand_on(pageblocks *look, uint32_t index, const rows_data *data, uint64_t kept) {
    rows_place row = {0};
    char digits[ROWS_DIGITS_BYTES];
    char day[ASKS_DAY_BYTES];
    uint32_t last = index - index % SCREENBLOCK_SOURCES + pageblocks_bound_of(look, index / SCREENBLOCK_SOURCES)->part->drawn->source_count;
    if (!asks_row(data, kept, &row)) return;
    for (uint32_t later = index + 1; later < last; later++) {
        const face_source *source = asks_source(look, later);
        for (uint32_t place = 0; place < source->from_count; place++) {
            core_str_t name = core_str_from_cstr(source->from[place].column);
            if (asks_earlier(look, later, source->from[place].source) != index) continue;
            const rows_field *column = rows_table_column(data->table, data->table->shape, name);
            core_str_t value = rows_data_text(data, row, name, digits);
            if (column != NULL && column->kind == ROWS_COLUMN_DAY && value.len > 0) value = asks_day(value, day);
            asks_keep(&look->slots[later], place, value);
        }
    }
}

static bool list_named(const pageblocks *look, uint32_t index, core_str_t name) {
    char place[LIST_NAME_BYTES];
    core_buf_t own;
    const pageblocks_bound *bound = pageblocks_bound_of(look, index / SCREENBLOCK_SOURCES);
    uint32_t list = index % SCREENBLOCK_SOURCES;
    bool first = true;
    if (bound == NULL || list >= pageblocks_shown(bound->part) || bound->part->words[list].many == NULL) return false;
    for (uint32_t earlier = 0; earlier < list; earlier++) first = first && bound->part->words[earlier].many == NULL;
    if (!core_buf_init(&own, place, sizeof place)) return false;
    core_str_t source = first ? (core_str_t){0} : core_str_from_cstr(bound->part->drawn->sources[list].name);
    blockpage_list_name(&own, look->plan.blocks[index / SCREENBLOCK_SOURCES].key, source, first);
    return !core_buf_overflow(&own) && core_str_eq(core_buf_str(&own), name);
}

core_str_t pageblocks_after(const pageblocks *look, uint32_t index) {
    const pageblocks_bound *bound = pageblocks_bound_of(look, index / SCREENBLOCK_SOURCES);
    return pageblocks_joined(bound) ? (core_str_t){0} : look->slots[index].after;
}

void pageblocks_after_plan(pageblocks *look) {
    core_str_t name = {0};
    core_str_t row = {0};
    for (uint32_t index = 0; index < look->address.named_count; index++) {
        const pageaddress_named *named = &look->address.named[index];
        if (named->name == PAGEADDRESS_AFTER) (void)core_str_split_once(named->value, core_str_from_cstr("."), &name, &row);
    }
    for (uint32_t index = 0; name.len > 0 && index < look->plan.block_count * SCREENBLOCK_SOURCES; index++) {
        if (list_named(look, index, name)) look->slots[index].after = row;
    }
}
