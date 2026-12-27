#include "apps/club/app/tests/club_hand_matrix.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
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

typedef struct read_row_ref {
    const rows_data *data;
    const rows_table *table;
    rows_place row;
} read_row_ref;

static void read_sheet_cell(const posting_sheets_page *sheet, uint16_t shape,
                            const char *const names[2], read_out out) {
    rows_table table = posting_sheets_post_table;
    rows_data data;
    rows_place place = {0};
    out.dest[0] = '\0';
    if (!rows_data_open(&data, sheet->place, sheet->bytes, &posting_sheets_post_table)) return;
    table.shape = shape;
    data.table = &table;
    while (rows_data_next(&data, &place)) {
        if (names[0] != NULL &&
            !core_str_eq(rows_data_text(&data, place, core_str_from_cstr("id"), read_digits), core_str_from_cstr(names[0]))) {
            continue;
        }
        read_copy(out.dest, out.cap, rows_data_text(&data, place, core_str_from_cstr(names[1]), read_digits));
        return;
    }
}

static void read_append(char *dest, size_t cap, core_str_t text) {
    size_t used = strlen(dest);
    size_t room = used < cap - 1u ? cap - 1u - used : 0u;
    size_t take = text.len < room ? text.len : room;
    if (take == 0u || text.ptr == NULL) return;
    if (used > 0u && used + 1u < cap) {
        dest[used] = '|';
        used += 1u;
        if (take > cap - 1u - used) take = cap - 1u - used;
    }
    memcpy(dest + used, text.ptr, take);
    dest[used + take] = '\0';
}

static void read_row_sublines(const read_row_ref *ref, uint16_t shape, read_out out) {
    rows_table inner = *ref->table;
    rows_data lines = *ref->data;
    rows_place line = {ref->row.start, ref->row.start};
    inner.shape = shape;
    lines.table = &inner;
    while (rows_data_next(&lines, &line) && line.start < ref->row.end) {
        read_append(out.dest, out.cap, rows_data_text(&lines, line, core_str_from_cstr("text"), read_digits));
    }
}

static void read_row_from_list(const posting_view_sheet_ask *ask, const posting_sheets_page *sheet,
                               const char *post_hex, hand_matrix_snap *snap) {
    static const rows_table *const tables[READ_LISTS] = {
        &posting_sheets_waiting_table, &posting_sheets_planned_table, &posting_sheets_not_sent_table
    };
    static const char *const names[READ_LISTS] = {"waiting", "planned", "not_sent"};
    char open[READ_OPEN_BYTES];
    rows_place place = {0};
    rows_data data;
    (void)snprintf(open, sizeof open, "post:%s", post_hex);
    if (!rows_data_open(&data, sheet->place, sheet->bytes, tables[ask->list])) return;
    while (rows_data_next(&data, &place)) {
        core_str_t cell = rows_data_text(&data, place, core_str_from_cstr("open"), read_digits);
        if (!core_str_eq(cell, core_str_from_cstr(open))) continue;
        snap->row_count += 1u;
        read_copy_cstr(snap->row_list, sizeof snap->row_list, names[ask->list]);
        if (ask->list == POSTING_VIEW_LIST_WAITING) {
            read_copy(snap->row_state, sizeof snap->row_state,
                      rows_data_text(&data, place, core_str_from_cstr("state"), read_digits));
        } else {
            read_copy_cstr(snap->row_state, sizeof snap->row_state, names[ask->list]);
        }
        read_row_ref ref = {.data = &data, .table = tables[ask->list], .row = place};
        read_row_sublines(&ref, POSTING_SHEETS_SHAPE_MORE, (read_out){snap->row_more, sizeof snap->row_more});
        read_row_sublines(&ref, POSTING_SHEETS_SHAPE_WARNING, (read_out){snap->row_warning, sizeof snap->row_warning});
    }
}

