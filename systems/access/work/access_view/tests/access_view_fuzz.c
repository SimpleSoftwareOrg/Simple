#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/access/work/access_view/tests/access_view_fuzz_model.h"

typedef struct fuzz_cursor { const uint8_t *data; size_t size; size_t pos; } fuzz_cursor;
typedef struct fuzz_pending { uint64_t conn; uint64_t call; uint64_t middle; } fuzz_pending;
typedef struct fuzz_ids { uint64_t values[128]; uint32_t count; } fuzz_ids;
typedef struct fuzz_prefix { uint16_t tool; const char *text; } fuzz_prefix;

static fuzz_pending g_pending;
static access_view_fuzz_taken g_taken;
static char g_fuzz_text[ROWS_TEXT_MAX];
static char g_reply_want[256];
static fuzz_ids g_text_ids;
static fuzz_ids g_data_ids;

static uint8_t fuzz_byte(fuzz_cursor *cursor) {
    return cursor->pos < cursor->size ? cursor->data[cursor->pos++] : 0u;
}

static bool fuzz_has_bytes(const unsigned char *hay, uint32_t bytes, const char *needle) {
    size_t len = strlen(needle);
    if (len == 0u || bytes < len) return false;
    for (uint32_t offset = 0; offset <= bytes - (uint32_t)len; offset++) {
        if (memcmp(hay + offset, needle, len) == 0) return true;
    }
    return false;
}

static void fuzz_model_accept(uint64_t act, uint64_t ref, uint32_t person, uint16_t kind) {
    if (kind != ACTS_INTO_TEAM) return;
    for (uint32_t idx = 0; idx < g_taken.count; idx++) {
        if (g_taken.ref[idx] != ref) continue;
        g_taken.act[idx] = act;
        g_taken.by_person[idx] = person;
        return;
    }
    if (g_taken.count >= ACCESS_VIEW_TAKEN_MOST) {
        memmove(g_taken.act, g_taken.act + 1, (ACCESS_VIEW_TAKEN_MOST - 1u) * sizeof(uint64_t));
        memmove(g_taken.ref, g_taken.ref + 1, (ACCESS_VIEW_TAKEN_MOST - 1u) * sizeof(uint64_t));
        memmove(g_taken.by_person, g_taken.by_person + 1, (ACCESS_VIEW_TAKEN_MOST - 1u) * sizeof(uint32_t));
        g_taken.count = ACCESS_VIEW_TAKEN_MOST - 1u;
    }
    uint32_t slot = g_taken.count++;
    g_taken.act[slot] = act;
    g_taken.ref[slot] = ref;
    g_taken.by_person[slot] = person;
}

static void fuzz_model_leave(uint32_t person, uint32_t project) {
    uint64_t ref = (uint64_t)person + ((uint64_t)project << 32u);
    for (uint32_t idx = 0; idx < g_taken.count; idx++) {
        if (g_taken.ref[idx] != ref) continue;
        g_taken.count--;
        g_taken.act[idx] = g_taken.act[g_taken.count];
        g_taken.ref[idx] = g_taken.ref[g_taken.count];
        g_taken.by_person[idx] = g_taken.by_person[g_taken.count];
        return;
    }
}

static void fuzz_step_waits(fuzz_cursor *cursor, uint64_t seq, uint64_t cause) {
    uint64_t conn = 100u + fuzz_byte(cursor);
    access_answered event = {.call = {.ticket = {.conn = conn, .person = 1, .tool = ACCESS_TOOL_TEAM_ADD,
                                                 .caller = CALL_CALLER_PERSON}}, .outcome = ACCESS_WAITS};
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ANSWERED, seq, cause, &event);
    if (access_view_bench_get_book()->commits != 0u) abort();
    g_pending = (fuzz_pending){conn, cause, 0};
}

static void fuzz_step_act(fuzz_cursor *cursor, uint64_t seq, uint64_t cause) {
    uint8_t part = (uint8_t)(1u + fuzz_byte(cursor) % 5u);
    acts_asked event = {.asking_part = part};
    bool answers = g_pending.call != 0u && (part == ACTS_PART_PEOPLE || part == ACTS_PART_KEYS) &&
                   (cause == g_pending.call || (g_pending.middle != 0u && cause == g_pending.middle));
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ASKED, seq, cause, &event);
    if (access_view_bench_get_book()->commits != (answers ? 1u : 0u)) abort();
    if (!answers) return;
    snprintf(g_reply_want, sizeof g_reply_want,
             "This waits for a touch: open /door/act/%" PRIu64 " and touch a passkey. Nothing happens before that.\n", seq);
    if (!access_view_bench_text_is(g_reply_want, false, g_pending.conn)) abort();
    g_pending = (fuzz_pending){0};
}

