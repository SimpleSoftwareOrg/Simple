#include "systems/posting/system/walks/tests/posting_claims_page.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/posting/editorial/yes_sheet/yes_sheet.h"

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

static bool page_is(const char *word, const char *const *words, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        if (strcmp(word, words[index]) == 0) return true;
    }
    return false;
}

static void page_copy(const rows_data *data, rows_place place, const char *name, char out[CLAIMS_WORDS]) {
    const core_str_t cell = rows_data_text(data, place, core_str_from_cstr(name), page_digits);
    (void)snprintf(out, CLAIMS_WORDS, "%.*s", (int)cell.len, cell.ptr == NULL ? "" : cell.ptr);
}

static void page_cell(const posting_sheets_page *sheet, uint16_t shape, const char *name, char out[CLAIMS_WORDS]) {
    rows_table table = posting_sheets_whole_table;
    rows_data data;
    rows_place place = {0};
    out[0] = '\0';
    if (!rows_data_open(&data, sheet->place, sheet->bytes, &posting_sheets_whole_table)) return;
    table.shape = shape;
    data.table = &table;
    if (rows_data_next(&data, &place)) page_copy(&data, place, name, out);
}

static void page_add(char *out, const char *words) {
    const size_t used = strlen(out);
    (void)snprintf(out + used, CLAIMS_WORDS - used, "%s / ", words);
}

static void page_places(const posting_sheets_page *sheet, char *out) {
    static char word[CLAIMS_WORDS];
    rows_table table = posting_sheets_whole_table;
    rows_place place = {0};
    rows_data data;
    if (!rows_data_open(&data, sheet->place, sheet->bytes, &posting_sheets_whole_table)) return;
    table.shape = POSTING_SHEETS_SHAPE_PLACE;
    data.table = &table;
    while (rows_data_next(&data, &place)) {
        page_copy(&data, place, "state", word);
        page_add(out, word);
    }
}

static bool page_is_doubt(const char *look) {
    static const char *const doubts[] = {"post", "change", "deletion", "older"};
    return page_is(look, doubts, sizeof doubts / sizeof doubts[0]);
}

static void page_row_state(const rows_data *data, rows_place row, claims_page *page) {
    static char word[CLAIMS_WORDS];
    rows_table inner = *data->table;
    rows_data looks = *data;
    rows_place look = {row.start, row.start};
    page_copy(data, row, "state", word);
    if (strcmp(word, "being_sent") == 0) (void)snprintf(page->row, sizeof page->row, "%s", "being_sent");
    inner.shape = POSTING_SHEETS_SHAPE_LOOK;
    looks.table = &inner;
    while (rows_data_next(&looks, &look) && look.start < row.end) {
        page_copy(&looks, look, "what", word);
        if (page_is_doubt(word)) (void)snprintf(page->row, sizeof page->row, "%s", "not_sure");
    }
}

static void page_row_reason(const rows_data *data, rows_place row, uint8_t list, claims_page *page) {
    static const char *const shown[] = {"refused", "private", "ask"};
    static char word[CLAIMS_WORDS];
    page_copy(data, row, "said", page->reason);
    page_copy(data, row, "unsaid", word);
    if (page->reason[0] != '\0' || !page_is(word, shown, list == POSTING_VIEW_LIST_NOT_SENT ? 2u : 3u)) return;
    (void)snprintf(page->reason, sizeof page->reason, "%s", word);
}

static void page_row_in(const posting_view_sheet_ask *ask, const posting_sheets_page *sheet, claims_page *page) {
    static const char *const words[PAGE_LISTS] = {NULL, "planned", "not_sent"};
    char open[WALK_HEX + 5] = "post:";
    uint32_t rows = 0u;
    rows_place place = {0};
    rows_data data;
    walk_name_post(open + 5);
    if (!rows_data_open(&data, sheet->place, sheet->bytes, &posting_sheets_list_table)) return;
    while (rows_data_next(&data, &place)) {
        core_str_t cell = rows_data_text(&data, place, core_str_from_cstr("to_post"), page_digits);
        if (!core_str_eq(cell, core_str_from_cstr(open))) continue;
        rows += 1u;
        page->rows = rows > page->rows ? rows : page->rows;
        cell = words[ask->list] != NULL ? core_str_from_cstr(words[ask->list]) : rows_data_text(&data, place, core_str_from_cstr("state"), page_digits);
        (void)snprintf(page->row, sizeof page->row, "%.*s", (int)cell.len, cell.ptr);
        if (ask->list == 0u && strcmp(page->row, "not_sent") == 0) page->waits_unsent = true;
        page_row_state(&data, place, page);
        page_row_reason(&data, place, ask->list, page);
    }
}

