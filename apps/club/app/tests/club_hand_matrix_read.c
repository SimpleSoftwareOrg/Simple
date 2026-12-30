#include "apps/club/app/tests/club_hand_matrix.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "lib/sim/testfit/testfit.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum {
    READ_LISTS = 3,
    READ_ROWS = 40,
    READ_ARGS_BYTES = 128,
    READ_OPEN_BYTES = 48,
    READ_NEEDLE_BYTES = 64
};

static posting_view_facts read_facts;
static posting_view_scratch read_scratch;
static posting_sheets_viewer read_viewer;
static unsigned char read_place[ROWS_TAIL_MAX];
static char read_digits[ROWS_DIGITS_BYTES];
static char read_args[READ_ARGS_BYTES];

static void read_copy(char *dest, size_t cap, core_str_t text) {
    size_t len = text.len < cap - 1u ? text.len : cap - 1u;
    if (len > 0u && text.ptr != NULL) memcpy(dest, text.ptr, len);
    dest[len] = '\0';
}

static void read_copy_cstr(char *dest, size_t cap, const char *text) {
    size_t len = strlen(text);
    if (len >= cap) len = cap - 1u;
    if (len > 0u) memcpy(dest, text, len);
    dest[len] = '\0';
}

static const void *read_state(const char *name) {
    uint32_t bytes = 0u;
    return hostsim_state(&club_sim_host, CLUB_POSTING, name, &bytes);
}

static bool read_from_service(const publications_record *rec) {
    return rec->state == EDITORIAL_PUB_FAILED_STATE && (rec->http_status != 0u || rec->actor == EDITORIAL_PUB_ACTOR_WORKER);
}

static bool read_is_refused(const void *context, const uint8_t number[EDITORIAL_ID_BYTES]) {
    const publications_book *pubs = context;
    for (uint32_t slot = 0u; slot < pubs->count && slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &pubs->records[slot];
        if (memcmp(rec->pub_id, number, EDITORIAL_ID_BYTES) != 0 && memcmp(rec->post_id, number, EDITORIAL_ID_BYTES) != 0) continue;
        if (read_from_service(rec) && publications_text(pubs, rec).len > 0u) return true;
    }
    return false;
}

static void read_load_facts(void) {
    read_facts = (posting_view_facts){
        .posts = read_state("editorial.posts"),
        .pubs = read_state("editorial.publications"),
        .drafting = read_state("editorial.drafting"),
        .alerts = read_state("editorial.posting_alerts"),
        .marks = read_state("editorial.pub_marks"),
        .content = read_state("posting.content"),
        .follow = read_state("editorial.pub_follow"),
        .rules = read_state("editorial.rules"),
        .week_batch = read_state("editorial.week_batch"),
        .schedule = read_state("editorial.schedule"),
        .messages = read_state("editorial.posting_view_messages"),
        .owners = read_state("editorial.setup_owners"),
        .now_utc = club_life_wall()
    };
}

static void read_load_viewer(void) {
    const change_held_facts held = {
        .alerts = read_facts.alerts,
        .follow = read_facts.follow,
        .channels = read_facts.pubs->channels,
        .now_utc = read_facts.now_utc
    };
    read_viewer = (posting_sheets_viewer){
        .access = read_state("editorial.posting_access"),
        .context = read_facts.pubs,
        .names = read_facts.drafting,
        .is_refused = read_is_refused,
        .person = 1u,
        .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S,
        .goes = {.content = read_facts.content, .keys_gone = goes_out_keys_gone(read_facts.alerts), .held = held}
    };
}

typedef struct read_out {
    char *dest;
    size_t cap;
} read_out;

static core_str_t read_cell(const rows_data *data, rows_place row, const char *name) {
    return rows_data_text(data, row, core_str_from_cstr(name), read_digits);
}

static bool read_word_is_one_of(core_str_t word, const char *const *words, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        if (core_str_eq(word, core_str_from_cstr(words[index]))) return true;
    }
    return false;
}

static void read_way_out(const rows_data *data, rows_place row, read_out out) {
    static const char *const holds[] = {"waits_for_the_others", "planned", "too_long"};
    out.dest[0] = '\0';
    if (read_word_is_one_of(read_cell(data, row, "state"), holds, sizeof holds / sizeof holds[0])) {
        read_copy(out.dest, out.cap, read_cell(data, row, "way_out"));
    }
}

static void read_reason(const rows_data *data, rows_place row, read_out out) {
    static const char *const said[] = {"stopped", "switched_off", "no_key"};
    read_copy(out.dest, out.cap, read_cell(data, row, "said"));
    if (!core_str_eq(read_cell(data, row, "unsaid"), core_str_from_cstr("usual"))) return;
    if (read_word_is_one_of(read_cell(data, row, "state"), said, sizeof said / sizeof said[0])) read_copy(out.dest, out.cap, read_cell(data, row, "state"));
}

