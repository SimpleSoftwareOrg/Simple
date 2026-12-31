#include "systems/access/work/access_view/src/access_view_glue.h"
#include "systems/access/work/access_view/tests/access_view_bench.h"

#include <string.h>

static access_view_bench_world g_world;
static access_view_bench_book g_book;
static ev_view_read g_reads[10];
static unsigned char g_payload[CALL_REPLY_BYTES + ROWS_TAIL_MAX];
static char g_rendered[ROWS_TEXT_MAX];

static void access_view_bench_bind_reads(void) {
    g_reads[0] = (ev_view_read){&g_world.members, sizeof g_world.members, 0};
    g_reads[1] = (ev_view_read){&g_world.teams, sizeof g_world.teams, 0};
    g_reads[2] = (ev_view_read){&g_world.invites, sizeof g_world.invites, 0};
    g_reads[3] = (ev_view_read){&g_world.keys, sizeof g_world.keys, 0};
    g_reads[4] = (ev_view_read){&g_world.sessions, sizeof g_world.sessions, 0};
    g_reads[5] = (ev_view_read){&g_world.waiting, sizeof g_world.waiting, 0};
    g_reads[6] = (ev_view_read){&g_world.book, sizeof g_world.book, 0};
    g_reads[7] = (ev_view_read){&g_world.openers, sizeof g_world.openers, 0};
    g_reads[8] = (ev_view_read){&g_world.own.pending, sizeof g_world.own.pending, 0};
    g_reads[9] = (ev_view_read){&g_world.own.taken, sizeof g_world.own.taken, 0};
}

static unsigned char *access_view_bench_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    access_view_bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void access_view_bench_commit(ev_out *out) {
    access_view_bench_book *book = out->host;
    book->commits++;
}

static void *access_view_bench_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0;
    return NULL;
}

access_view_bench_world *access_view_bench_get_world(void) {
    return &g_world;
}

access_view_bench_book *access_view_bench_get_book(void) {
    return &g_book;
}

void access_view_bench_reset(void) {
    memset(&g_world, 0, sizeof g_world);
    memset(&g_book, 0, sizeof g_book);
    g_world.now_us = ACCESS_VIEW_BENCH_T0;
    access_view_bench_bind_reads();
}

void access_view_bench_set_time(int64_t now_us) {
    g_world.now_us = now_us;
}

void access_view_bench_set_null_read(uint32_t index) {
    access_view_bench_bind_reads();
    if (index < 10u) g_reads[index].state = NULL;
}

uint64_t access_view_bench_ref(uint32_t person, uint32_t project) {
    return (uint64_t)person + ((uint64_t)project << 32u);
}

static void access_view_bench_add_act(uint64_t act, uint16_t kind, uint32_t asker, const char *text) {
    uint32_t index = g_world.waiting.count++;
    acts_open *row = &g_world.waiting.rows[index];
    uint16_t length = 0;
    while (text[length] != '\0' && length < ACTS_TEXT_MOST) {
        row->text[length] = text[length];
        length++;
    }
    row->act = act;
    row->until_us = ACCESS_VIEW_BENCH_T0 + ACCESS_VIEW_BENCH_DAY;
    row->asker = asker;
    row->kind = kind;
    row->asker_class = ACTS_ASKER_PERSON;
    row->asking_part = ACTS_PART_MONEY;
    row->text_bytes = length;
}

