#include <string.h>

#include "lib/base/core/units.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/notice_setup/src/notice_setup_internal.h"

enum { CLOCK_MARK_AT = sizeof "00" - 1u, CLOCK_MINUTE_AT, CLOCK_CHARS = sizeof "00:00" - 1u };

static const char *const SETUP_KEYS[6] = {"kind", "daily", "quiet_from", "quiet_to", "chat", "enabled"};
static const char BAD_TIMES[] = "Refused: daily, quiet_from and quiet_to are times like 09:30, and daily must not be in the quiet hours.\n";

static void fill_reply(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, 0u);
    rows_text(builder, 0u, *text);
}

void notice_setup_send(ev_out *out, uint64_t conn, core_str_t text, uint8_t is_error) {
    rows_reply reply = {.fill = fill_reply, .subject = &text, .is_error = is_error};
    call_reply fixed;
    uint32_t tail_bytes = rows_prepare(&reply, conn, &fixed);
    unsigned char *tail;
    if (tail_bytes > CALL_REPLY_MAX) return;
    tail = notice_setup_emit_call_reply(out, &fixed, tail_bytes);
    if (tail == NULL) return;
    rows_fill(&reply, tail, tail_bytes);
    ev_commit(out);
}

static void finish(const notice_setup_run *run, notice_setup_end end) {
    const call_ticket *ticket = &run->call->ticket;
    const editorial_setup_audited audit = {.call_conn = ticket->conn, .person = ticket->person, .action = ticket->tool,
                                           .caller = ticket->caller, .setting_kind = NOTICE_SETUP_SETTING_KIND,
                                           .outcome = end.outcome, .reason = end.reason};
    notice_setup_emit_setup_audited(run->out, &audit);
    notice_setup_send(run->out, ticket->conn, (core_str_t){.ptr = run->reply.data, .len = run->reply.used},
                      end.outcome == EDITORIAL_SETUP_OUTCOME_ALLOWED ? 0u : 1u);
}

static void refuse(notice_setup_run *run, notice_setup_end end, const char *text) {
    posting_view_buf_cstr(&run->reply, text);
    finish(run, end);
}

static uint32_t digit_of(char text) {
    return (uint32_t)((unsigned char)text - (unsigned char)'0');
}

static bool digit_pair(const char *text, uint32_t limit, uint32_t *value) {
    uint32_t tens = digit_of(text[0]);
    uint32_t ones = digit_of(text[1]);
    if (tens >= CORE_DECIMAL_BASE || ones >= CORE_DECIMAL_BASE) return false;
    *value = tens * CORE_DECIMAL_BASE + ones;
    return *value < limit;
}

static bool read_clock(notice_setup_run *run, const char *name, uint16_t *minute) {
    const args_field field = {.name = name, .missing = NULL, .wrong = BAD_TIMES, .bad = BAD_TIMES};
    core_str_t text = {0};
    uint32_t hours = 0u;
    uint32_t minutes = 0u;
    if (args_value(&run->reader, name) == NULL) return true;
    if (args_string(&run->reader, &field, &text) != ARGS_GIVEN || text.len != CLOCK_CHARS || text.ptr[CLOCK_MARK_AT] != ':') return false;
    if (!digit_pair(text.ptr, CORE_HOURS_PER_DAY, &hours) || !digit_pair(text.ptr + CLOCK_MINUTE_AT, CORE_MINUTES_PER_HOUR, &minutes)) return false;
    minutes += hours * CORE_MINUTES_PER_HOUR;
    memcpy(minute, &minutes, sizeof *minute);
    return true;
}

bool notice_setup_times(notice_setup_run *run, editorial_notices_set *settings) {
    return read_clock(run, "daily", &settings->daily_min) && read_clock(run, "quiet_from", &settings->quiet_from_min) &&
           read_clock(run, "quiet_to", &settings->quiet_to_min) && notices_times_valid(settings);
}

static bool same_settings(const editorial_notices_set *left, const editorial_notices_set *right) {
    return left->daily_min == right->daily_min && left->quiet_from_min == right->quiet_from_min &&
           left->quiet_to_min == right->quiet_to_min && left->chat_id == right->chat_id && left->enabled == right->enabled;
}

static bool may_apply(notice_setup_run *run) {
    const args_keys keys = {.names = SETUP_KEYS, .count = 6u};
    if (!posting_setup_is_owner(run->owners, &run->call->ticket)) {
        refuse(run, (notice_setup_end){EDITORIAL_SETUP_OUTCOME_REFUSED, NOTICE_SETUP_REASON_NOT_OWNER},
               "Refused: only an active owner may use posting setup actions.\n");
        return false;
    }
    args_known(&run->reader, &keys);
    if (args_failing(&run->reader)) {
        refuse(run, (notice_setup_end){EDITORIAL_SETUP_OUTCOME_INVALID, NOTICE_SETUP_REASON_BAD_ARGS},
               "Refused: notices takes only daily, quiet_from, quiet_to, chat and enabled.\n");
        return false;
    }
    return true;
}

