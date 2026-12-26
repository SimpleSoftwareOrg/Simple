#include "lib/mod/landing/catalog/tests/landing_kit.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/nameno/nameno.h"
#include "lib/mod/landing/catalog/landing_checks.h"
#include "lib/mod/landing/catalog/tests/landing_kit_text.h"
#include "lib/rt/evcat/evcat.h"

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static const ev_entry *entry_of(const landing_kit_record *record) {
    return landing_library.entries[record->entry];
}

uint32_t landing_kit_width(ev_scalar scalar) {
    if (scalar == EV_U8) return 1;
    if (scalar == EV_U16) return 2;
    return scalar == EV_U32 ? 4 : 8;
}

void landing_kit_put(unsigned char *place, uint32_t width, uint64_t value) {
    memcpy(place, &value, width);
}

static bool is_id(core_str_t name) {
    static const char *const names[] = {"commit", "tree", "on_commit", "ahead", "from_commit", "to_commit", "from_tree", "to_tree"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (core_str_eq(name, word(names[index]))) return true;
    }
    return false;
}

static bool put_value(const ev_field *field, unsigned char *place, core_str_t value) {
    uint64_t number = 0;
    if (field->count == LANDING_DIGEST_BYTES) return is_id(word(field->name)) ? landing_kit_id(value, place) : landing_kit_digest(value, place);
    if (!core_parse_u64(value, &number) && (field->scalar != EV_U64 || !nameno_of(value, &number))) return false;
    uint32_t width = landing_kit_width(field->scalar);
    if (width < sizeof number && number >> 8 * width != 0) return false;
    landing_kit_put(place, width, number);
    return true;
}

static const ev_field *field_named(const landing_kit_record *record, core_str_t name) {
    const ev_entry *entry = entry_of(record);
    for (size_t index = 0; index < entry->field_count; index++) {
        if (core_str_eq(name, word(entry->fields[index].name))) return &entry->fields[index];
    }
    return NULL;
}

static bool put_field(landing_kit_record *record, core_str_t name, core_str_t value) {
    const ev_field *field = field_named(record, name);
    return field != NULL && put_value(field, record->bytes + field->offset, value);
}

static void put_usual(landing_kit_record *record) {
    static const char *const names[] = {"project", "id_bytes", "tree_kind"};
    static const char *const values[] = {"1", "20", "1"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) put_field(record, word(names[index]), word(values[index]));
}

static bool put_text(landing_kit_record *record, const ev_field *part, core_str_t value) {
    bool list = core_str_eq(word(part->name), word("folders_bytes")) || core_str_eq(word(part->name), word("paths_bytes"));
    uint32_t start = record->length;
    if (value.len >= LANDING_KIT_BYTES - start) return false;
    memcpy(record->bytes + start, value.ptr, value.len);
    record->length += value.len & UINT16_MAX;
    if (list) record->length++;
    for (uint32_t index = start; list && index < record->length; index++) {
        if (record->bytes[index] == ',') record->bytes[index] = 0;
    }
    landing_kit_put(record->bytes + part->offset, sizeof(uint16_t), record->length - start);
    return true;
}

static bool has_name(const ev_field *part, core_str_t name) {
    core_str_t full = word(part->name);
    size_t end = sizeof "_bytes" - 1;
    return part->role == EV_TAIL_PART && core_str_eq(name, (core_str_t){full.ptr, full.len - end});
}

static bool put_named_text(landing_kit_record *record, core_str_t name, core_str_t value) {
    const ev_entry *entry = entry_of(record);
    for (size_t index = 0; index < entry->field_count; index++) {
        if (has_name(&entry->fields[index], name)) return put_text(record, &entry->fields[index], value);
    }
    return false;
}

static bool put_token(landing_kit_record *record, core_str_t token) {
    core_str_t name;
    core_str_t value;
    size_t equal = core_str_find(token, word("="));
    size_t colon = core_str_find(token, word(":"));
    if (equal < colon) return core_str_split_once(token, word("="), &name, &value) && put_field(record, name, value);
    return core_str_split_once(token, word(":"), &name, &value) && put_named_text(record, name, value);
}