static void read_first_look(const rows_data *data, rows_place row, read_out out) {
    rows_table inner = posting_sheets_whole_table;
    rows_data lines = *data;
    rows_place line = {row.start, row.start};
    out.dest[0] = '\0';
    inner.shape = POSTING_SHEETS_SHAPE_LOOK;
    lines.table = &inner;
    if (rows_data_next(&lines, &line) && line.start < row.end) read_copy(out.dest, out.cap, read_cell(&lines, line, "what"));
}

static void read_row_found(const rows_data *data, rows_place row, uint32_t list, hand_matrix_snap *snap) {
    static const char *const names[READ_LISTS] = {"waiting", "planned", "not_sent"};
    snap->row_count += 1u;
    read_copy_cstr(snap->row_list, sizeof snap->row_list, names[list]);
    read_copy(snap->row_state, sizeof snap->row_state, read_cell(data, row, "state"));
    read_way_out(data, row, (read_out){snap->row_held, sizeof snap->row_held});
    read_reason(data, row, (read_out){snap->row_more, sizeof snap->row_more});
    read_first_look(data, row, (read_out){snap->row_warning, sizeof snap->row_warning});
}

static void read_row_from_list(const posting_view_sheet_ask *ask, const posting_sheets_page *sheet,
                               const char *post_hex, hand_matrix_snap *snap) {
    char open[READ_OPEN_BYTES];
    rows_place place = {0};
    rows_data data;
    (void)snprintf(open, sizeof open, "post:%s", post_hex);
    if (!rows_data_open(&data, sheet->place, sheet->bytes, &posting_sheets_list_table)) return;
    while (rows_data_next(&data, &place)) {
        if (core_str_eq(read_cell(&data, place, "to_post"), core_str_from_cstr(open))) read_row_found(&data, place, ask->list, snap);
    }
}

static void read_page_cells(const posting_sheets_page *sheet, hand_matrix_snap *snap) {
    rows_data data;
    rows_place row = {0};
    if (!rows_data_open(&data, sheet->place, sheet->bytes, &posting_sheets_whole_table) || !rows_data_next(&data, &row)) return;
    read_copy(snap->page_state, sizeof snap->page_state, read_cell(&data, row, "state"));
    read_copy(snap->page_leaves, sizeof snap->page_leaves, read_cell(&data, row, "leaves"));
    read_way_out(&data, row, (read_out){snap->page_held, sizeof snap->page_held});
    read_copy(snap->page_says, sizeof snap->page_says, read_cell(&data, row, "says"));
    read_first_look(&data, row, (read_out){snap->page_warning, sizeof snap->page_warning});
}

static void read_page(const hand_matrix_world *world, hand_matrix_snap *snap) {
    posting_view_sheet_ask ask = {.facts = &read_facts, .scratch = &read_scratch, .rows = READ_ROWS};
    posting_sheets_page sheet = {.viewer = &read_viewer, .place = read_place, .capacity = sizeof read_place};
    read_load_facts();
    read_load_viewer();
    ask.item = core_str_from_cstr(world->post_hex);
    if (posting_view_collect_post(&ask, &sheet)) read_page_cells(&sheet, snap);
    ask.item = (core_str_t){0};
    for (ask.list = 0u; ask.list < READ_LISTS; ask.list++) {
        if (posting_view_collect_list(&ask, &sheet)) read_row_from_list(&ask, &sheet, world->post_hex, snap);
    }
}

static void read_alert_lines(hand_matrix_snap *snap) {
    const char *cursor = strstr(snap->alerts_raw, "\\u000aalert kind=");
    snap->alert_count = 0u;
    while (cursor != NULL && snap->alert_count < HAND_MATRIX_ALERTS_MAX) {
        const char *start = cursor + 6;
        const char *end = strstr(start, "\\u000a");
        size_t len = end == NULL ? strlen(start) : (size_t)(end - start);
        if (len >= HAND_MATRIX_ALERT_BYTES) len = HAND_MATRIX_ALERT_BYTES - 1u;
        memcpy(snap->alert_lines[snap->alert_count], start, len);
        snap->alert_lines[snap->alert_count][len] = '\0';
        if (strstr(snap->alert_lines[snap->alert_count], "action=") != NULL &&
            strstr(snap->alert_lines[snap->alert_count], "action=none") == NULL) {
            snap->alert_has_step = 1u;
        }
        snap->alert_count += 1u;
        cursor = end == NULL ? NULL : strstr(end, "\\u000aalert kind=");
    }
}

static const char *read_answer(bool said_yes) {
    testfit_sure(said_yes || club_life_reply()[0] != '\0');
    return club_life_reply();
}

static void read_tools(const hand_matrix_world *world, hand_matrix_snap *snap) {
    read_copy_cstr(snap->show_text, sizeof snap->show_text, read_answer(club_life_show(world->post_hex)));
    (void)snprintf(read_args, sizeof read_args, "\"action\":\"where\",\"event_id\":\"%s\"", world->event_hex);
    read_copy_cstr(snap->where_text, sizeof snap->where_text, read_answer(club_life_call("posting", read_args)));
    read_copy_cstr(snap->alerts_raw, sizeof snap->alerts_raw, read_answer(club_life_call("posting", "\"action\":\"alerts\"")));
    read_alert_lines(snap);
}

