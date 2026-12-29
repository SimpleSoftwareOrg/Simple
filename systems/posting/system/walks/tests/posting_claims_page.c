#include "systems/posting/system/walks/tests/posting_claims_page.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_sheets/tests/claims_words.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"

enum { PAGE_LISTS = 3, PAGE_ROWS = 40 };

static posting_view_scratch page_scratch;
static unsigned char page_place[ROWS_TAIL_MAX];
static char page_digits[ROWS_DIGITS_BYTES];

static const void *page_state(const char *name) {
    const evplan *plan = &approval_kit_bench()->plan;
    uint32_t bytes = 0;
    return evplan_state(plan, 0, evplan_selector_named(plan, 0, name), &bytes);
}

static posting_view_facts page_facts(void) {
    return (posting_view_facts){.posts = page_state("editorial.posts"), .pubs = page_state("editorial.publications"),
                                .drafting = page_state("editorial.drafting"), .alerts = page_state("editorial.posting_alerts"),
                                .marks = page_state("editorial.pub_marks"), .content = page_state("posting.content"),
                                .follow = page_state("editorial.pub_follow"), .rules = page_state("editorial.rules"),
                                .week_batch = page_state("editorial.week_batch"), .schedule = page_state("editorial.schedule"),
                                .messages = page_state("editorial.posting_view_messages"), .owners = page_state("editorial.setup_owners"),
                                .now_utc = walk_clock()};
}

static posting_sheets_viewer page_viewer(const posting_view_facts *facts) {
    const change_held_facts held = {.alerts = facts->alerts, .follow = facts->follow, .channels = facts->pubs->channels, .now_utc = facts->now_utc};
    return (posting_sheets_viewer){.access = page_state("editorial.posting_access"), .person = APPROVAL_KIT_PERSON, .names = facts->drafting,
                                   .posts = facts->posts,
                                   .goes = {.content = facts->content, .keys_gone = goes_out_keys_gone(facts->alerts), .held = held,
                                            .rules = facts->rules, .refuses = rules_refuse_text}};
}

static size_t page_cell_room(uint16_t shape) {
    const bool is_short = shape == POSTING_SHEETS_SHAPE_POST || shape == POSTING_SHEETS_SHAPE_TIME || shape == POSTING_SHEETS_SHAPE_APPROVAL;
    return is_short ? 32u : CLAIMS_WORDS;
}

static void page_cell(const posting_sheets_page *sheet, uint16_t shape, const char *const names[2], char *out) {
    rows_table table = posting_sheets_post_table;
    rows_data data;
    rows_place place = {0};
    core_str_t cell;
    out[0] = '\0';
    if (!rows_data_open(&data, sheet->place, sheet->bytes, &posting_sheets_post_table)) return;
    table.shape = shape;
    data.table = &table;
    while (rows_data_next(&data, &place)) {
        if (names[0] != NULL && !core_str_eq(rows_data_text(&data, place, core_str_from_cstr("id"), page_digits), core_str_from_cstr(names[0]))) continue;
        cell = rows_data_text(&data, place, core_str_from_cstr(names[1]), page_digits);
        (void)snprintf(out, page_cell_room(shape), "%.*s", (int)cell.len, cell.ptr == NULL ? "" : cell.ptr);
        return;
    }
}

static void page_add(char *out, const char *words) {
    const size_t used = strlen(out);
    (void)snprintf(out + used, CLAIMS_WORDS - used, "%s / ", words);
}

static void page_places(const posting_sheets_page *sheet, char *out) {
    rows_table table = posting_sheets_post_table;
    rows_place place = {0};
    rows_data data;
    if (!rows_data_open(&data, sheet->place, sheet->bytes, &posting_sheets_post_table)) return;
    table.shape = POSTING_SHEETS_SHAPE_PLACE;
    data.table = &table;
    while (rows_data_next(&data, &place)) {
        const core_str_t cell = rows_data_text(&data, place, core_str_from_cstr("state_words"), page_digits);
        static char words[CLAIMS_WORDS];
        (void)snprintf(words, sizeof words, "%.*s", (int)cell.len, cell.ptr == NULL ? "" : cell.ptr);
        page_add(out, words);
    }
}

