#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/mod/worktree/catalog/worktree_read.h"
#include "lib/mod/worktree/catalog/worktree_stories.h"
#include "lib/rt/evcat/evcat.h"

enum { ROOM = 62000, NAME_ROOM = 64, RECORDS = 298, ENTRIES = 17, HEX = 2 * EV_MAX_FIXED_BYTES + 1, DECIMAL = 10 };

typedef struct story_record {
    const ev_entry *entry;
    core_str_t texts;
    uint64_t number;
    uint32_t bytes;
    bool good;
} story_record;

static unsigned char payload[ROOM];
static char hex[HEX];

static core_str_t cut_at(core_str_t *rest, const char *mark) {
    core_str_t wanted = core_str_from_cstr(mark);
    size_t place = core_str_find(*rest, wanted);
    core_str_t part = *rest;
    if (place == CORE_NPOS) {
        *rest = (core_str_t){0};
        return part;
    }
    part.len = place;
    rest->ptr += place + wanted.len;
    rest->len -= place + wanted.len;
    return part;
}

static bool number_of(core_str_t text, uint64_t *number) {
    *number = 0;
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] < '0' || text.ptr[index] > '9') return false;
        *number = *number * DECIMAL + (uint64_t)(text.ptr[index] - '0');
    }
    return text.len > 0;
}

static const ev_entry *entry_named(core_str_t name) {
    for (uint16_t index = 0; index < worktree_library.entry_count; index++) {
        const ev_entry *entry = worktree_library.entries[index];
        if (core_str_eq(core_str_from_cstr(entry->name + sizeof "worktree." - 1), name)) return entry;
    }
    return NULL;
}

static const ev_field *field_named(const ev_entry *entry, core_str_t name) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (core_str_eq(core_str_from_cstr(entry->fields[index].name), name)) return &entry->fields[index];
    }
    return NULL;
}

static uint32_t width_of(ev_scalar scalar) {
    switch (scalar) {
    case EV_U8: return sizeof(uint8_t);
    case EV_U16: return sizeof(uint16_t);
    case EV_U32:
    case EV_I32: return sizeof(uint32_t);
    default: return sizeof(uint64_t);
    }
}

static bool put_bytes(const ev_field *field, core_str_t value) {
    bool good = field->scalar == EV_U8;
    for (uint32_t index = 0; index < field->count; index++) {
        uint64_t number = 0;
        good = number_of(cut_at(&value, "/"), &number) && number <= UINT8_MAX && good;
        payload[field->offset + index] = (unsigned char)(number & UINT8_MAX);
    }
    return good && value.len == 0;
}

static bool put_value(const ev_field *field, core_str_t value) {
    uint64_t number = 0;
    if (field->count == WORKTREE_DIGEST_BYTES) {
        bool named = core_str_starts_with(value, core_str_from_cstr("d:")) && value.len - 2 <= WORKTREE_ID_BYTES_SHORT;
        if (named) memcpy(payload + field->offset, value.ptr + 2, value.len - 2);
        return named;
    }
    if (field->count > 1) return put_bytes(field, value);
    if (!number_of(value, &number)) return false;
    memcpy(payload + field->offset, &number, width_of(field->scalar));
    return width_of(field->scalar) == sizeof number || number >> 8u * width_of(field->scalar) == 0;
}

static bool put_fields(const ev_entry *entry, core_str_t fields) {
    while (fields.len > 0) {
        core_str_t value = cut_at(&fields, " ");
        core_str_t name = cut_at(&value, "=");
        const ev_field *field = field_named(entry, name);
        if (name.len > 0 && (field == NULL || !put_value(field, value))) return false;
    }
    return true;
}

static uint32_t put_text(uint32_t place, core_str_t text, bool paths) {
    uint64_t length = 0;
    core_str_t inner = text;
    if (core_str_starts_with(text, core_str_from_cstr("<"))) {
        cut_at(&inner, "<");
        if (!number_of(cut_at(&inner, ">"), &length) || length > sizeof payload - place) return place;
        memset(payload + place, 'x', length);
        return place + (uint32_t)length;
    }
    memcpy(payload + place, text.ptr, text.len);
    if (!paths) return place + (uint32_t)text.len;
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] == ',') payload[place + index] = '\0';
    }
    payload[place + text.len] = '\0';
    return place + (uint32_t)text.len + 1;
}

static bool is_list(const char *name) {
    static const char *const lists[] = {"folders_bytes", "limit_bytes", "paths_bytes"};
    for (size_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        if (strcmp(name, lists[index]) == 0) return true;
    }
    return false;
}

static uint32_t put_texts(const ev_entry *entry, core_str_t texts) {
    uint32_t end = entry->fixed_bytes;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        uint16_t bytes = 0;
        if (entry->fields[index].role != EV_TAIL_PART) continue;
        memcpy(&bytes, payload + entry->fields[index].offset, sizeof bytes);
        if (bytes != 0) end = put_text(end, cut_at(&texts, " ; "), is_list(entry->fields[index].name));
    }
    return texts.len == 0 ? end : 0;
}

