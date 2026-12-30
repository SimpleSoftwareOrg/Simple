#include <string.h>

#include "systems/inbox/mail/inbox_ask/src/inbox_ask_internal.h"

static const char *const inbox_ask_draft_keys[] = {"thread_id", "nonce", "text_blob"};
static const char *const inbox_ask_rewrite_keys[] = {"reply_id", "text_blob"};
static const char *const inbox_ask_approve_keys[] = {"reply_id", "expected_hash", "revision"};
static const char *const inbox_ask_withdraw_keys[] = {"reply_id"};
static const char *const inbox_ask_resolve_keys[] = {"reply_id", "resolution", "far_id_hash"};

static bool inbox_ask_reply_has_room(const mail_replies_book *book) {
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        uint8_t state = book->replies[index].state;
        if (state == MAIL_REPLY_STATE_EMPTY || state == MAIL_REPLY_STATE_SENT ||
            state == MAIL_REPLY_STATE_WITHDRAWN) return true;
    }
    return false;
}

static bool inbox_ask_reply_thread_visible(inbox_ask_run *run, const uint8_t reply_id[MAIL_ID_BYTES],
                                           const mail_reply_slot **out_slot) {
    const mail_reply_slot *slot = mail_replies_find(run->replies, reply_id);
    memcpy(run->answer->reply_id, reply_id, MAIL_ID_BYTES);
    if (slot == NULL) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID,
                              MAIL_REPLY_REJECT_NOT_FOUND);
        return false;
    }
    if (!inbox_ask_check_thread(run, slot->thread_id)) return false;
    *out_slot = slot;
    return true;
}

static uint8_t inbox_ask_draft_check(const inbox_ask_run *run, const uint8_t thread_id[MAIL_ID_BYTES],
                                     const uint8_t reply_id[MAIL_ID_BYTES], bool *duplicate) {
    const mail_reply_thread_slot *thread = mail_replies_find_thread(run->replies, thread_id);
    *duplicate = false;
    if (thread == NULL || thread->mark_set == 0U) return MAIL_REPLY_REJECT_THREAD_UNKNOWN;
    if (mail_replies_find(run->replies, reply_id) != NULL) {
        *duplicate = true;
        return 0U;
    }
    return inbox_ask_reply_has_room(run->replies) ? 0U : MAIL_REPLY_REJECT_FULL;
}

static void inbox_ask_send_draft(inbox_ask_run *run, const uint8_t thread_id[MAIL_ID_BYTES],
                                 const uint8_t nonce[MAIL_ID_BYTES], const inbox_ask_blob_ref *blob) {
    bool model = run->call->ticket.tool == MAIL_INBOX_TOOL_REPLY_DRAFT_MODEL;
    mail_reply_draft req;
    memset(&req, 0, sizeof req);
    memcpy(req.thread_id, thread_id, MAIL_ID_BYTES);
    memcpy(req.text_hash, blob->hash, MAIL_HASH_BYTES);
    memcpy(req.nonce, nonce, MAIL_ID_BYTES);
    req.text_bytes = blob->bytes;
    req.person = model ? 0U : run->caller.person;
    req.author_kind = model ? MAIL_AUTHOR_MODEL : MAIL_AUTHOR_PERSON;
    inbox_ask_emit_reply_draft(run->out, &req);
    run->answer->items = 1U;
    run->viewed->items = 1U;
    inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_ALLOWED, MAIL_INBOX_AUDIT_ALLOWED, 0U);
}

static void inbox_ask_emit_draft_checked(inbox_ask_run *run, const uint8_t thread_id[MAIL_ID_BYTES],
                                         const uint8_t nonce[MAIL_ID_BYTES], const inbox_ask_blob_ref *blob) {
    uint8_t reply_id[MAIL_ID_BYTES];
    bool duplicate = false;
    uint8_t problem;
    if (!mail_replies_derive_id(thread_id, nonce, reply_id)) return;
    memcpy(run->answer->reply_id, reply_id, MAIL_ID_BYTES);
    problem = inbox_ask_draft_check(run, thread_id, reply_id, &duplicate);
    if (problem != 0U) inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, problem);
    else if (duplicate) inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_UNCHANGED, MAIL_INBOX_AUDIT_ALLOWED, 0U);
    else inbox_ask_send_draft(run, thread_id, nonce, blob);
}