static claims_kind page_kind(const claims_page *page) {
    static const char *const by_itself[] = {"itself", "change"};
    if (strcmp(page->state, "being_sent") == 0) return CLAIMS_IS_BEING_SENT;
    if (strcmp(page->state, "waits_for_the_others") == 0 && strcmp(page->leaves, "latest") == 0) return CLAIMS_GOES_OUT_AT_THE_LATEST;
    if (strcmp(page->state, "planned") != 0) return CLAIMS_NOTHING_BY_ITSELF;
    if (page->way_out[0] == '\0') return strcmp(page->leaves, "goes") == 0 ? CLAIMS_GOES_OUT : CLAIMS_NO_PROMISE;
    if (page_is(page->way_out, by_itself, 2u)) return CLAIMS_GOES_OUT;
    if (strcmp(page->way_out, "unchecked") == 0) return CLAIMS_NO_PROMISE;
    return strcmp(page->way_out, "later") == 0 ? CLAIMS_GOES_OUT_LATER : CLAIMS_NOTHING_BY_ITSELF;
}

static void page_words(const posting_sheets_page *sheet, claims_page *page) {
    static char moment[CLAIMS_WORDS];
    static char unsaid[CLAIMS_WORDS];
    page_cell(sheet, POSTING_SHEETS_SHAPE_POST, "state", page->state);
    page_cell(sheet, POSTING_SHEETS_SHAPE_POST, "leaves", page->leaves);
    page_cell(sheet, POSTING_SHEETS_SHAPE_POST, "leaves_at", moment);
    page_cell(sheet, POSTING_SHEETS_SHAPE_POST, "way_out", page->way_out);
    page_cell(sheet, POSTING_SHEETS_SHAPE_POST, "says", page->says);
    page_cell(sheet, POSTING_SHEETS_SHAPE_POST, "left_there", page->left_there);
    page_cell(sheet, POSTING_SHEETS_SHAPE_LOOK, "what", page->look);
    page_cell(sheet, POSTING_SHEETS_SHAPE_POST, "said", page->needs);
    page_cell(sheet, POSTING_SHEETS_SHAPE_POST, "unsaid", unsaid);
    if (page->needs[0] == '\0') (void)snprintf(page->needs, sizeof page->needs, "%s", unsaid);
    page_places(sheet, page->place);
    page->at_utc = page->leaves[0] == '\0' ? 0 : strtoll(moment, NULL, 10);
}

static void page_approval(const posting_view_facts *facts, const char *own, claims_page *page) {
    static char why[CLAIMS_WORDS];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const yes_rows_ask ask = {.posts = facts->posts, .content = facts->content, .post_id = post_id, .now_utc = facts->now_utc};
    uint32_t bytes = 0u;
    rows_data data;
    rows_place place = {0};
    if (!yes_sheet_parse_id(core_str_from_cstr(own), post_id) || !yes_sheet_collect(&ask, page_place, sizeof page_place, &bytes)) return;
    if (!rows_data_open(&data, page_place, bytes, &yes_sheet_table) || !rows_data_next(&data, &place)) return;
    page_copy(&data, place, "yes", page->approval);
    page_copy(&data, place, "why", why);
    page->approval_has_why = why[0] != '\0';
}

static bool page_says_online(const char *says) {
    static const char *const parts[] = {"is online", "still online", "stays online", "still on the channel"};
    for (size_t index = 0u; index < sizeof parts / sizeof parts[0]; index++) {
        if (strstr(says, parts[index]) != NULL) return true;
    }
    return false;
}

static void page_judge(claims_page *page) {
    static const char *const online[] = {"old_text", "left"};
    page->is_by_hand = strcmp(page->state, "by_hand") == 0;
    page->is_not_sure = strcmp(page->state, "not_sure") == 0;
    page->is_online = strcmp(page->state, "posted") == 0;
    page->is_not_online = strcmp(page->state, "taken_back") == 0 || strcmp(page->state, "gone") == 0;
    page->says_still_online = page_says_online(page->says) || page->left_there[0] != '\0' || (!page->is_not_sure && page_is(page->look, online, 2u));
    page->is_doubted = page_is_doubt(page->look);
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
    page_approval(&facts, own, page);
    ask.item = (core_str_t){0};
    for (ask.list = 0u; ask.list < PAGE_LISTS; ask.list++) {
        if (posting_view_collect_list(&ask, &sheet)) page_row_in(&ask, &sheet, page);
    }
    return page->state[0] != '\0';
}
