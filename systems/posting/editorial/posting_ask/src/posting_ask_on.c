#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/posting_length/posting_length.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

enum { POSTING_ASK_COMPOSE_TOOL = 22 };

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

static bool ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool address_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    if (system < 1u || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool facts_are_whole(const posting_ask_facts *facts) {
    if (facts->access == NULL || facts->posts == NULL || facts->pubs == NULL || facts->follow == NULL) return false;
    if (facts->content == NULL || facts->schedule == NULL || facts->marks == NULL) return false;
    return facts->drafting != NULL && facts->rules != NULL && facts->week_batch != NULL;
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
    };
    return run->scratch != NULL && bytes >= sizeof *run->scratch && facts_are_whole(&run->facts);
}

static bool is_read_action(uint8_t action) {
    return action == POSTING_TOOL_WAITING || action == POSTING_TOOL_SHOW || action == POSTING_TOOL_WHERE ||
           action == POSTING_TOOL_ALERTS || action == POSTING_TOOL_WAITING_ALL;
}

static bool tool_known(uint16_t tool) {
    return tool < POSTING_TOOLS || tool == POSTING_TOOL_ALERTS || tool == POSTING_TOOL_WAITING_ALL ||
           tool == POSTING_TOOL_CLEAR || tool == POSTING_TOOL_RESOLVE;
}

static bool is_approver_action(uint8_t action) {
    return action == POSTING_TOOL_APPROVE || action == POSTING_TOOL_APPROVE_PERIOD || action == POSTING_TOOL_CLEAR ||
           action == POSTING_TOOL_RESOLVE;
}

static uint8_t authorize_action(const posting_ask_access *access, const call_ticket *ticket, uint8_t action) {
    uint8_t role;
    if (ticket->caller != CALL_CALLER_PERSON || ticket->person == 0) return POSTING_REASON_CALLER_CLASS;
    if (is_approver_action(action)) {
        return posting_ask_is_approver(access, ticket->person) ? POSTING_REASON_OK : POSTING_REASON_NOT_APPROVER;
    }
    role = posting_ask_role_of(access, ticket->person);
    if (is_read_action(action)) return role >= POSTING_ROLE_READER ? POSTING_REASON_OK : POSTING_REASON_ROLE_DENIED;
    return role >= POSTING_ROLE_EDITOR ? POSTING_REASON_OK : POSTING_REASON_ROLE_DENIED;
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
    if (run->action == POSTING_TOOL_ALERTS) { posting_ask_do_alerts(run); return; }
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
    if (!tool_known(run->call->ticket.tool)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_REFUSED, POSTING_REASON_UNKNOWN_TOOL);
        return;
    }
    denied = authorize_action(run->facts.access, &run->call->ticket, run->action);
    if (denied != POSTING_REASON_OK) { posting_ask_refuse(run, NULL, POSTING_OUTCOME_REFUSED, denied); return; }
    if (!open_reader(work, view, run)) { refuse_unread(view, run, work); return; }
    run_known_tool(run);
}

static bool answered_elsewhere(uint16_t tool) {
    if (tool >= EDITORIAL_SETUP_TOOL_FIRST && tool <= EDITORIAL_SETUP_TOOL_LAST) return true;
    return tool == POSTING_ASK_COMPOSE_TOOL;
}

void posting_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    posting_ask_work work;
    uint8_t action = POSTING_TOOL_UNKNOWN;
    posting_ask_run run;
    if (view == NULL || head == NULL || event == NULL || out == NULL) return;
    if (!ticket_valid(event) || !address_own(view, event)) return;
    if (answered_elsewhere(event->ticket.tool)) return;
    if (tool_known(event->ticket.tool)) (void)posting_values_narrow_u8(event->ticket.tool, &action);
    run = (posting_ask_run){.call = event, .now_us = head->time_us, .seq = head->seq, .out = out, .action = action};
    dispatch_call(view, &run, &work);
}

static bool edit_blob_matches(const unsigned char *blob, uint32_t blob_bytes,
                              const editorial_posting_edit_blob *event, uint8_t *out_reason) {
    uint8_t digest[SHA256_BYTES];
    if (event->text_bytes == 0) {
        if (!sha256_of("", 0, digest) || memcmp(digest, event->blob_hash, SHA256_BYTES) != 0) {
            *out_reason = POSTING_REASON_BLOB_MISMATCH;
            return false;
        }
        return true;
    }
    if (blob == NULL || blob_bytes != event->text_bytes) {
        *out_reason = POSTING_REASON_BLOB_MISSING;
        return false;
    }
    if (!sha256_of(blob, blob_bytes, digest) || memcmp(digest, event->blob_hash, SHA256_BYTES) != 0) {
        *out_reason = POSTING_REASON_BLOB_MISMATCH;
        return false;
    }
    return true;
}