static bool next_record(core_str_t *stories, story_record *record) {
    *record = (story_record){0};
    while (stories->len > 0 && record->entry == NULL) {
        core_str_t line = cut_at(stories, "\n");
        core_str_t fields = cut_at(&line, " | ");
        if (!number_of(cut_at(&fields, " "), &record->number)) continue;
        memset(payload, 0, sizeof payload);
        record->entry = entry_named(cut_at(&fields, " "));
        if (record->entry == NULL) return true;
        record->good = put_fields(record->entry, fields);
        record->bytes = put_texts(record->entry, line);
    }
    return record->entry != NULL;
}

static core_str_t open_stories(void) {
    return (core_str_t){(const char *)worktree_stories, worktree_stories_len};
}

static void t_every_record_of_the_stories_passes_layout_values_and_rules(ctest_t *test) {
    core_str_t stories = open_stories();
    story_record record;
    uint64_t before = 0;
    uint32_t records = 0;
    char name[NAME_ROOM];
    while (next_record(&stories, &record)) {
        bool good = record.good && record.number > before && evcat_layout(record.entry, payload, record.bytes) == EVCAT_VALID &&
                    evcat_values(record.entry, payload, record.bytes) == EVCAT_VALID;
        good = good && worktree_record_holds(record.entry, payload, record.bytes);
        CHECK(test, snprintf(name, sizeof name, "record %llu", (unsigned long long)record.number) > 0);
        CHECK_EQ_STR(test, good ? "" : name, "");
        before = record.number;
        records++;
    }
    CHECK_EQ_U64(test, records, RECORDS);
}

static void t_every_entry_stands_in_a_story(ctest_t *test) {
    CHECK_EQ_U64(test, worktree_library.entry_count, ENTRIES);
    for (uint16_t index = 0; index < worktree_library.entry_count; index++) {
        core_str_t stories = open_stories();
        story_record record;
        bool found = false;
        while (!found && next_record(&stories, &record)) {
            found = record.entry == worktree_library.entries[index];
        }
        CHECK_EQ_STR(test, found ? "" : worktree_library.entries[index]->name, "");
    }
}

static const char *bytes_of(ctest_t *test, uint64_t number) {
    core_str_t stories = open_stories();
    story_record record = {0};
    while (record.number != number && next_record(&stories, &record)) {
        hex[0] = '\0';
    }
    CHECK(test, record.entry != NULL && record.number == number);
    if (record.entry == NULL) return "";
    for (uint32_t index = 0; index < record.entry->fixed_bytes; index++) {
        CHECK_EQ_I64(test, snprintf(hex + 2 * index, 3, "%02x", payload[index]), 2);
    }
    return hex;
}

static void t_four_records_keep_their_bytes(ctest_t *test) {
    CHECK_EQ_STR(test, bytes_of(test, 140),
                 "0604000000000000" "6336000000000000000000000000000000000000000000000000000000000000"
                 "7436000000000000000000000000000000000000000000000000000000000000"
                 "5632000000000000000000000000000000000000000000000000000000000000" "01000000" "04000000" "14" "01" "00"
                 "0000000000");
    CHECK_EQ_STR(test, bytes_of(test, 101),
                 "5a00000000000000" "591b000000000000" "0000000000000000" "6712000000000000" "01000000" "01000000"
                 "0500000001000000" "01000000" "03000000" "0900" "0700" "01" "01" "01" "01" "02" "00" "00" "00" "01000000");
    CHECK_EQ_STR(test, bytes_of(test, 112),
                 "6500000000000000" "0100000000000000" "6e00000000000000" "28000000" "0a000000" "0c000000" "2e010000"
                 "4830000000000000000000000000000000000000000000000000000000000000"
                 "4831000000000000000000000000000000000000000000000000000000000000"
                 "0000000000000000000000000000000000000000000000000000000000000000"
                 "5431000000000000000000000000000000000000000000000000000000000000" "0c00" "0c00" "0200" "01" "01" "01" "01"
                 "00" "00" "00" "000000");
    CHECK_EQ_STR(test, bytes_of(test, 1005),
                 "c003000000000000" "ca03000000000000" "e803000000000000" "0200000000000000" "eb03000000000000"
                 "4732000000000000000000000000000000000000000000000000000000000000" "00000000" "00000000" "01000000" "0100"
                 "00" "02" "00000000" "00000000");
}

static void t_a_late_call_of_the_stories_tells_when_it_began(ctest_t *test) {
    const int64_t written_us = 1800000000000000;
    worktree_called called;
    int64_t began_us = 0;
    CHECK(test, bytes_of(test, 1030)[0] != '\0');
    memcpy(&called, payload, sizeof called);
    CHECK(test, worktree_call_began(&called, written_us, &began_us));
    CHECK_EQ_I64(test, written_us - began_us, 3605000000);
}

CTEST_SUITE("worktree_stories",
            {"every_record_of_the_stories_passes_layout_values_and_rules", t_every_record_of_the_stories_passes_layout_values_and_rules},
            {"every_entry_stands_in_a_story", t_every_entry_stands_in_a_story},
            {"four_records_keep_their_bytes", t_four_records_keep_their_bytes},
            {"a_late_call_of_the_stories_tells_when_it_began", t_a_late_call_of_the_stories_tells_when_it_began})