void inbox_ask_handle_draft(inbox_ask_run *run, bool model) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t nonce[MAIL_ID_BYTES];
    inbox_ask_blob_ref blob;
    (void)model;
    if (!inbox_ask_keys_ok(run, inbox_ask_draft_keys, sizeof inbox_ask_draft_keys / sizeof inbox_ask_draft_keys[0])) return;
    if (!inbox_ask_read_hex_req(run, "thread_id", thread_id, MAIL_ID_BYTES) ||
        !inbox_ask_read_hex_req(run, "nonce", nonce, MAIL_ID_BYTES) ||
        !inbox_ask_read_blob(run, &blob)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, 0U);
        return;
    }
    if (!inbox_ask_check_thread(run, thread_id)) return;
    inbox_ask_emit_draft_checked(run, thread_id, nonce, &blob);
}

static uint8_t inbox_ask_rewrite_problem(const mail_reply_slot *slot, const inbox_ask_blob_ref *blob) {
    if (slot->swept != 0U) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    if (slot->state == MAIL_REPLY_STATE_UNKNOWN) return MAIL_REPLY_REJECT_UNKNOWN_LOCKED;
    if (!mail_replies_can_move(slot->state, MAIL_REPLY_STATE_DRAFTED)) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    if (slot->revision == UINT32_MAX) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (memcmp(blob->hash, slot->text_hash, MAIL_HASH_BYTES) == 0) return MAIL_REPLY_REJECT_SAME_HASH;
    return 0U;
}

static void inbox_ask_emit_rewrite_checked(inbox_ask_run *run, const uint8_t reply_id[MAIL_ID_BYTES],
                                           const inbox_ask_blob_ref *blob) {
    const mail_reply_slot *slot = NULL;
    mail_reply_rewrite req;
    uint8_t problem;
    if (!inbox_ask_reply_thread_visible(run, reply_id, &slot)) return;
    problem = inbox_ask_rewrite_problem(slot, blob);
    if (problem != 0U) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, problem);
        return;
    }
    memset(&req, 0, sizeof req);
    memcpy(req.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(req.text_hash, blob->hash, MAIL_HASH_BYTES);
    req.text_bytes = blob->bytes;
    req.person = run->caller.person;
    inbox_ask_emit_reply_rewrite(run->out, &req);
    run->answer->items = 1U;
    run->viewed->items = 1U;
    inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_ALLOWED, MAIL_INBOX_AUDIT_ALLOWED, 0U);
}

void inbox_ask_handle_rewrite(inbox_ask_run *run) {
    uint8_t reply_id[MAIL_ID_BYTES];
    inbox_ask_blob_ref blob;
    if (!inbox_ask_keys_ok(run, inbox_ask_rewrite_keys, sizeof inbox_ask_rewrite_keys / sizeof inbox_ask_rewrite_keys[0])) return;
    if (!inbox_ask_read_hex_req(run, "reply_id", reply_id, MAIL_ID_BYTES) || !inbox_ask_read_blob(run, &blob)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, 0U);
        return;
    }
    inbox_ask_emit_rewrite_checked(run, reply_id, &blob);
}

static uint8_t inbox_ask_pick_window(int64_t now_utc, int64_t rec_close, int64_t ch_close,
                                     int64_t *out_close) {
    bool rec_hit = rec_close > 0 && now_utc >= rec_close;
    bool ch_hit = ch_close > 0 && now_utc >= ch_close;
    if (rec_hit && (!ch_hit || rec_close <= ch_close)) {
        *out_close = rec_close;
        return MAIL_REPLY_REJECT_RECORD_WINDOW_CLOSED;
    }
    if (ch_hit) {
        *out_close = ch_close;
        return MAIL_REPLY_REJECT_WINDOW_CLOSED;
    }
    return 0U;
}