static void read_page(const hand_matrix_world *world, hand_matrix_snap *snap) {
    posting_view_sheet_ask ask = {.facts = &read_facts, .scratch = &read_scratch, .rows = READ_ROWS};
    posting_sheets_page sheet = {.viewer = &read_viewer, .place = read_place, .capacity = sizeof read_place};
    read_load_facts();
    read_load_viewer();
    ask.item = core_str_from_cstr(world->post_hex);
    if (posting_view_collect_post(&ask, &sheet)) {
        read_sheet_cell(&sheet, POSTING_SHEETS_SHAPE_POST, (const char *const[2]){NULL, "state"},
                        (read_out){snap->page_state, sizeof snap->page_state});
        read_sheet_cell(&sheet, POSTING_SHEETS_SHAPE_TIME, (const char *const[2]){"leaves", "label"},
                        (read_out){snap->page_label, sizeof snap->page_label});
        read_sheet_cell(&sheet, POSTING_SHEETS_SHAPE_FACT, (const char *const[2]){"held", "words"},
                        (read_out){snap->page_held, sizeof snap->page_held});
        read_sheet_cell(&sheet, POSTING_SHEETS_SHAPE_FACT, (const char *const[2]){"says", "words"},
                        (read_out){snap->page_says, sizeof snap->page_says});
        read_sheet_cell(&sheet, POSTING_SHEETS_SHAPE_WARNING, (const char *const[2]){NULL, "text"},
                        (read_out){snap->page_warning, sizeof snap->page_warning});
    }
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

static void read_tools(const hand_matrix_world *world, hand_matrix_snap *snap) {
    (void)club_life_show(world->post_hex);
    read_copy_cstr(snap->show_text, sizeof snap->show_text, club_life_reply());
    (void)snprintf(read_args, sizeof read_args, "\"action\":\"where\",\"event_id\":\"%s\"", world->event_hex);
    (void)club_life_call("posting", read_args);
    read_copy_cstr(snap->where_text, sizeof snap->where_text, club_life_reply());
    (void)club_life_call("posting", "\"action\":\"alerts\"");
    read_copy_cstr(snap->alerts_raw, sizeof snap->alerts_raw, club_life_reply());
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

static bool read_page_says_held(const hand_matrix_snap *snap) {
    static const char *const denies[] = {"Does not go out", "somebody has to post it", "not sent", "No address",
                                         "switched off", "disabled", "stopped", "missing", "by hand", "too late"};
    static const char *const bad_states[] = {"switched_off", "disabled", "stopped", "too_late",
                                             "not_sent", "by_hand", "needs_help", "taken_back", "gone"};
    if (read_has_any(snap->page_held, denies, 10u) || read_has_any(snap->page_warning, denies, 10u)) return true;
    if (read_has_any(snap->row_more, denies, 10u) || read_has_any(snap->row_warning, denies, 10u)) return true;
    return read_has_any(snap->page_state, bad_states, 9u);
}

static bool read_page_promises(const hand_matrix_snap *snap) {
    static const char *const promises[] = {"Goes out by itself", "Goes out later than planned"};
    bool is_planned = strcmp(snap->page_state, "planned") == 0;
    if (read_has_any(snap->page_held, promises, 2u)) return true;
    if (!is_planned) return false;
    return strcmp(snap->page_label, "Goes out") == 0 || (snap->page_held[0] == '\0' && snap->page_denies == 0u);
}

static void read_classify_page(hand_matrix_snap *snap) {
    snap->page_in_air = strcmp(snap->page_state, "being_sent") == 0 ? 1u : 0u;
    snap->page_by_hand = strcmp(snap->page_state, "by_hand") == 0 ? 1u : 0u;
    snap->page_denies = (read_page_says_held(snap) || snap->page_by_hand != 0u) ? 1u : 0u;
    snap->page_promise = read_page_promises(snap) ? 1u : 0u;
}

static void read_classify_show_where(hand_matrix_snap *snap) {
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
    if (read_has_any(snap->show_text, promises, 4u) && strstr(snap->show_text, "nothing goes out") == NULL) {
        snap->show_promise = 1u;
    } else if (read_has_any(snap->show_text, denies, 23u)) {
        snap->show_denies = 1u;
    }
    if (read_has_any(snap->where_text, promises, 4u) && strstr(snap->where_text, "nothing goes out") == NULL) {
        snap->where_promise = 1u;
    } else if (read_has_any(snap->where_text, denies, 23u)) {
        snap->where_denies = 1u;
    }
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
    read_classify_show_where(snap);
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
    (void)club_life_approve(world->post_hex);
    read_copy_cstr(snap->approve_text, sizeof snap->approve_text, club_life_reply());
    snap->approve_checked = 1u;
}