static void fuzz_step_look_noted(fuzz_cursor *cursor, uint64_t seq, uint64_t cause) {
    uint64_t asked = fuzz_byte(cursor) % 46u;
    uint32_t event_num = fuzz_byte(cursor);
    uint16_t system_num = (uint16_t)(1u + fuzz_byte(cursor) % 5u);
    uint8_t answer = (uint8_t)(1u + fuzz_byte(cursor) % 3u);
    looks_noted event = {.asked = asked, .event = event_num, .system = system_num, .answer = answer};
    bool answers = g_pending.middle != 0u && asked == g_pending.middle;
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_LOOKS_NOTED, seq, cause, &event);
    if (access_view_bench_get_book()->commits != (answers ? 1u : 0u)) abort();
    if (!answers) return;
    if (answer == 1u) {
        snprintf(g_reply_want, sizeof g_reply_want,
                 "The content of event %" PRIu32 " in system %" PRIu16 " is open. The look is noted as number %" PRIu64 ".\n",
                 event_num, system_num, seq);
    } else if (answer == 2u) {
        snprintf(g_reply_want, sizeof g_reply_want,
                 "Only the shape of event %" PRIu32 " in system %" PRIu16 " may be seen. The look is noted as number %" PRIu64 ".\n",
                 event_num, system_num, seq);
    } else {
        snprintf(g_reply_want, sizeof g_reply_want,
                 "Refused: the content of event %" PRIu32 " in system %" PRIu16 " stays closed. The try is noted as number %" PRIu64 ".\n",
                 event_num, system_num, seq);
    }
    if (!access_view_bench_text_is(g_reply_want, answer == 3u, g_pending.conn)) abort();
    g_pending = (fuzz_pending){0};
}

static void fuzz_step_middle(uint16_t slot, uint64_t seq, uint64_t cause) {
    looks_asked looks_ev = {0};
    keyring_opener_asked opener_ev = {0};
    access_view_bench_feed(slot, seq, cause, slot == ACCESS_VIEW_BENCH_SLOT_LOOKS_ASKED ? (const void *)&looks_ev : (const void *)&opener_ev);
    if (g_pending.call != 0u && cause == g_pending.call) g_pending.middle = seq;
}

static void fuzz_step_team(fuzz_cursor *cursor, uint64_t seq, uint64_t cause, bool join) {
    uint32_t person = 1u + fuzz_byte(cursor) % 8u;
    uint32_t project = 70u + fuzz_byte(cursor) % 4u;
    if (join) {
        uint16_t kind = (fuzz_byte(cursor) & 1u) != 0u ? ACTS_INTO_TEAM : ACTS_KEY;
        uint64_t ref = access_view_bench_ref(person, project);
        acts_accepted event = {.act = seq, .reference = ref, .person = person, .kind = kind};
        access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ACCEPTED, seq, cause, &event);
        fuzz_model_accept(seq, ref, person, kind);
        return;
    }
    people_team_left event = {.person = person, .project = project};
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_TEAM_LEFT, seq, cause, &event);
    fuzz_model_leave(person, project);
}

static void fuzz_step_one(fuzz_cursor *cursor, uint64_t seq) {
    uint8_t pick = (uint8_t)(fuzz_byte(cursor) % 7u);
    uint64_t cause = fuzz_byte(cursor) % (seq + 1u);
    if (pick == 0u) fuzz_step_waits(cursor, seq, cause);
    else if (pick == 1u) fuzz_step_act(cursor, seq, cause);
    else if (pick == 2u) fuzz_step_middle(ACCESS_VIEW_BENCH_SLOT_LOOKS_ASKED, seq, cause);
    else if (pick == 3u) fuzz_step_middle(ACCESS_VIEW_BENCH_SLOT_OPENER_ASKED, seq, cause);
    else if (pick == 4u) fuzz_step_look_noted(cursor, seq, cause);
    else fuzz_step_team(cursor, seq, cause, pick == 5u);
}

