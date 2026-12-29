#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/edit_fact/edit_fact.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/posting_length/posting_length.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

typedef struct posting_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} posting_ask_work;

typedef void (*posting_ask_tool_fn)(const posting_ask_run *run);

static const posting_ask_tool_fn POSTING_ASK_HANDLERS[POSTING_TOOLS] = {
    [POSTING_TOOL_WAITING] = posting_ask_do_waiting,
    [POSTING_TOOL_SHOW] = posting_ask_do_show,
    [POSTING_TOOL_EDIT] = posting_ask_do_edit,
    [POSTING_TOOL_APPROVE] = posting_ask_do_approve,
    [POSTING_TOOL_APPROVE_PERIOD] = posting_ask_do_approve_period,
    [POSTING_TOOL_REJECT] = posting_ask_do_reject,
    [POSTING_TOOL_WITHDRAW] = posting_ask_do_withdraw,
    [POSTING_TOOL_SCHEDULE] = posting_ask_do_schedule,
    [POSTING_TOOL_WHERE] = posting_ask_do_where,
};

static bool address_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    if (system < 1u || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool facts_are_whole(const posting_ask_facts *facts) {
    const void *const books[] = {facts->access, facts->posts, facts->pubs, facts->follow, facts->marks,
                                 facts->alerts, facts->content, facts->schedule, facts->drafting,
                                 facts->rules, facts->week_batch};
    for (size_t index = 0u; index < sizeof books / sizeof books[0]; index++) {
        if (books[index] == NULL) return false;
    }
    return true;
}

static bool load_facts(const ev_view *view, ev_out *out, posting_ask_run *run) {
    uint32_t bytes = 0;
    run->scratch = ev_scratch(out, &bytes);
    run->facts = (posting_ask_facts){
        .access = posting_ask_read_access(view),
        .posts = posting_ask_read_posts(view),
        .pubs = posting_ask_read_pubs(view),
        .drafting = posting_ask_read_drafting(view),
        .rules = posting_ask_read_rules(view),
        .content = posting_ask_read_content(view),
        .schedule = posting_ask_read_schedule(view),
        .week_batch = posting_ask_read_week_batch(view),
        .follow = posting_ask_read_follow(view),
        .marks = posting_ask_read_marks(view),
        .alerts = posting_ask_read_alerts(view),
    };
    return run->scratch != NULL && bytes >= sizeof *run->scratch && facts_are_whole(&run->facts);
}

static bool open_reader(posting_ask_work *work, const ev_view *view, posting_ask_run *run) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail == NULL || tail_bytes != run->call->args_bytes) return false;
    (void)core_arena_init(&work->arena, run->scratch->arena, sizeof run->scratch->arena);
    (void)core_buf_init(&work->text, run->scratch->text, sizeof run->scratch->text);
    run->reader = &work->reader;
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static void run_known_tool(const posting_ask_run *run) {
    if (run->action == POSTING_TOOL_ALERTS) { posting_ask_do_waiting(run); return; }
    if (run->action == POSTING_TOOL_WAITING_ALL) { posting_ask_do_waiting_all(run); return; }
    if (run->action == POSTING_TOOL_CLEAR) { posting_ask_do_clear(run); return; }
    if (run->action == POSTING_TOOL_RESOLVE) { posting_ask_do_resolve(run); return; }
    POSTING_ASK_HANDLERS[run->call->ticket.tool](run);
}

static void refuse_unread(const ev_view *view, const posting_ask_run *run, posting_ask_work *work) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    core_str_t args = {.ptr = (const char *)tail, .len = tail_bytes};
    if (run->action == POSTING_TOOL_EDIT && tail != NULL && tail_bytes == run->call->args_bytes &&
        posting_request_text_not_utf8(args, &work->arena)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_REFUSED, POSTING_REASON_INVALID_UTF8);
        return;
    }
    posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
}