static bool take_set(notice_setup_run *run, const editorial_notices_set *event) {
    static const ev_head head = {.len = EDITORIAL_NOTICES_SET_BYTES};
    if (!notice_setup_emit_notices_set(run->out, event)) return false;
    notices_state_on_notices_set(&run->scratch->after, &head, event);
    return true;
}

static bool write_change(notice_setup_run *run, const editorial_notices_set *before, const editorial_notices_set *after) {
    const notices_state *now = &run->scratch->after;
    run->scratch->after = *run->facts.state;
    if (!same_settings(before, after) && !take_set(run, after)) return false;
    if (after->enabled != 0u || args_value(&run->reader, "enabled") == NULL || now->comes_back == NOTICES_STAYS_OFF) return true;
    return take_set(run, after);
}

static void apply(notice_setup_run *run) {
    const editorial_notices_set before = notices_settings(run->facts.state);
    editorial_notices_set after = before;
    const char *why;
    if (!may_apply(run)) return;
    if (!notice_setup_times(run, &after)) {
        refuse(run, (notice_setup_end){EDITORIAL_SETUP_OUTCOME_INVALID, NOTICE_SETUP_REASON_OUT_OF_RANGE}, BAD_TIMES);
        return;
    }
    why = notice_setup_switch(run, &before, &after);
    if (why != NULL) {
        refuse(run, (notice_setup_end){EDITORIAL_SETUP_OUTCOME_INVALID, NOTICE_SETUP_REASON_OUT_OF_RANGE}, why);
        return;
    }
    after.person = run->call->ticket.person;
    if (!write_change(run, &before, &after)) return;
    notice_setup_show(run, &after);
    finish(run, (notice_setup_end){EDITORIAL_SETUP_OUTCOME_ALLOWED, NOTICE_SETUP_REASON_OK});
}

static bool is_ours(const ev_view *view, const call_request *event) {
    const call_ticket *ticket = &event->ticket;
    if (event->address.system != ev_view_system(view) || event->address.slot != ev_view_base(view) / EV_SCOPE_KINDS) return false;
    if (ticket->tool != POSTING_SETUP_TOOL_RULE || ticket->reserved != 0u || event->args_bytes > CALL_ARGS_MAX) return false;
    return ticket->caller >= CALL_CALLER_PERSON && ticket->caller <= CALL_CALLER_LOGGED;
}

static bool read_facts(notice_setup_run *run, const ev_view *view, const ev_head *head) {
    notices_facts *facts = &run->facts;
    facts->words = (posting_view_facts){.alerts = notice_setup_read_alerts(view), .content = notice_setup_read_content(view),
                                        .posts = notice_setup_read_posts(view), .pubs = notice_setup_read_pubs(view),
                                        .drafting = notice_setup_read_drafting(view), .rules = notice_setup_read_rules(view),
                                        .follow = notice_setup_read_follow(view), .marks = notice_setup_read_marks(view)};
    facts->access = notice_setup_read_access(view);
    facts->state = notice_setup_read_notices(view);
    facts->now_us = ev_time_known(head) ? head->time_us : 0;
    facts->words.now_utc = posting_view_utc(facts->now_us);
    return notices_ready(facts);
}

static bool load(notice_setup_run *run, const ev_view *view, const ev_head *head) {
    uint32_t room = 0u;
    uint32_t tail_bytes = 0u;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    run->scratch = ev_scratch(run->out, &room);
    run->owners = notice_setup_read_owners(view);
    if (run->scratch == NULL || room < sizeof *run->scratch || run->owners == NULL || tail == NULL) return false;
    if (tail_bytes != run->call->args_bytes || !read_facts(run, view, head)) return false;
    CORE_ARENA_START(&run->arena, run->scratch->arena);
    run->reply = (posting_view_buf){.data = run->scratch->reply, .cap = sizeof run->scratch->reply};
    return core_buf_init(&run->text, run->scratch->text, sizeof run->scratch->text - 1u) &&
           args_open(&run->reader, &run->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &run->text);
}

static bool is_notices(notice_setup_run *run) {
    const args_field field = {.name = "kind", .missing = "", .wrong = "", .bad = ""};
    core_str_t kind = {0};
    return args_string(&run->reader, &field, &kind) == ARGS_GIVEN && core_str_eq(kind, core_str_from_cstr("notices"));
}

void notice_setup_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    notice_setup_run run = {.call = event, .out = out};
    if (!is_ours(view, event) || !load(&run, view, head) || !is_notices(&run)) return;
    apply(&run);
}