static void page_row_state(const rows_data *data, const rows_table *table, rows_place row, claims_page *page) {
    static const uint16_t shapes[2] = {POSTING_SHEETS_SHAPE_MORE, POSTING_SHEETS_SHAPE_WARNING};
    static const claims_words_kind kinds[2] = {CLAIMS_WORDS_IN_THE_AIR, CLAIMS_WORDS_DOUBT};
    static const char *const states[2] = {"being_sent", "not_sure"};
    rows_table inner = *table;
    rows_data lines = *data;
    lines.table = &inner;
    for (uint32_t index = 0u; index < 2u; index++) {
        rows_place line = {row.start, row.start};
        inner.shape = shapes[index];
        while (rows_data_next(&lines, &line) && line.start < row.end) {
            const core_str_t cell = rows_data_text(&lines, line, core_str_from_cstr("text"), page_digits);
            static char words[CLAIMS_WORDS];
            (void)snprintf(words, sizeof words, "%.*s", (int)cell.len, cell.ptr == NULL ? "" : cell.ptr);
            if (index == 0u && words[0] != '\0') page_add(page->line, words);
            if (claims_words_in(kinds[index], words)) (void)snprintf(page->row, sizeof page->row, "%s", states[index]);
        }
    }
}

static void page_row_reason(const rows_data *data, const rows_table *table, rows_place row, claims_page *page) {
    static const uint16_t shapes[2] = {POSTING_SHEETS_SHAPE_MORE, POSTING_SHEETS_SHAPE_REASON};
    rows_table inner = *table;
    rows_data lines = *data;
    lines.table = &inner;
    page->reason[0] = '\0';
    for (uint32_t index = 0u; index < 2u; index++) {
        rows_place line = {row.start, row.start};
        inner.shape = shapes[index];
        while (rows_data_next(&lines, &line) && line.start < row.end) {
            core_str_t cell = rows_data_text(&lines, line, core_str_from_cstr("id"), page_digits);
            if (!core_str_eq(cell, core_str_from_cstr("reason"))) continue;
            cell = rows_data_text(&lines, line, core_str_from_cstr("text"), page_digits);
            (void)snprintf(page->reason, sizeof page->reason, "%.*s", (int)cell.len, cell.ptr == NULL ? "" : cell.ptr);
        }
    }
}

static void page_row_in(const posting_view_sheet_ask *ask, const posting_sheets_page *sheet, claims_page *page) {
    static const rows_table *const tables[PAGE_LISTS] = {&posting_sheets_waiting_table, &posting_sheets_planned_table, &posting_sheets_not_sent_table};
    static const char *const words[PAGE_LISTS] = {NULL, "planned", "not_sent"};
    char open[WALK_HEX + 5] = "post:";
    uint32_t rows = 0u;
    rows_place place = {0};
    rows_data data;
    walk_name_post(open + 5);
    if (!rows_data_open(&data, sheet->place, sheet->bytes, tables[ask->list])) return;
    while (rows_data_next(&data, &place)) {
        core_str_t cell = rows_data_text(&data, place, core_str_from_cstr("open"), page_digits);
        if (!core_str_eq(cell, core_str_from_cstr(open))) continue;
        rows += 1u;
        page->rows = rows > page->rows ? rows : page->rows;
        cell = words[ask->list] != NULL ? core_str_from_cstr(words[ask->list]) : rows_data_text(&data, place, core_str_from_cstr("state"), page_digits);
        (void)snprintf(page->row, sizeof page->row, "%.*s", (int)cell.len, cell.ptr);
        if (ask->list == 0u && strcmp(page->row, "not_sent") == 0) page->waits_unsent = true;
        page_row_state(&data, tables[ask->list], place, page);
        page_row_reason(&data, tables[ask->list], place, page);
    }
}