static uint32_t read_post_sends(void) {
    uint32_t count = 0u;
    uint32_t limit = club_life_telegram.sends < CLUB_LIFE_ASKED ? club_life_telegram.sends : CLUB_LIFE_ASKED;
    for (uint32_t index = 0u; index < limit; index++) {
        if (strstr(club_life_telegram.asked[index].body, "Cobalt Night") != NULL) count += 1u;
    }
    return count;
}

static bool read_has_any(const char *haystack, const char *const *needles, uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        if (strstr(haystack, needles[index]) != NULL) return true;
    }
    return false;
}

static bool read_way_denies(const char *way) {
    static const char *const goes[] = {"", "unchecked", "change", "itself", "later"};
    return !read_word_is_one_of(core_str_from_cstr(way), goes, sizeof goes / sizeof goes[0]);
}

static bool read_page_says_held(const hand_matrix_snap *snap) {
    static const char *const denies[] = {"not sent", "switched off", "switched_off", "disabled", "stopped", "missing", "no_key", "by hand", "too late"};
    static const char *const bad_states[] = {"switched_off", "disabled", "stopped", "too_late",
                                             "not_sent", "by_hand", "needs_help", "taken_back", "gone"};
    if (read_way_denies(snap->page_held) || read_way_denies(snap->row_held)) return true;
    return read_has_any(snap->row_more, denies, 9u) || read_has_any(snap->page_state, bad_states, 9u);
}

static bool read_page_promises(const hand_matrix_snap *snap) {
    static const char *const promises[] = {"itself", "change", "later"};
    const bool is_planned = strcmp(snap->page_state, "planned") == 0;
    if (read_word_is_one_of(core_str_from_cstr(snap->page_held), promises, 3u)) return true;
    return is_planned && (strcmp(snap->page_leaves, "goes") == 0 || (snap->page_held[0] == '\0' && snap->page_denies == 0u));
}

static void read_classify_page(hand_matrix_snap *snap) {
    snap->page_in_air = strcmp(snap->page_state, "being_sent") == 0 ? 1u : 0u;
    snap->page_by_hand = strcmp(snap->page_state, "by_hand") == 0 ? 1u : 0u;
    snap->page_denies = (read_page_says_held(snap) || snap->page_by_hand != 0u) ? 1u : 0u;
    snap->page_promise = read_page_promises(snap) ? 1u : 0u;
}

static void read_classify_text(const char *text, uint8_t *promise, uint8_t *denial) {
    static const char *const denies[] = {
        "nothing goes out", "not sent:", "plan lost", "is not sent", "worked by hand",
        "at the desk", "switched off", "is disabled", "is stopped", "paused until",
        "key of the channel", "missing", "no destination", "no address", "it needs a new yes",
        "does not go out", "not posted", "state: waits,", "post_state=waits,",
        "state: missed", "post_state=missed", "already begun", "more than 1 h late"
    };
    static const char *const promises[] = {
        "it goes out later", "goes out by itself", "Goes out by itself", "asked for a pause"
    };
    if (read_has_any(text, promises, 4u) && strstr(text, "nothing goes out") == NULL) *promise = 1u;
    else if (read_has_any(text, denies, 23u)) *denial = 1u;
}

bool hand_matrix_read_snap(const hand_matrix_world *world, hand_matrix_snap *snap) {
    memset(snap, 0, sizeof *snap);
    read_page(world, snap);
    read_tools(world, snap);
    snap->sends = read_post_sends();
    snap->edits = club_life_telegram.edits - world->base_edits;
    snap->deletes = club_life_telegram.deletes - world->base_deletes;
    snap->online_count = club_life_telegram_online("Cobalt Night");
    read_classify_page(snap);
    read_classify_text(snap->show_text, &snap->show_promise, &snap->show_denies);
    read_classify_text(snap->where_text, &snap->where_promise, &snap->where_denies);
    return snap->page_state[0] != '\0' && snap->show_text[0] != '\0' && snap->where_text[0] != '\0';
}

void hand_matrix_probe_approve(const hand_matrix_world *world, hand_matrix_snap *snap) {
    bool is_draft = strstr(snap->show_text, "\\u000astate: draft\\u000a") != NULL;
    bool is_stale = strstr(snap->show_text, "\\u000astate: stale\\u000a") != NULL;
    if (is_draft || is_stale) {
        read_copy_cstr(snap->approve_text, sizeof snap->approve_text, "possible");
        snap->approve_checked = 1u;
        return;
    }
    read_copy_cstr(snap->approve_text, sizeof snap->approve_text, read_answer(club_life_approve(world->post_hex)));
    snap->approve_checked = 1u;
}