static void access_view_bench_load_people(void) {
    static const uint32_t ids[6] = {5, 1, 70, 2, 4, 3};
    int64_t since = ACCESS_VIEW_BENCH_T0 - ACCESS_VIEW_BENCH_DAY;
    g_world.members.count = 6;
    for (uint32_t index = 0; index < 6u; index++) {
        g_world.members.rows[index].person = ids[index];
        g_world.members.rows[index].owner = ids[index] == 1u ? 1u : 0u;
    }
    g_world.teams.count = 3;
    g_world.teams.rows[0] = (people_team_row){.since_us = since, .act = 900, .person = 2, .project = 70};
    g_world.teams.rows[1] = (people_team_row){.since_us = since, .act = 901, .person = 5, .project = 70};
    g_world.teams.rows[2] = (people_team_row){.since_us = since, .act = 902, .person = 5, .project = 80};
    g_world.own.taken.count = 2;
    g_world.own.taken.rows[0] = (access_view_took){.act = 900, .reference = access_view_bench_ref(2, 70), .by_person = 1};
    g_world.own.taken.rows[1] = (access_view_took){.act = 901, .reference = access_view_bench_ref(5, 70), .by_person = 3};
    g_world.invites.count = 2;
    g_world.invites.rows[0] = (people_invite){.until_us = ACCESS_VIEW_BENCH_T0 + 6 * ACCESS_VIEW_BENCH_DAY, .invite = 4, .by_person = 1};
    g_world.invites.rows[1] = (people_invite){.until_us = ACCESS_VIEW_BENCH_T0, .invite = 6, .by_person = 1};
}

static void access_view_bench_load_own(void) {
    int64_t used = ACCESS_VIEW_BENCH_T0 - ACCESS_VIEW_BENCH_DAY;
    g_world.keys.count = 4;
    g_world.keys.rows[0] = (passkeys_key){.used_us = used, .key = 10, .person = 1};
    g_world.keys.rows[1] = (passkeys_key){.used_us = used, .key = 11, .person = 1};
    g_world.keys.rows[2] = (passkeys_key){.used_us = used, .key = 50, .person = 5};
    g_world.keys.rows[3] = (passkeys_key){.used_us = 0, .key = 51, .person = 5};
    g_world.sessions.count = 2;
    g_world.sessions.rows[0] = (passkeys_session){
        .until_us = ACCESS_VIEW_BENCH_T0 + 6 * ACCESS_VIEW_BENCH_DAY, .session = 8, .person = 5, .key = 50, .kind = PASSKEYS_BROWSER};
    g_world.sessions.rows[1] = (passkeys_session){
        .until_us = ACCESS_VIEW_BENCH_T0 + 6 * ACCESS_VIEW_BENCH_DAY, .session = 9, .person = 1, .key = 10, .kind = PASSKEYS_BROWSER};
}

static void access_view_bench_load_acts(void) {
    access_view_bench_add_act(500, ACTS_MONEY_LIMIT, 2, "Up to 20 euros in December.");
    g_world.waiting.rows[0].whose = 2;
    access_view_bench_add_act(502, ACTS_NEW_VERSION, 5, "Version 7 of project 70 for everybody.");
    g_world.waiting.rows[1].whose = 70;
    g_world.waiting.rows[1].asker_class = ACTS_ASKER_AGENT;
    g_world.waiting.rows[1].asking_part = ACTS_PART_APPLICATION;
    access_view_bench_add_act(503, ACTS_MACHINE_OUT, 1, "Opener 4, machine 14, is taken out because it is gone.");
    g_world.waiting.rows[2].whose = 0;
    g_world.waiting.rows[2].person = 1;
    g_world.waiting.rows[2].asking_part = ACTS_PART_KEYS;
    access_view_bench_add_act(504, ACTS_MONEY_LIMIT, 2, "Over act.");
    g_world.waiting.rows[3].whose = 2;
    g_world.waiting.rows[3].until_us = ACCESS_VIEW_BENCH_T0;
    access_view_bench_add_act(505, ACTS_NEW_VERSION, 2, "Question act.");
    g_world.waiting.rows[4].whose = 70;
    g_world.waiting.rows[4].asking_part = ACTS_PART_QUESTIONS;
}

static void access_view_bench_load_openers(int64_t changed) {
    g_world.openers.count = 2;
    g_world.openers.rows[0] = (keyring_opener){.added_us = changed, .person = 1, .opener = 1, .machine = 12, .kind = KEYRING_MACHINE};
    g_world.openers.rows[1] = (keyring_opener){.added_us = changed, .person = 1, .opener = 2, .kind = KEYRING_PAPER};
}

