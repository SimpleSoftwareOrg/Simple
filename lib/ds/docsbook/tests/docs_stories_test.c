#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/ds/docsbook/docsbook.h"
#include "lib/ds/docsbook/docs_stories.h"
#include "lib/rt/evcat/evcat.h"

enum { ROOM = 8448, SHOWN = 96, DECIMAL = 10, STORIES = 17, RECORDS = 291, ASKED = 66, WRONG_RECORDS = 42, ENTRIES = 16 };

typedef struct docs_told {
    docs_record record;
    uint64_t answer;
    uint64_t way;
    bool good;
} docs_told;

typedef struct docs_counted {
    uint32_t stories;
    uint32_t records;
    uint32_t wrong;
    uint32_t asked;
    uint32_t entries[ENTRIES];
} docs_counted;

static const int64_t day_us = INT64_C(86400000000);

static docs_book book;
static docs_book before;
static docs_counted counted;
static docs_told told;
static _Alignas(8) unsigned char event[ROOM];
static char shown[SHOWN];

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

static bool reads(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

static bool number_of(core_str_t text, int64_t *number) {
    bool minus = core_str_starts_with(text, core_str_from_cstr("-"));
    *number = 0;
    for (size_t index = minus ? 1 : 0; index < text.len; index++) {
        if (text.ptr[index] < '0' || text.ptr[index] > '9') return false;
        *number = *number * DECIMAL + (text.ptr[index] - '0');
    }
    if (minus) *number = -*number;
    return text.len > 0;
}

static const ev_entry *entry_named(core_str_t name) {
    for (uint16_t index = 0; index < docs_library.entry_count; index++) {
        const ev_entry *entry = docs_library.entries[index];
        if (reads(name, entry->name + sizeof "docs." - 1)) {
            counted.entries[index]++;
            return entry;
        }
    }
    return NULL;
}

static uint32_t width_of(ev_scalar scalar) {
    switch (scalar) {
    case EV_U8: return sizeof(uint8_t);
    case EV_U16: return sizeof(uint16_t);
    case EV_U32: return sizeof(uint32_t);
    default: return sizeof(uint64_t);
    }
}

static bool put_value(const ev_field *field, core_str_t value) {
    int64_t number;
    if (field->count == DOCS_DIGEST_BYTES) {
        memcpy(event + field->offset, value.ptr, value.len);
        return value.len > 0 && value.ptr[0] == 'd' && value.len <= DOCS_SHORT_ID_BYTES;
    }
    if (!number_of(value, &number)) return false;
    memcpy(event + field->offset, &number, width_of(field->scalar));
    return true;
}

static bool put_field(const ev_entry *entry, core_str_t name, core_str_t value) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (reads(name, entry->fields[index].name)) return put_value(&entry->fields[index], value);
    }
    return name.len == 0;
}

static uint32_t put_text(uint32_t place, core_str_t text, bool folders) {
    memcpy(event + place, text.ptr, text.len);
    for (size_t index = 0; folders && index < text.len; index++) {
        if (text.ptr[index] == ',') event[place + index] = 0;
    }
    return place + (uint32_t)text.len;
}

static void read_head(core_str_t what) {
    core_str_t key = cut_at(&what, "=");
    int64_t value = 0;
    told.good = told.good && number_of(what, &value);
    if (reads(key, "day")) told.record.time_us = value < 0 ? INT64_MIN : value * day_us;
    if (reads(key, "answer")) told.answer = (uint64_t)value;
    if (reads(key, "way")) told.way = (uint64_t)value;
}

static void read_record(core_str_t name, core_str_t number, core_str_t rest) {
    core_str_t fields = cut_at(&rest, " | ");
    core_str_t head = cut_at(&fields, " :");
    int64_t value = 0;
    memset(event, 0, sizeof event);
    told = (docs_told){.good = number_of(number, &value), .record = {.entry = entry_named(name), .event = event}};
    told.record.number = (uint64_t)value;
    cut_at(&fields, " ");
    while (head.len > 0) read_head(cut_at(&head, " "));
    while (told.record.entry != NULL && fields.len > 0) {
        core_str_t what = cut_at(&fields, " ");
        core_str_t key = cut_at(&what, "=");
        told.good = put_field(told.record.entry, key, what) && told.good;
    }
    if (told.record.entry == NULL) return;
    told.record.bytes = told.record.entry->fixed_bytes;
    while (rest.len > 0) {
        core_str_t text = cut_at(&rest, " ; ");
        told.record.bytes = put_text(told.record.bytes, text, told.record.entry == &docs_folders_landed_entry);
    }
}

static void expect(ctest_t *test, core_str_t line, bool holds) {
    size_t length = line.len < SHOWN - 1 ? line.len : SHOWN - 1;
    memset(shown, 0, sizeof shown);
    if (!holds) memcpy(shown, line.ptr, length);
    CHECK_EQ_STR(test, shown, "");
}

static uint64_t way_asked(void) {
    const docs_state_set *set = told.record.event;
    return told.way == 0 ? 0 : docs_book_gives_way(&book, set->document, set->by_document);
}

