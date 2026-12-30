#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { ENTRY_KEYS = 3, ENTRIES_KEYS = 2, SOURCES = 5, ENTRY_FRAME = 200 };

static const char *const entry_keys[ENTRY_KEYS] = {"case", "text", "source"};
static const char *const entries_keys[ENTRIES_KEYS] = {"case", "offset"};
static const char *const source_words[SOURCES] = {"staff", "guest", "camera", "authority", "other"};
static const cases_words_choice source_choice = {.name = "source", .words = source_words,
                                               .wrong = "source must be staff, guest, camera, authority or other",
                                               .count = SOURCES, .first = CASES_SOURCE_STAFF};
static const cases_words_text_rule text_rule = {
    .name = "text", .missing = "text is required",
    .wrong = "text must be 1 to 32000 bytes of text; new line and tab are its only control characters", .least = 1,
    .most = CASES_ENTRY_TEXT_MAX, .long_text = true};

static void entry_room(const cases_ask_run *run, uint32_t bytes) {
    const cases_entries *entries = run->facts.entries;
    if (args_failing(run->reader)) return;
    if (cases_file_bounded(entries->count, CASES_FILE_ENTRIES) >= CASES_FILE_ENTRIES) {
        cases_ask_limit(run, "Refused: the case files hold 1024 entries, the most they can; nothing was changed.");
        return;
    }
    if (entries->used <= CASES_FILE_ENTRY_POOL && bytes <= CASES_FILE_ENTRY_POOL - entries->used) return;
    cases_ask_limit(run, "Refused: the entry texts are full; nothing was changed.");
}

void cases_ask_entry(const cases_ask_run *run) {
    cases_entry_added event = {.at_us = run->head->time_us, .recorder = run->caller.person};
    house_case_ask ask = {.action = HOUSE_CASE_ADD_ENTRY};
    cases_ask_record record = {.kind = CASES_ENTRY_ADDED, .fixed = &event};
    cases_ask_note note = {.head = "Added entry ", .middle = " to case ", .tail = ". Use aliases, never real names: entries are never changed or removed."};
    cases_ask_known(run, entry_keys, ENTRY_KEYS);
    event.case_id = cases_words_id(run->reader, "case", true);
    record.parts[0] = cases_words_text(run->reader, &text_rule);
    event.source = cases_words_pick(run->reader, &source_choice);
    if (event.source == 0u) event.source = CASES_SOURCE_STAFF;
    cases_ask_check_case(run, event.case_id, &ask);
    uint16_t text_bytes = core_at_most_u16(record.parts[0].len, CASES_ENTRY_TEXT_MAX);
    entry_room(run, text_bytes);
    event.text_bytes = text_bytes;
    event.entry = cases_file_entry_count(run->facts.entries, event.case_id) + 1u;
    if (cases_ask_refused(run) || !cases_ask_emit(run, &record)) return;
    cases_ask_saved(run, &note, event.entry, event.case_id);
}

typedef struct entries_shown {
    const cases_ask_run *run;
    uint32_t case_id;
    uint32_t offset;
    uint32_t shown;
    uint32_t total;
} entries_shown;

static void put_entry(rows *builder, const entries_shown *list, const cases_file_entry *entry) {
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "Entry ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, entry->entry);
    rows_literal(builder, ", ");
    cases_words_put_time(builder, entry->at_us);
    rows_literal(builder, ", recorded by ");
    cases_words_put_name(builder, list->run->facts.roles, entry->recorder);
    rows_literal(builder, ", from ");
    rows_literal(builder, source_words[entry->source >= 1u && entry->source <= SOURCES ? entry->source - 1u : SOURCES - 1u]);
    rows_literal(builder, ":\n");
    rows_text(builder, CASES_ASK_KEY_TEXT, cases_file_entry_text(list->run->facts.entries, entry));
    rows_literal(builder, "\n\n");
}

static void put_more(rows *builder, const entries_shown *list) {
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    if (list->total == 0u) rows_literal(builder, "No entries yet.\n");
    if (list->total == 0u) return;
    rows_literal(builder, "Showing ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, list->shown);
    rows_literal(builder, " of ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, list->total);
    rows_literal(builder, " entries");
    if (list->offset + list->shown < list->total) {
        rows_literal(builder, "; ask list_case_entries with offset ");
        rows_unsigned(builder, CASES_ASK_KEY_NUMBER, list->offset + list->shown);
        rows_literal(builder, " for more");
    }
    rows_literal(builder, ".\n");
}

static void fill_entries(rows *builder, const void *subject) {
    const entries_shown *list = subject;
    const cases_entries *entries = list->run->facts.entries;
    uint32_t count = cases_file_bounded(entries->count, CASES_FILE_ENTRIES);
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (entries->entries[index].case_id != list->case_id) continue;
        seen++;
        if (seen > list->offset && seen <= list->offset + list->shown) put_entry(builder, list, &entries->entries[index]);
    }
    put_more(builder, list);
}

static bool fits(entries_shown *list, uint32_t *budget, const cases_file_entry *entry) {
    uint32_t bytes = entry->text_bytes + ENTRY_FRAME;
    if (list->shown > 0u && (bytes > *budget || list->shown >= CASES_ASK_LIST_PAGE)) return false;
    *budget = bytes > *budget ? 0u : *budget - bytes;
    return true;
}

static void count_entries(entries_shown *list) {
    const cases_entries *entries = list->run->facts.entries;
    uint32_t count = cases_file_bounded(entries->count, CASES_FILE_ENTRIES);
    uint32_t budget = CASES_ASK_PAGE_BYTES;
    bool open = true;
    for (uint32_t index = 0; index < count; index++) {
        if (entries->entries[index].case_id != list->case_id) continue;
        list->total++;
        if (list->total <= list->offset || !open) continue;
        open = fits(list, &budget, &entries->entries[index]);
        if (open) list->shown++;
    }
}

void cases_ask_entries(const cases_ask_run *run) {
    entries_shown list = {.run = run};
    house_case_ask ask = {.action = HOUSE_CASE_GET};
    rows_reply reply = {.fill = fill_entries, .subject = &list};
    cases_ask_known(run, entries_keys, ENTRIES_KEYS);
    list.case_id = cases_words_id(run->reader, "case", true);
    list.offset = cases_words_offset(run->reader);
    if (cases_ask_case(run, list.case_id, &ask) != NULL) count_entries(&list);
    if (cases_ask_refused(run)) return;
    run->seen->items = core_at_most_u16(list.shown, CASES_ASK_LIST_PAGE);
    cases_ask_reply(run, &reply);
}