static void access_view_bench_load_keys(void) {
    int64_t changed = ACCESS_VIEW_BENCH_T0 - ACCESS_VIEW_BENCH_DAY;
    g_world.book.count = 3;
    g_world.book.rows[0] = (keyring_key){
        .changed_us = changed, .fingerprint = {1, 2, 3, 4}, .person = 1, .version = 2, .key = 3,
        .name_bytes = 8, .name_held = KEYRING_PLAIN, .form = KEYRING_KEY, .action = KEYRING_SET, .copies = 1};
    memcpy(g_world.book.rows[0].name, "MAIL_KEY", 8);
    g_world.book.rows[0].uses[2] = (keyring_use){.last_us = ACCESS_VIEW_BENCH_T0, .times = 1, .version = 2};
    g_world.book.rows[1] = (keyring_key){
        .changed_us = changed, .key = 4, .name_bytes = 10, .name_held = KEYRING_PLAIN, .form = KEYRING_LOGIN,
        .action = KEYRING_FOUND_AT_START, .copies = 1, .stale = 2};
    memcpy(g_world.book.rows[1].name, "BANK_LOGIN", 10);
    g_world.book.rows[2] = (keyring_key){
        .changed_us = changed, .fingerprint = {0xAB, 0xAB, 0xAB, 0xAB, 0xAB, 0xAB, 0xAB, 0xAB},
        .person = 1, .version = 1, .key = 5, .name_bytes = 11, .name_held = KEYRING_SEALED,
        .form = KEYRING_KEY, .action = KEYRING_BACK, .copies = 2};
    memcpy(g_world.book.rows[2].name, "SECRET_NAME", 11);
    access_view_bench_load_openers(changed);
}

void access_view_bench_load_fixture(void) {
    access_view_bench_reset();
    access_view_bench_load_people();
    access_view_bench_load_own();
    access_view_bench_load_acts();
    access_view_bench_load_keys();
}

static void access_view_bench_run_pending_more(const ev_head *head, const unsigned char *payload) {
    if (head->kind == ACCESS_VIEW_SLOT_ACTS_ASKED) {
        acts_asked event;
        memcpy(&event, payload, sizeof event);
        access_view_pending_on_acts_asked(&g_world.own.pending, head, &event);
    } else if (head->kind == ACCESS_VIEW_SLOT_LOOKS_NOTED) {
        looks_noted event;
        memcpy(&event, payload, sizeof event);
        access_view_pending_on_looks_noted(&g_world.own.pending, head, &event);
    }
}

static void access_view_bench_run_pending_fold(const ev_head *head, const unsigned char *payload) {
    if (head->kind == ACCESS_VIEW_SLOT_ANSWERED) {
        access_answered event;
        memcpy(&event, payload, sizeof event);
        access_view_pending_on_access_answered(&g_world.own.pending, head, &event);
    } else if (head->kind == ACCESS_VIEW_SLOT_OPENER_ASKED) {
        keyring_opener_asked event;
        memcpy(&event, payload, sizeof event);
        access_view_pending_on_opener_asked(&g_world.own.pending, head, &event);
    } else if (head->kind == ACCESS_VIEW_SLOT_LOOKS_ASKED) {
        looks_asked event;
        memcpy(&event, payload, sizeof event);
        access_view_pending_on_looks_asked(&g_world.own.pending, head, &event);
    } else {
        access_view_bench_run_pending_more(head, payload);
    }
}

static void access_view_bench_run_folds(const ev_head *head, const unsigned char *payload) {
    access_view_bench_run_pending_fold(head, payload);
    if (head->kind == ACCESS_VIEW_SLOT_ACTS_ACCEPTED) {
        acts_accepted event;
        memcpy(&event, payload, sizeof event);
        access_view_taken_on_acts_accepted(&g_world.own.taken, head, &event);
    } else if (head->kind == ACCESS_VIEW_SLOT_TEAM_LEFT) {
        people_team_left event;
        memcpy(&event, payload, sizeof event);
        access_view_taken_on_team_left(&g_world.own.taken, head, &event);
    }
}