static bool fuzz_parse_u64(core_str_t text, size_t pos, uint64_t *out) {
    uint64_t value = 0;
    size_t start = pos;
    while (pos < text.len && text.ptr[pos] >= '0' && text.ptr[pos] <= '9') value = value * 10u + (uint64_t)(text.ptr[pos++] - '0');
    *out = value;
    return pos > start;
}

static bool fuzz_match_prefix(core_str_t rest, const char *prefix, uint64_t *out) {
    size_t len = strlen(prefix);
    return rest.len >= len && memcmp(rest.ptr, prefix, len) == 0 && fuzz_parse_u64(rest, len, out);
}

static bool fuzz_line_id(core_str_t rest, uint16_t tool, uint64_t *out) {
    static const fuzz_prefix table[9] = {
        {0, "Person "}, {1, "Project "}, {2, "Invitation "}, {9, "Passkey "}, {11, "Session "},
        {13, "Act "}, {15, "Key "}, {15, "Login "}, {16, "Opener "},
    };
    for (uint32_t idx = 0; idx < 9u; idx++) {
        if (table[idx].tool == tool && fuzz_match_prefix(rest, table[idx].text, out)) return true;
    }
    return false;
}

static void fuzz_collect_page_ids(core_str_t shown, uint16_t tool, fuzz_ids *ids) {
    for (size_t pos = 0; pos < shown.len;) {
        uint64_t value = 0;
        core_str_t rest = {shown.ptr + pos, shown.len - pos};
        size_t end = core_str_find(rest, core_str_from_cstr("\n"));
        if (fuzz_line_id(rest, tool, &value) && ids->count < 128u) ids->values[ids->count++] = value;
        if (end == CORE_NPOS) break;
        pos += end + 1u;
    }
}

static bool fuzz_next_after(core_str_t shown, uint16_t tool, uint64_t *after) {
    core_str_t mark = core_str_from_cstr(" more; ask again with after ");
    size_t pos = core_str_find(shown, mark);
    bool walks = tool == 0u || tool == 1u || tool == 13u || tool == 15u;
    return walks && pos != CORE_NPOS && fuzz_parse_u64(shown, pos + mark.len, after);
}

static void fuzz_collect_all_ids(const access_view_fuzz_query *query, uint64_t start_after, fuzz_ids *ids, uint64_t *head_out) {
    core_str_t shown;
    call_reply fixed;
    uint64_t after = start_after;
    ids->count = 0;
    for (uint32_t page = 0; page < 16u; page++) {
        access_view_bench_ask_list(query->tool, query->person, query->caller, after);
        if (!access_view_bench_reply_fixed(&fixed) || fixed.overflow != 0u) abort();
        if (!access_view_bench_render(g_fuzz_text, sizeof g_fuzz_text, &shown)) abort();
        if (core_str_find(shown, core_str_from_cstr("SECRET_NAME")) != CORE_NPOS) abort();
        if (page == 0u && !fuzz_parse_u64(shown, 0, head_out)) abort();
        fuzz_collect_page_ids(shown, query->tool, ids);
        if (!fuzz_next_after(shown, query->tool, &after)) break;
    }
}

static void fuzz_verify_data_ids(const rows_data *data, uint32_t tail_bytes, const rows_table *table) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    g_data_ids.count = 0;
    while (rows_data_next(data, &place)) {
        uint64_t value = 0;
        if (!fuzz_parse_u64(rows_data_text(data, place, core_str_from_cstr("id"), digits), 0, &value)) abort();
        if (g_data_ids.count < 128u) g_data_ids.values[g_data_ids.count++] = value;
    }
    if (g_data_ids.count > g_text_ids.count) abort();
    for (uint32_t idx = 0; idx < g_data_ids.count; idx++) {
        if (g_data_ids.values[idx] != g_text_ids.values[idx]) abort();
    }
    if (g_data_ids.count + rows_data_rest(data, (rows_place){0, tail_bytes}, table->shape) != g_text_ids.count) abort();
}