static uint8_t inbox_ask_window_reason(const inbox_ask_run *run, const mail_reply_slot *slot,
                                       int64_t *out_close) {
    const mail_reply_thread_slot *thread = mail_replies_find_thread(run->replies, slot->thread_id);
    uint32_t win_s = 0;
    int64_t rec_close = 0;
    int64_t ch_close = 0;
    *out_close = 0;
    if (thread == NULL || thread->has_inbound == 0U) return MAIL_REPLY_REJECT_THREAD_UNKNOWN;
    if (thread->has_record_close != 0U && thread->record_closes_utc > 0) rec_close = thread->record_closes_utc;
    win_s = mail_replies_window_s(run->replies, thread->channel);
    if (win_s > 0U) {
        ch_close = thread->last_inbound_utc > INT64_MAX - (int64_t)win_s
                       ? INT64_MAX : thread->last_inbound_utc + (int64_t)win_s;
    }
    return inbox_ask_pick_window(run->now_utc, rec_close, ch_close, out_close);
}

static uint8_t inbox_ask_approve_problem(const inbox_ask_run *run, const mail_reply_slot *slot,
                                         const mail_reply_approve *req, int64_t *out_close) {
    *out_close = 0;
    if (slot->swept != 0U) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    if (slot->disclosure != slot->model_drafted) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (slot->state == MAIL_REPLY_STATE_UNKNOWN) return MAIL_REPLY_REJECT_UNKNOWN_LOCKED;
    if (!mail_replies_can_move(slot->state, MAIL_REPLY_STATE_APPROVED)) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    if (req->revision != slot->revision) return MAIL_REPLY_REJECT_HASH_MISMATCH;
    if (memcmp(req->expected_hash, slot->text_hash, MAIL_HASH_BYTES) != 0) return MAIL_REPLY_REJECT_HASH_MISMATCH;
    if (mail_replies_in_flight(run->replies, slot->thread_id) != NULL) return MAIL_REPLY_REJECT_IN_FLIGHT;
    return inbox_ask_window_reason(run, slot, out_close);
}

static void inbox_ask_emit_approve_checked(inbox_ask_run *run, const mail_reply_approve *req) {
    const mail_reply_slot *slot = NULL;
    int64_t close_utc = 0;
    uint8_t problem;
    if (!inbox_ask_reply_thread_visible(run, req->reply_id, &slot)) return;
    problem = inbox_ask_approve_problem(run, slot, req, &close_utc);
    if (problem != 0U) {
        run->answer->detail_utc = close_utc;
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, problem);
        return;
    }
    inbox_ask_emit_reply_approve(run->out, req);
    run->answer->items = 1U;
    run->viewed->items = 1U;
    inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_ALLOWED, MAIL_INBOX_AUDIT_ALLOWED, 0U);
}

void inbox_ask_handle_approve(inbox_ask_run *run) {
    args_field rev_f = {.name = "revision", .missing = "bad", .wrong = "bad", .low = 1, .high = UINT32_MAX};
    uint64_t rev_u64 = 0;
    mail_reply_approve req;
    memset(&req, 0, sizeof req);
    if (!inbox_ask_keys_ok(run, inbox_ask_approve_keys, sizeof inbox_ask_approve_keys / sizeof inbox_ask_approve_keys[0])) return;
    if (!inbox_ask_read_hex_req(run, "reply_id", req.reply_id, MAIL_ID_BYTES) ||
        !inbox_ask_read_hex_req(run, "expected_hash", req.expected_hash, MAIL_HASH_BYTES) ||
        args_u64(run->reader, &rev_f, &rev_u64) != ARGS_GIVEN ||
        !inbox_ask_narrow_u32(rev_u64, &req.revision)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, 0U);
        return;
    }
    req.person = run->caller.person;
    inbox_ask_emit_approve_checked(run, &req);
}