static void access_view_bench_run_handler(const ev_view *view, const ev_head *head, ev_out *out) {
    if (head->kind == ACCESS_VIEW_SLOT_ANSWERED) {
        access_answered event;
        memcpy(&event, g_payload, sizeof event);
        access_view_on_access_answered(view, head, &event, out);
    } else if (head->kind == ACCESS_VIEW_SLOT_ACTS_ASKED) {
        acts_asked event;
        memcpy(&event, g_payload, sizeof event);
        access_view_on_acts_asked(view, head, &event, out);
    } else if (head->kind == ACCESS_VIEW_SLOT_LOOKS_NOTED) {
        looks_noted event;
        memcpy(&event, g_payload, sizeof event);
        access_view_on_looks_noted(view, head, &event, out);
    }
}

static const ev_out_ops access_view_bench_out_ops = {
    .reserve = access_view_bench_reserve,
    .commit = access_view_bench_commit,
    .scratch = access_view_bench_scratch,
};

void access_view_bench_feed_item_run(const access_view_bench_feed_item *item) {
    ev_head head = {.len = item->bytes + item->tail_bytes, .kind = item->kind, .seq = item->seq,
                    .cause = item->cause, .time_us = g_world.now_us};
    ev_view view = {.reads = g_reads, .read_count = 10, .tail = item->tail, .tail_bytes = item->tail_bytes};
    ev_out out = {.ops = &access_view_bench_out_ops, .host = &g_book};
    memset(&g_book, 0, sizeof g_book);
    if (item->bytes > 0u) memcpy(g_payload, item->payload, item->bytes);
    if (item->tail_bytes > 0u) memcpy(g_payload + item->bytes, item->tail, item->tail_bytes);
    access_view_bench_run_handler(&view, &head, &out);
    access_view_bench_run_folds(&head, g_payload);
}

static uint32_t access_view_bench_size_of(uint16_t kind) {
    switch (kind) {
    case ACCESS_VIEW_BENCH_SLOT_ANSWERED: return sizeof(access_answered);
    case ACCESS_VIEW_BENCH_SLOT_ACTS_ASKED: return sizeof(acts_asked);
    case ACCESS_VIEW_BENCH_SLOT_ACTS_ACCEPTED: return sizeof(acts_accepted);
    case ACCESS_VIEW_BENCH_SLOT_TEAM_LEFT: return sizeof(people_team_left);
    case ACCESS_VIEW_BENCH_SLOT_OPENER_ASKED: return sizeof(keyring_opener_asked);
    case ACCESS_VIEW_BENCH_SLOT_LOOKS_ASKED: return sizeof(looks_asked);
    case ACCESS_VIEW_BENCH_SLOT_LOOKS_NOTED: return sizeof(looks_noted);
    default: return 0u;
    }
}

void access_view_bench_feed(uint16_t kind, uint64_t seq, uint64_t cause, const void *payload) {
    access_view_bench_feed_item item = {.kind = kind, .seq = seq, .cause = cause, .payload = payload,
                                        .bytes = access_view_bench_size_of(kind)};
    access_view_bench_feed_item_run(&item);
}

void access_view_bench_call(const access_answered *answered, const char *tail, uint32_t tail_bytes) {
    access_view_bench_feed_item item = {.kind = ACCESS_VIEW_BENCH_SLOT_ANSWERED, .seq = 10, .cause = 5,
                                        .payload = answered, .bytes = sizeof *answered,
                                        .tail = (const unsigned char *)tail, .tail_bytes = tail_bytes};
    access_view_bench_feed_item_run(&item);
}

void access_view_bench_ask_list(uint16_t tool, uint32_t person, uint8_t caller, uint64_t after) {
    access_answered answered = {.call = {.ticket = {.conn = 77, .person = person, .tool = tool, .caller = caller},
                                         .address = {.system = 1, .slot = 1}},
                                .number = after, .outcome = ACCESS_LIST};
    access_view_bench_call(&answered, "", 0u);
}

void access_view_bench_ask_data(uint16_t tool, uint32_t person, uint8_t caller, uint64_t after) {
    access_answered answered = {.call = {.ticket = {.conn = ACCESS_VIEW_BENCH_LOOK | 77u, .person = person,
                                                    .tool = tool, .caller = caller},
                                         .address = {.system = 1, .slot = 1}},
                                .number = after, .outcome = ACCESS_LIST};
    access_view_bench_call(&answered, "", 0u);
}