static void tell(ctest_t *test, core_str_t line) {
    const ev_entry *entry = told.record.entry;
    bool sound = told.good && entry != NULL && evcat_layout(entry, event, told.record.bytes) == EVCAT_VALID &&
                 evcat_values(entry, event, told.record.bytes) == EVCAT_VALID;
    expect(test, line, sound);
    if (!sound) return;
    before = book;
    CHECK_EQ_U64(test, way_asked(), told.way);
    CHECK_EQ_I64(test, docs_book_check(&book, &told.record), told.answer);
    expect(test, line, (uint64_t)docs_book_fold(&book, &told.record) == told.answer);
    counted.records++;
    if (told.answer == 0) {
        (void)docs_book_fold(&before, &told.record);
        expect(test, line, memcmp(&before, &book, sizeof book) == 0);
        return;
    }
    counted.wrong++;
    before.counts.passed_over++;
    expect(test, line, memcmp(&before, &book, sizeof book) == 0);
}

static uint64_t links_of(uint32_t document) {
    uint64_t count = 0;
    const docs_link *link = NULL;
    while ((link = docs_book_next_link(&book, document, link)) != NULL) count++;
    return count;
}

static uint64_t in_line(const docs_line *line, core_str_t key) {
    if (line == NULL) return UINT64_MAX;
    if (reads(key, "base")) return line->version - 1;
    if (reads(key, "version")) return line->version;
    if (reads(key, "state")) return line->state;
    if (reads(key, "by")) return line->by_document;
    if (reads(key, "class")) return line->class;
    if (reads(key, "kind")) return line->kind;
    if (reads(key, "mark")) return docs_line_has_mark(line) ? 1 : 0;
    return UINT64_MAX;
}

static uint64_t held_value(uint32_t document, core_str_t key) {
    const docs_line *line = docs_book_line(&book, document);
    const docs_sheet *sheet = docs_book_sheet(&book, document);
    if (document == 0) return reads(key, "waiting") ? book.counts.waiting : book.counts.documents;
    if (reads(key, "in_book")) return sheet == NULL ? 0 : 1;
    if (reads(key, "links")) return links_of(document);
    if (reads(key, "doubt")) return sheet == NULL ? UINT64_MAX : sheet->doubt;
    return in_line(line, key);
}

static bool has_title(uint32_t document, core_str_t title) {
    const docs_sheet *sheet = docs_book_sheet(&book, document);
    if (title.len == 0) return true;
    return sheet != NULL && sheet->title_bytes == title.len && memcmp(sheet->title, title.ptr, title.len) == 0;
}

static void ask(ctest_t *test, core_str_t line) {
    core_str_t title = line;
    core_str_t rest = cut_at(&title, " | ");
    int64_t document = 0;
    counted.asked++;
    cut_at(&rest, " ");
    if (reads(cut_at(&rest, " "), "document")) CHECK(test, number_of(cut_at(&rest, " "), &document));
    while (rest.len > 0) {
        core_str_t value = cut_at(&rest, " ");
        core_str_t key = cut_at(&value, "=");
        int64_t number = 0;
        expect(test, line, number_of(value, &number) && held_value((uint32_t)document, key) == (uint64_t)number);
    }
    expect(test, line, has_title((uint32_t)document, title));
}

static void begin(ctest_t *test, core_str_t line) {
    int64_t limit = 0;
    cut_at(&line, "limit=");
    CHECK(test, number_of(cut_at(&line, " "), &limit));
    memset(&book, 0, sizeof book);
    book.limits.documents = (uint32_t)limit;
    counted.stories++;
}

static void tell_all(ctest_t *test) {
    core_str_t rest = {(const char *)docs_stories, docs_stories_len};
    while (rest.len > 0) {
        core_str_t line = cut_at(&rest, "\n");
        core_str_t fields = line;
        core_str_t number;
        if (core_str_starts_with(line, core_str_from_cstr("## "))) {
            begin(test, line);
        } else if (core_str_starts_with(line, core_str_from_cstr("= "))) {
            ask(test, line);
        } else {
            number = cut_at(&fields, " ");
            read_record(cut_at(&fields, " "), number, fields);
            tell(test, line);
        }
    }
}

static void t_the_stories_of_the_layout(ctest_t *test) {
    tell_all(test);
    CHECK_EQ_U64(test, counted.stories, STORIES);
    CHECK_EQ_U64(test, counted.records, RECORDS);
    CHECK_EQ_U64(test, counted.asked, ASKED);
    CHECK_EQ_U64(test, counted.wrong, WRONG_RECORDS);
}

static void t_every_entry_stands_in_a_story(ctest_t *test) {
    tell_all(test);
    for (uint32_t index = 0; index < ENTRIES; index++) CHECK(test, counted.entries[index] > 0);
}

CTEST_SUITE("docs_stories",
            {"the_stories_of_the_layout", t_the_stories_of_the_layout},
            {"every_entry_stands_in_a_story", t_every_entry_stands_in_a_story})