static uint8_t inbox_ask_withdraw_problem(const mail_reply_slot *slot) {
    if (slot->state == MAIL_REPLY_STATE_UNKNOWN) return MAIL_REPLY_REJECT_UNKNOWN_LOCKED;
    if (!mail_replies_can_move(slot->state, MAIL_REPLY_STATE_WITHDRAWN)) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    return 0U;
}

static void inbox_ask_emit_withdraw_checked(inbox_ask_run *run, mail_reply_withdraw *req) {
    const mail_reply_slot *slot = NULL;
    uint8_t problem;
    if (!inbox_ask_reply_thread_visible(run, req->reply_id, &slot)) return;
    problem = inbox_ask_withdraw_problem(slot);
    if (problem != 0U) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, problem);
        return;
    }
    req->person = run->caller.person;
    inbox_ask_emit_reply_withdraw(run->out, req);
    run->answer->items = 1U;
    run->viewed->items = 1U;
    inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_ALLOWED, MAIL_INBOX_AUDIT_ALLOWED, 0U);
}

void inbox_ask_handle_withdraw(inbox_ask_run *run) {
    mail_reply_withdraw req;
    memset(&req, 0, sizeof req);
    if (!inbox_ask_keys_ok(run, inbox_ask_withdraw_keys, 1U)) return;
    if (!inbox_ask_read_hex_req(run, "reply_id", req.reply_id, MAIL_ID_BYTES)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, 0U);
        return;
    }
    inbox_ask_emit_withdraw_checked(run, &req);
}

static bool inbox_ask_read_resolution(const inbox_ask_run *run, uint8_t *out) {
    args_field field = {.name = "resolution", .missing = "bad", .wrong = "bad"};
    core_str_t word = {NULL, 0};
    if (args_string(run->reader, &field, &word) != ARGS_GIVEN) return false;
    if (core_str_eq(word, core_str_from_cstr("sent"))) {
        *out = MAIL_RESOLVE_SENT;
        return true;
    }
    if (core_str_eq(word, core_str_from_cstr("not_sent"))) {
        *out = MAIL_RESOLVE_NOT_SENT;
        return true;
    }
    return false;
}

static void inbox_ask_emit_resolve_checked(inbox_ask_run *run, mail_reply_resolve_unknown *req) {
    const mail_reply_slot *slot = NULL;
    if (!inbox_ask_reply_thread_visible(run, req->reply_id, &slot)) return;
    if (slot->state != MAIL_REPLY_STATE_UNKNOWN) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID,
                              MAIL_REPLY_REJECT_BAD_TRANSITION);
        return;
    }
    req->person = run->caller.person;
    inbox_ask_emit_reply_resolve_unknown(run->out, req);
    run->answer->items = 1U;
    run->viewed->items = 1U;
    inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_ALLOWED, MAIL_INBOX_AUDIT_ALLOWED, 0U);
}

void inbox_ask_handle_resolve(inbox_ask_run *run) {
    mail_reply_resolve_unknown req;
    inbox_ask_hex_opt far_opt;
    memset(&req, 0, sizeof req);
    far_opt = (inbox_ask_hex_opt){.bytes = req.far_id_hash, .count = MAIL_HASH_BYTES};
    if (!inbox_ask_keys_ok(run, inbox_ask_resolve_keys, sizeof inbox_ask_resolve_keys / sizeof inbox_ask_resolve_keys[0])) return;
    if (!inbox_ask_read_hex_req(run, "reply_id", req.reply_id, MAIL_ID_BYTES) ||
        !inbox_ask_read_resolution(run, &req.resolution) ||
        !inbox_ask_read_hex_opt(run, "far_id_hash", &far_opt)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, 0U);
        return;
    }
    inbox_ask_emit_resolve_checked(run, &req);
}