bool access_view_bench_reply_fixed(call_reply *fixed) {
    if (g_book.commits != 1u || g_book.reserved_bytes < CALL_REPLY_BYTES) return false;
    memcpy(fixed, g_book.bytes, sizeof *fixed);
    return fixed->bytes == g_book.reserved_bytes - CALL_REPLY_BYTES;
}

const unsigned char *access_view_bench_tail(uint32_t *bytes) {
    call_reply fixed;
    if (!access_view_bench_reply_fixed(&fixed)) return NULL;
    *bytes = fixed.bytes;
    return g_book.bytes + CALL_REPLY_BYTES;
}

bool access_view_bench_render(char *place, size_t capacity, core_str_t *shown) {
    call_reply fixed;
    core_buf_t buffer;
    if (!access_view_bench_reply_fixed(&fixed)) return false;
    if (!core_buf_init(&buffer, place, capacity)) return false;
    if (rows_render(g_book.bytes + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *shown = core_buf_str(&buffer);
    return true;
}

bool access_view_bench_text_is(const char *expected, bool is_error, uint64_t conn) {
    call_reply fixed;
    core_str_t shown;
    if (!access_view_bench_reply_fixed(&fixed)) return false;
    if (fixed.conn != conn || fixed.is_error != (is_error ? 1u : 0u) || fixed.overflow != 0u) return false;
    if (!access_view_bench_render(g_rendered, sizeof g_rendered, &shown)) return false;
    return core_str_eq(shown, core_str_from_cstr(expected));
}

bool access_view_bench_page_is(const char *first, const char *last) {
    core_str_t end = core_str_from_cstr(last);
    core_str_t shown;
    if (!access_view_bench_render(g_rendered, sizeof g_rendered, &shown) || shown.len > ACCESS_VIEW_TEXT_BUDGET) return false;
    if (shown.len < end.len || !core_str_starts_with(shown, core_str_from_cstr(first))) return false;
    return core_str_eq((core_str_t){shown.ptr + (shown.len - end.len), end.len}, end);
}

void access_view_bench_fill_long_acts(uint32_t count, uint64_t first_act, uint16_t text_len) {
    uint16_t length = text_len > ACTS_TEXT_MOST ? ACTS_TEXT_MOST : text_len;
    g_world.waiting.count = count;
    for (uint32_t index = 0; index < count; index++) {
        acts_open *row = &g_world.waiting.rows[index];
        memset(row, 0, sizeof *row);
        row->act = first_act + index;
        row->until_us = ACCESS_VIEW_BENCH_T0 + ACCESS_VIEW_BENCH_DAY;
        row->asker = 1;
        row->kind = ACTS_NEW_OWNER;
        row->asker_class = ACTS_ASKER_PERSON;
        row->asking_part = ACTS_PART_PEOPLE;
        row->text_bytes = length;
        memset(row->text, 'x', length);
    }
}

void access_view_bench_fill_sessions(uint32_t count, uint32_t first_session) {
    g_world.sessions.count = count;
    for (uint32_t index = 0; index < count; index++) {
        g_world.sessions.rows[index] = (passkeys_session){.until_us = ACCESS_VIEW_BENCH_T0 + 6 * ACCESS_VIEW_BENCH_DAY,
                                                          .session = first_session + index, .person = 1, .key = 10, .kind = PASSKEYS_BROWSER};
    }
}

void access_view_bench_corrupt_counts(void) {
    g_world.members.count = UINT32_MAX;
    g_world.teams.count = UINT32_MAX;
    g_world.invites.count = UINT32_MAX;
    g_world.keys.count = UINT32_MAX;
    g_world.sessions.count = UINT32_MAX;
    g_world.waiting.count = UINT32_MAX;
    g_world.book.count = UINT32_MAX;
    g_world.openers.count = UINT32_MAX;
    g_world.own.taken.count = UINT32_MAX;
}