static void dispatch_call(const ev_view *view, posting_ask_run *run, posting_ask_work *work) {
    uint8_t denied;
    if (!load_facts(view, run->out, run)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_BROKEN, POSTING_REASON_UNAVAILABLE);
        return;
    }
    if (!posting_ask_tool_known(run->call->ticket.tool)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_REFUSED, POSTING_REASON_UNKNOWN_TOOL);
        return;
    }
    denied = posting_ask_authorize(run->facts.access, &run->call->ticket, run->action);
    if (denied != POSTING_REASON_OK) { posting_ask_refuse(run, NULL, POSTING_OUTCOME_REFUSED, denied); return; }
    if (!open_reader(work, view, run)) { refuse_unread(view, run, work); return; }
    run_known_tool(run);
}

void posting_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    posting_ask_work work;
    uint8_t action = POSTING_TOOL_UNKNOWN;
    posting_ask_run run;
    if (view == NULL || head == NULL || event == NULL || out == NULL) return;
    if (!posting_ask_ticket_valid(event) || !address_own(view, event)) return;
    if (posting_ask_answered_elsewhere(event->ticket.tool)) return;
    if (posting_ask_tool_known(event->ticket.tool)) (void)posting_values_narrow_u8(event->ticket.tool, &action);
    run = (posting_ask_run){.call = event, .now_us = head->time_us, .seq = head->seq, .out = out, .action = action};
    dispatch_call(view, &run, &work);
}

static void build_edit_req(const posting_ask_run *run, const editorial_posting_edit_blob *event,
                           const posts_entry *entry, const char *text) {
    posts_draft_req *req = &run->scratch->draft_req;
    approval_words_post post = posting_ask_words_post_of(&run->facts, entry);
    const edit_fact_sources sources = {.drafting = run->facts.drafting, .content = run->facts.content};
    memset(req, 0, sizeof *req);
    edit_fact_of_edit(&req->fact, event, entry);
    edit_fact_note_today(&sources, entry, &req->fact);
    req->fact.event_start_utc = approval_words_start(&post);
    req->text = text;
    req->actor = POSTS_ACTOR_PERSON;
    req->corrects_live = pub_follow_online_of(run->facts.pubs, run->facts.content, entry) != NULL ? 1u : 0u;
}

static bool leave_approval(const posting_ask_run *run, const posts_entry *entry) {
    const editorial_post_stale stale = edit_fact_stale(entry, run->seq);
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return true;
    return posting_ask_emit_post_stale(run->out, &stale);
}

static bool put_edit_tail(const posting_ask_run *run, const editorial_posting_edit_blob *event, const posts_entry *entry, core_str_t text,
                          posting_view_buf *words) {
    const named_nights_ask ask = named_nights_ask_of(run->facts.content, &run->facts.alerts->week, entry, run->now_us / 1000000);
    const text_signs_found *signs = &run->scratch->signs;
    if (signs->tabs + signs->breaks > 0u) {
        (void)named_nights_put_days(words, &ask, &run->scratch->names, text);
        return posting_answer_lines_put_edit_tail(words, signs, event, text);
    }
    const bool is_hash = posting_answer_lines_put_edit_tail(words, signs, event, text);
    (void)named_nights_put_days(words, &ask, &run->scratch->names, text);
    return is_hash;
}

static void answer_edited(const posting_ask_run *run, const editorial_posting_edit_blob *event, const posts_entry *entry, const char *text) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const bool is_hash = put_edit_tail(run, event, entry, (core_str_t){text, event->text_bytes}, &words);
    posting_ask_answer_spec spec = {.post_id = event->post_id, .event_id = entry->event_id,
                                    .revision = event->revision, .count = event->text_bytes,
                                    .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED,
                                    .has_blob = is_hash ? 1u : 0u, .tail = run->scratch->answer_tail};
    if (!posting_values_narrow_u16(words.used, &spec.tail_bytes)) return;
    posting_ask_emit_reply(run, &spec);
}