static claims_kind page_kind(const claims_page *page) {
    if (strcmp(page->state, "being_sent") == 0) return CLAIMS_IS_BEING_SENT;
    if (strcmp(page->state, "waits_for_the_others") == 0 && strcmp(page->label, "At the latest") == 0) return CLAIMS_GOES_OUT_AT_THE_LATEST;
    if (strcmp(page->state, "planned") != 0) return CLAIMS_NOTHING_BY_ITSELF;
    if (page->held[0] == '\0') return strcmp(page->label, "Goes out") == 0 ? CLAIMS_GOES_OUT : CLAIMS_NO_PROMISE;
    if (claims_words_in(CLAIMS_WORDS_BY_ITSELF, page->held)) return CLAIMS_GOES_OUT;
    if (claims_words_in(CLAIMS_WORDS_KEY_NOT_KNOWN, page->held)) return CLAIMS_NO_PROMISE;
    return claims_words_in(CLAIMS_WORDS_LATER, page->held) ? CLAIMS_GOES_OUT_LATER : CLAIMS_NOTHING_BY_ITSELF;
}

static void page_approval(const posting_sheets_page *sheet, claims_page *page) {
    static char why[CLAIMS_WORDS];
    page_cell(sheet, POSTING_SHEETS_SHAPE_APPROVAL, (const char *const[2]){NULL, "yes"}, page->approval);
    page_cell(sheet, POSTING_SHEETS_SHAPE_APPROVAL, (const char *const[2]){NULL, "why"}, why);
    page->approval_has_why = why[0] != '\0';
}

static void page_words(const posting_sheets_page *sheet, claims_page *page) {
    char moment[32];
    page_cell(sheet, POSTING_SHEETS_SHAPE_POST, (const char *const[2]){NULL, "state"}, page->state);
    page_cell(sheet, POSTING_SHEETS_SHAPE_TIME, (const char *const[2]){"leaves", "label"}, page->label);
    page_cell(sheet, POSTING_SHEETS_SHAPE_TIME, (const char *const[2]){"leaves", "at"}, moment);
    page_cell(sheet, POSTING_SHEETS_SHAPE_FACT, (const char *const[2]){"held", "words"}, page->held);
    page_cell(sheet, POSTING_SHEETS_SHAPE_FACT, (const char *const[2]){"says", "words"}, page->says);
    page_cell(sheet, POSTING_SHEETS_SHAPE_WARNING, (const char *const[2]){NULL, "text"}, page->warning);
    page_cell(sheet, POSTING_SHEETS_SHAPE_FACT, (const char *const[2]){"needs", "words"}, page->needs);
    page_places(sheet, page->place);
    page_approval(sheet, page);
    page->at_utc = strtoll(moment, NULL, 10);
}

static void page_judge(claims_page *page) {
    page->is_by_hand = strcmp(page->state, "by_hand") == 0;
    page->is_not_sure = strcmp(page->state, "not_sure") == 0;
    page->is_online = strcmp(page->state, "posted") == 0;
    page->is_not_online = strcmp(page->state, "taken_back") == 0 || strcmp(page->state, "gone") == 0;
    page->says_still_online = claims_words_in(CLAIMS_WORDS_STILL_ONLINE, page->says) ||
                               (!page->is_not_sure && claims_words_in(CLAIMS_WORDS_STILL_ONLINE, page->warning));
    page->is_doubted = claims_words_in(CLAIMS_WORDS_DOUBT, page->warning);
    page->kind = page_kind(page);
}

bool claims_read(claims_page *page) {
    static posting_view_facts facts;
    static posting_sheets_viewer viewer;
    char own[WALK_HEX];
    posting_view_sheet_ask ask = {.facts = &facts, .scratch = &page_scratch, .rows = PAGE_ROWS};
    posting_sheets_page sheet = {.viewer = &viewer, .place = page_place, .capacity = sizeof page_place};
    facts = page_facts();
    viewer = page_viewer(&facts);
    walk_name_post(own);
    ask.item = core_str_from_cstr(own);
    *page = (claims_page){0};
    if (!posting_view_collect_post(&ask, &sheet)) return false;
    page_words(&sheet, page);
    page_judge(page);
    ask.item = (core_str_t){0};
    for (ask.list = 0u; ask.list < PAGE_LISTS; ask.list++) {
        if (posting_view_collect_list(&ask, &sheet)) page_row_in(&ask, &sheet, page);
    }
    return page->state[0] != '\0';
}