static void fuzz_check_data(const access_view_fuzz_query *query) {
    const rows_table *table = access_view_table_of(query->tool);
    call_reply fixed;
    uint32_t tail_bytes = 0;
    rows_data data;
    rows_place found = {0};
    access_view_bench_ask_data(query->tool, query->person, query->caller, query->after);
    if (!access_view_bench_reply_fixed(&fixed) || fixed.overflow != 0u) abort();
    const unsigned char *tail = access_view_bench_tail(&tail_bytes);
    if (tail == NULL || !rows_data_open(&data, tail, tail_bytes, table)) abort();
    if (rows_data_unnamed(&data, &found) || rows_data_idless(&data, &found)) abort();
    if (fuzz_has_bytes(tail, tail_bytes, "SECRET_NAME")) abort();
    if (query->caller != CALL_CALLER_PERSON && fixed.rows != 0u) abort();
    fuzz_verify_data_ids(&data, tail_bytes, table);
}

static void fuzz_check_list(const access_view_fuzz_query *query) {
    core_str_t shown;
    core_str_t want = access_view_fuzz_model_render(query, &g_taken);
    call_reply fixed;
    uint64_t head = 0;
    access_view_bench_ask_list(query->tool, query->person, query->caller, query->after);
    if (!access_view_bench_reply_fixed(&fixed) || fixed.overflow != 0u) abort();
    if (!access_view_bench_render(g_fuzz_text, sizeof g_fuzz_text, &shown)) abort();
    if (!core_str_eq(shown, want) || core_str_find(shown, core_str_from_cstr("SECRET_NAME")) != CORE_NPOS) abort();
    if (query->caller != CALL_CALLER_PERSON && !core_str_starts_with(shown, core_str_from_cstr("0 "))) abort();
    fuzz_collect_all_ids(query, 0, &g_text_ids, &head);
    if (head != g_text_ids.count) abort();
    fuzz_collect_all_ids(query, query->after, &g_text_ids, &head);
    fuzz_check_data(query);
}

static void fuzz_check_state(void) {
    const access_view_state *own = &access_view_bench_get_world()->own;
    if (own->pending.conn != g_pending.conn || own->pending.call != g_pending.call) abort();
    if (own->pending.middle != g_pending.middle || own->taken.count != g_taken.count) abort();
    for (uint32_t idx = 0; idx < g_taken.count; idx++) {
        if (own->taken.rows[idx].act != g_taken.act[idx]) abort();
        if (own->taken.rows[idx].reference != g_taken.ref[idx]) abort();
        if (own->taken.rows[idx].by_person != g_taken.by_person[idx]) abort();
    }
}

static void fuzz_setup_world(fuzz_cursor *cursor) {
    access_view_bench_world *world = access_view_bench_get_world();
    uint8_t flags = fuzz_byte(cursor);
    access_view_bench_load_fixture();
    if ((flags & 1u) != 0u) {
        world->sessions.rows[2] = (passkeys_session){
            .until_us = ACCESS_VIEW_BENCH_T0, .session = 12, .person = 1, .key = 10, .kind = PASSKEYS_BROWSER};
        world->sessions.count = 3;
    }
    if ((flags & 6u) == 2u) {
        world->members.count = 42;
        for (uint32_t idx = 0; idx < 42u; idx++) world->members.rows[idx] = (people_person){.person = idx + 1u, .owner = idx == 0u ? 1u : 0u};
    } else if ((flags & 6u) == 4u) {
        access_view_bench_fill_long_acts(34, 600, 2048);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint16_t tools[8] = {0, 1, 2, 9, 11, 13, 15, 16};
    fuzz_cursor cursor = {data, size, 0};
    fuzz_setup_world(&cursor);
    const access_view_taken *taken = &access_view_bench_get_world()->own.taken;
    g_pending = (fuzz_pending){0};
    memset(&g_taken, 0, sizeof g_taken);
    g_taken.count = taken->count;
    for (uint32_t idx = 0; idx < taken->count && idx < ACCESS_VIEW_TAKEN_MOST; idx++) {
        g_taken.act[idx] = taken->rows[idx].act;
        g_taken.ref[idx] = taken->rows[idx].reference;
        g_taken.by_person[idx] = taken->rows[idx].by_person;
    }
    uint32_t steps = fuzz_byte(&cursor) % 41u;
    for (uint32_t step = 1; step <= steps; step++) fuzz_step_one(&cursor, step);
    fuzz_check_state();
    access_view_fuzz_query query = {tools[fuzz_byte(&cursor) % 8u], fuzz_byte(&cursor) % 8u, (uint8_t)(1u + fuzz_byte(&cursor) % 5u), fuzz_byte(&cursor)};
    fuzz_check_list(&query);
    return 0;
}