static void emit_edit_ok(const posting_ask_run *run, const editorial_posting_edit_blob *event,
                         const posts_entry *entry, const char *text) {
    editorial_draft_wanted wanted;
    unsigned char *tail;
    if (!leave_approval(run, entry)) return;
    if (run->scratch->names.is_new != 0 && !posting_ask_emit_names(run->out, &run->scratch->names.fact)) return;
    edit_fact_pack(&wanted, &run->scratch->draft_fact);
    tail = posting_ask_emit_edit_wanted(run->out, &wanted, event->text_bytes);
    if (tail == NULL) return;
    if (event->text_bytes > 0) memcpy(tail, text, event->text_bytes);
    ev_commit(run->out);
    answer_edited(run, event, entry, text);
}

static bool signs_are_refused(const posting_ask_run *run, core_str_t *text) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    text_signs_found *signs = &run->scratch->signs;
    posting_view_buf room = {.data = (char *)run->scratch->edit_buf, .cap = sizeof run->scratch->edit_buf};
    *signs = text_signs_look(*text);
    if (!approval_words_edit_signs_refused(&words, text, signs, &room)) {
        (void)posting_values_narrow_u16(text->len, &run->scratch->edit_event.text_bytes);
        return false;
    }
    posting_ask_refuse_saying(run, run->scratch->edit_event.post_id, POSTING_REASON_UNSEEN_SIGN, &words);
    return true;
}

__attribute__((noinline)) static void store_edit(const posting_ask_run *run, const posts_entry *entry,
                                                 const editorial_posting_edit_blob *event, const char *text) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const posting_answer_lines_edit edit = {.fact = &run->scratch->draft_req.fact, .text = text, .is_new_picture = event->has_images != 0u};
    uint8_t head_why;
    build_edit_req(run, event, entry, text);
    head_why = posting_answer_lines_refuse_edit_head(&words, run->facts.content, &edit);
    if (head_why != POSTING_REASON_OK) { posting_ask_refuse_saying(run, event->post_id, head_why, &words); return; }
    if (!posts_edit(run->facts.posts, &run->scratch->draft_req, &run->scratch->draft_fact, &run->scratch->gate.rejected)) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_REFUSED, run->scratch->gate.rejected.reason);
        return;
    }
    emit_edit_ok(run, event, entry, text);
}

void posting_ask_finish_edit(const posting_ask_run *run, const editorial_posting_edit_blob *event,
                             const char *text) {
    const posts_entry *entry = posts_find(run->facts.posts, event->post_id);
    core_str_t cleaned = {text, event->text_bytes};
    if (entry == NULL) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
        return;
    }
    if (posting_ask_refuse_unclear(run, event->post_id) || posting_ask_refuse_lost_deletion(run, event->post_id)) return;
    if (!posting_utf8_says_something(text, event->text_bytes)) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_REFUSED, POSTING_REASON_NO_TEXT);
        return;
    }
    run->scratch->edit_event = *event;
    if (!signs_are_refused(run, &cleaned)) store_edit(run, entry, &run->scratch->edit_event, cleaned.ptr);
}

void posting_ask_on_posting_edit_blob(const ev_view *view, const ev_head *head,
                                      const editorial_posting_edit_blob *event, ev_out *out) {
    posting_ask_run run = {.call = &event->call, .out = out, .action = POSTING_TOOL_EDIT};
    uint32_t blob_bytes = 0;
    const unsigned char *blob = NULL;
    uint8_t reason = POSTING_REASON_OK;
    if (view == NULL || head == NULL || event == NULL || out == NULL) return;
    run.seq = head->seq;
    if (!load_facts(view, out, &run)) {
        posting_ask_refuse(&run, event->post_id, POSTING_OUTCOME_BROKEN, POSTING_REASON_UNAVAILABLE);
        return;
    }
    memset(&run.scratch->names, 0, sizeof run.scratch->names);
    if (event->text_bytes > 0) blob = ev_view_blob(view, event->blob_hash, &blob_bytes);
    if (!edit_fact_text_matches(blob, blob_bytes, event, &reason)) {
        posting_ask_refuse(&run, event->post_id, POSTING_OUTCOME_REFUSED, reason);
        return;
    }
    posting_ask_finish_edit(&run, event, event->text_bytes > 0 ? (const char *)blob : "");
}