static bool put_question(landing_kit_record *record, core_str_t fields) {
    static char room[LANDING_QUESTION_BYTES_MOST];
    core_buf_t text;
    if (entry_of(record) != &landing_asked_entry || core_str_find(fields, word(" form=1")) == CORE_NPOS) return true;
    if (!core_buf_init(&text, room, sizeof room) || !landing_kit_question(fields, &text)) return false;
    return put_named_text(record, word("question"), core_buf_str(&text));
}

static bool put_row(const landing_kit_record *record, unsigned char *place, core_str_t row) {
    const ev_entry *entry = entry_of(record);
    core_str_t rest = core_str_trim(row);
    for (size_t index = 0; index < entry->tail_field_count && rest.len > 0; index++) {
        const ev_field *field = &entry->tail_fields[index];
        bool in_key = index + 1 < entry->tail_field_count && core_str_starts_with(word(entry->tail_fields[index + 1].name), word("item."));
        core_str_t value;
        core_str_split_once(rest, word(in_key ? "." : "/"), &value, &rest);
        if (!put_value(field, place + field->offset, value)) return false;
    }
    return rest.len == 0;
}

static bool put_rows(landing_kit_record *record, core_str_t rows) {
    uint32_t each = entry_of(record)->tail_record_bytes;
    core_str_t rest = rows;
    while (rest.len > 0) {
        core_str_t row;
        core_str_split_once(rest, word(","), &row, &rest);
        if (each == 0 || record->length + each > LANDING_KIT_BYTES || !put_row(record, record->bytes + record->length, row)) return false;
        record->length += each;
    }
    return true;
}

static bool find_entry(core_str_t name, uint32_t *entry) {
    for (*entry = 0; *entry < LANDING_KIT_ENTRIES; ++*entry) {
        core_str_t full = word(landing_library.entries[*entry]->name);
        size_t prefix = sizeof "landing." - 1;
        if (core_str_eq(name, (core_str_t){full.ptr + prefix, full.len - prefix})) return true;
    }
    return false;
}

bool landing_kit_read(core_str_t line, landing_kit_record *record) {
    core_str_t fields;
    core_str_t rows;
    core_str_t token;
    core_str_split_once(line, word(" |"), &fields, &rows);
    memset(record, 0, sizeof *record);
    core_str_split_once(fields, word(" "), &token, &fields);
    if (!core_parse_u64(token, &record->number)) return false;
    core_str_split_once(fields, word(" "), &token, &fields);
    if (!find_entry(token, &record->entry)) return false;
    record->length = entry_of(record)->fixed_bytes;
    put_usual(record);
    if (!put_question(record, line)) return false;
    while (fields.len > 0) {
        core_str_split_once(fields, word(" "), &token, &fields);
        if (!put_token(record, token)) return false;
    }
    return put_rows(record, rows);
}

bool landing_kit_valid(uint32_t entry, ev_bytes payload) {
    const ev_entry *row = landing_library.entries[entry];
    return evcat_layout(row, payload.bytes, payload.len) == EVCAT_VALID && evcat_values(row, payload.bytes, payload.len) == EVCAT_VALID;
}

bool landing_kit_sound(uint32_t entry, ev_bytes payload) {
    return landing_sound(landing_library.entries[entry], payload);
}

bool landing_kit_crosses(const ev_entry *entry) {
    static const ev_entry *const over[] = {
        &landing_offered_entry, &landing_joined_entry, &landing_left_entry,  &landing_held_entry,  &landing_opened_entry,
        &landing_told_entry,    &landing_landed_entry, &landing_good_entry,  &landing_door_entry,  &landing_asked_entry,
        &landing_dropped_entry, &landing_put_first_entry, &landing_check_named_entry, &landing_said_entry, &landing_task_wanted_entry};
    for (size_t index = 0; index < sizeof over / sizeof over[0]; index++) {
        if (over[index] == entry) return true;
    }
    return false;
}