void posting_ask_copy_identity(editorial_post_drafted *dst, const posts_entry *entry) {
    memcpy(dst->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(dst->event_id, entry->event_id, EDITORIAL_ID_BYTES);
    dst->event_start_utc = entry->event_start_utc;
    dst->channel = entry->channel;
    dst->brand = entry->brand;
    dst->kind = entry->kind;
    dst->lang[0] = entry->lang[0];
    dst->lang[1] = entry->lang[1];
    dst->origin = EDITORIAL_ORIGIN_PERSON;
    memcpy(dst->source_hash, entry->source_hash, EDITORIAL_HASH_BYTES);
}

static void note_facts_of_today(const posting_ask_run *run, const posts_entry *entry, editorial_post_drafted *fact) {
    draft_form_aim aim = {.content = run->facts.content, .channel = entry->channel, .lang = {entry->lang[0], entry->lang[1]}};
    const drafting_event *event = drafting_event_find(run->facts.drafting, entry->event_id);
    uint8_t now[EDITORIAL_HASH_BYTES];
    if (event != NULL && event->has_core != 0 && drafting_source_hash(event, aim, now)) memcpy(fact->source_hash, now, sizeof now);
}

static void build_edit_req(const posting_ask_run *run, const editorial_posting_edit_blob *event,
                           const posts_entry *entry, const char *text) {
    posts_draft_req *req = &run->scratch->draft_req;
    approval_words_post post = posting_ask_words_post(run, entry);
    memset(req, 0, sizeof *req);
    posting_ask_copy_identity(&req->fact, entry);
    note_facts_of_today(run, entry, &req->fact);
    req->fact.event_start_utc = approval_words_start(&post);
    req->fact.revision = event->revision;
    req->fact.editor = event->call.ticket.person;
    req->fact.text_bytes = event->text_bytes;
    req->fact.image_count = event->has_images != 0 ? event->image_count : entry->image_count;
    memcpy(req->fact.images, event->has_images != 0 ? event->images : entry->images, EDITORIAL_IMAGES_BYTES);
    req->text = text;
    req->actor = POSTS_ACTOR_PERSON;
    req->corrects_live = posting_ask_online(run, entry) != NULL ? 1u : 0u;
}

_Static_assert(offsetof(editorial_draft_wanted, actor) == sizeof(editorial_post_drafted),
               "editorial_draft_wanted starts with editorial_post_drafted");

void posting_ask_pack_edit(editorial_draft_wanted *wanted, const editorial_post_drafted *fact) {
    memset(wanted, 0, sizeof *wanted);
    memcpy(wanted, fact, sizeof *fact);
    wanted->actor = POSTS_ACTOR_PERSON;
}

static bool leave_approval(const posting_ask_run *run, const posts_entry *entry) {
    editorial_post_stale stale = {.cause_event_seq = run->seq, .revision = entry->revision, .reason = EDITORIAL_STALE_PERSON_EDITS};
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return true;
    memcpy(stale.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    return posting_ask_emit_post_stale(run->out, &stale);
}

static void emit_edit_ok(const posting_ask_run *run, const editorial_posting_edit_blob *event,
                         const posts_entry *entry, const char *text) {
    editorial_draft_wanted wanted;
    unsigned char *tail;
    posting_ask_answer_spec spec;
    if (!leave_approval(run, entry)) return;
    posting_ask_pack_edit(&wanted, &run->scratch->draft_fact);
    tail = posting_ask_emit_edit_wanted(run->out, &wanted, event->text_bytes);
    if (tail == NULL) return;
    if (event->text_bytes > 0) memcpy(tail, text, event->text_bytes);
    ev_commit(run->out);
    posting_fields_format_hex(event->blob_hash, SHA256_BYTES, run->scratch->answer_tail);
    spec = (posting_ask_answer_spec){.post_id = event->post_id, .event_id = entry->event_id,
                                     .revision = event->revision, .count = event->text_bytes,
                                     .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED,
                                     .has_blob = 1u, .tail = run->scratch->answer_tail, .tail_bytes = 64u};
    posting_ask_emit_reply(run, &spec);
}

static bool caption_refused(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_draft_req *req = &run->scratch->draft_req;
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    if (!posting_length_caption_over(run->facts.content, &req->fact, req->text, &words)) return false;
    posting_ask_refuse_saying(run, post_id, POSTING_REASON_TOO_LONG, &words);
    return true;
}

static bool new_picture_refused(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    if (!approval_words_no_new_picture(&words, run->facts.content, post_id)) return false;
    posting_ask_refuse_saying(run, post_id, POSTING_REASON_APPROVAL_REFUSED, &words);
    return true;
}

void posting_ask_finish_edit(const posting_ask_run *run, const editorial_posting_edit_blob *event,
                             const char *text) {
    const posts_entry *entry = posts_find(run->facts.posts, event->post_id);
    if (entry == NULL) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
        return;
    }
    if (posting_ask_refuse_unclear(run, event->post_id) || posting_ask_refuse_lost_deletion(run, event->post_id)) return;
    if (!posting_utf8_says_something(text, event->text_bytes)) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_REFUSED, POSTING_REASON_NO_TEXT);
        return;
    }
    if (event->has_images != 0 && new_picture_refused(run, event->post_id)) return;
    build_edit_req(run, event, entry, text);
    if (caption_refused(run, event->post_id)) return;
    if (!posts_edit(run->facts.posts, &run->scratch->draft_req, &run->scratch->draft_fact, &run->scratch->rejected)) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_REFUSED, run->scratch->rejected.reason);
        return;
    }
    emit_edit_ok(run, event, entry, text);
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
    if (event->text_bytes > 0) blob = ev_view_blob(view, event->blob_hash, &blob_bytes);
    if (!edit_blob_matches(blob, blob_bytes, event, &reason)) {
        posting_ask_refuse(&run, event->post_id, POSTING_OUTCOME_REFUSED, reason);
        return;
    }
    posting_ask_finish_edit(&run, event, event->text_bytes > 0 ? (const char *)blob : "");
}
