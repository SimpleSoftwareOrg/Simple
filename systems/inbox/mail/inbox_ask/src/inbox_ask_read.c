#include <string.h>

#include "systems/inbox/mail/inbox_ask/src/inbox_ask_internal.h"

static const char *const inbox_ask_wait_keys[] = {"offset"};
static const char *const inbox_ask_get_keys[] = {"thread_id", "offset"};
static const char *const inbox_ask_mark_keys[] = {"thread_id", "message_id"};
static const char *const inbox_ask_audit_keys[] = {
    "show", "person", "thread_id", "audit_action", "from_day", "to_day", "offset"};

static uint16_t inbox_ask_count_waiting(const inbox_ask_run *run) {
    uint32_t total = 0;
    uint16_t items = 0;
    for (uint32_t index = 0; index < MAIL_THREADS_CAP; index++) {
        const mail_thread_slot *thread = &run->messages->threads[index];
        inbox_view_verdict_query query = {.messages = run->messages, .access = run->access, .caller = &run->caller,
                                          .thread_id = thread->thread_id, .now_utc = run->now_utc};
        if (thread->used == 0U) continue;
        if (inbox_view_thread_verdict_at(&query) != INBOX_VIEW_VISIBLE_ALLOWED) continue;
        if (inbox_view_thread_waiting(run->messages, thread->thread_id, NULL)) total += 1U;
    }
    (void)inbox_ask_narrow_u16(total <= UINT16_MAX ? total : UINT16_MAX, &items);
    return items;
}

void inbox_ask_handle_waiting(inbox_ask_run *run) {
    uint32_t offset = 0;
    uint16_t items;
    if (!inbox_ask_keys_ok(run, inbox_ask_wait_keys, 1U)) return;
    if (!inbox_ask_read_offset(run, &offset)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, 0U);
        return;
    }
    items = inbox_ask_count_waiting(run);
    run->answer->offset = offset;
    run->answer->items = items;
    run->viewed->items = items;
    inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_ALLOWED, MAIL_INBOX_AUDIT_ALLOWED, 0U);
}

static uint16_t inbox_ask_count_thread_items(const inbox_ask_run *run, const uint8_t thread_id[MAIL_ID_BYTES]) {
    uint32_t total = 0;
    uint16_t items = 0;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &run->messages->messages[index];
        if (slot->state != MAIL_STATE_EMPTY && memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) == 0) total += 1U;
    }
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        const mail_reply_slot *slot = &run->replies->replies[index];
        if (slot->state != MAIL_REPLY_STATE_EMPTY &&
            memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) == 0) total += 1U;
    }
    (void)inbox_ask_narrow_u16(total <= UINT16_MAX ? total : UINT16_MAX, &items);
    return items;
}

void inbox_ask_handle_get(inbox_ask_run *run) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t offset = 0;
    uint16_t items;
    if (!inbox_ask_keys_ok(run, inbox_ask_get_keys, sizeof inbox_ask_get_keys / sizeof inbox_ask_get_keys[0])) return;
    if (!inbox_ask_read_hex_req(run, "thread_id", thread_id, MAIL_ID_BYTES) ||
        !inbox_ask_read_offset(run, &offset)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, 0U);
        return;
    }
    if (!inbox_ask_check_thread(run, thread_id)) return;
    items = inbox_ask_count_thread_items(run, thread_id);
    run->answer->offset = offset;
    run->answer->items = items;
    run->viewed->items = items;
    inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_ALLOWED, MAIL_INBOX_AUDIT_ALLOWED, 0U);
}

static bool inbox_ask_emit_one_mark(const inbox_ask_run *run, const uint8_t message_id[MAIL_ID_BYTES],
                                    bool dismiss) {
    mail_mark_state req;
    memset(&req, 0, sizeof req);
    memcpy(req.message_id, message_id, MAIL_ID_BYTES);
    req.person = run->caller.person;
    return dismiss ? inbox_ask_emit_mark_dropped(run->out, &req) : inbox_ask_emit_mark_seen(run->out, &req);
}

static uint16_t inbox_ask_mark_batch(const inbox_ask_run *run, const uint8_t thread_id[MAIL_ID_BYTES],
                                     bool dismiss) {
    uint8_t target = dismiss ? MAIL_STATE_DROPPED : MAIL_STATE_SEEN;
    uint16_t marked = 0;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP && marked < INBOX_ASK_MARK_BATCH; index++) {
        const mail_message_slot *slot = &run->messages->messages[index];
        if (slot->state == MAIL_STATE_EMPTY) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        if (!mail_messages_can_move(slot->state, target)) continue;
        if (inbox_ask_emit_one_mark(run, slot->message_id, dismiss)) marked += 1U;
    }
    return marked;
}

static void inbox_ask_mark_single(inbox_ask_run *run, const uint8_t thread_id[MAIL_ID_BYTES],
                                  const uint8_t message_id[MAIL_ID_BYTES], bool dismiss) {
    const mail_message_slot *slot = mail_messages_find(run->messages, message_id);
    uint8_t target = dismiss ? MAIL_STATE_DROPPED : MAIL_STATE_SEEN;
    if (slot == NULL || memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) != 0) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_NOT_FOUND, MAIL_INBOX_AUDIT_NOT_FOUND, 0U);
        return;
    }
    if (!mail_messages_can_move(slot->state, target)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_UNCHANGED, MAIL_INBOX_AUDIT_ALLOWED, 0U);
        return;
    }
    if (inbox_ask_emit_one_mark(run, message_id, dismiss)) {
        run->answer->items = 1U;
        run->viewed->items = 1U;
    }
    inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_ALLOWED, MAIL_INBOX_AUDIT_ALLOWED, 0U);
}

static void inbox_ask_finish_mark_batch(inbox_ask_run *run, const uint8_t thread_id[MAIL_ID_BYTES],
                                        bool dismiss) {
    uint16_t marked = inbox_ask_mark_batch(run, thread_id, dismiss);
    run->answer->items = marked;
    run->viewed->items = marked;
    inbox_ask_set_outcome(run, marked > 0U ? MAIL_INBOX_OUTCOME_ALLOWED : MAIL_INBOX_OUTCOME_UNCHANGED,
                          MAIL_INBOX_AUDIT_ALLOWED, 0U);
}

void inbox_ask_handle_mark(inbox_ask_run *run, bool dismiss) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t message_id[MAIL_ID_BYTES];
    inbox_ask_hex_opt msg_opt = {.bytes = message_id, .count = MAIL_ID_BYTES};
    if (!inbox_ask_keys_ok(run, inbox_ask_mark_keys, sizeof inbox_ask_mark_keys / sizeof inbox_ask_mark_keys[0])) return;
    if (!inbox_ask_read_hex_req(run, "thread_id", thread_id, MAIL_ID_BYTES) ||
        !inbox_ask_read_hex_opt(run, "message_id", &msg_opt)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, 0U);
        return;
    }
    if (!inbox_ask_check_thread(run, thread_id)) return;
    if (msg_opt.given) inbox_ask_mark_single(run, thread_id, message_id, dismiss);
    else inbox_ask_finish_mark_batch(run, thread_id, dismiss);
}

static bool inbox_ask_read_show(const inbox_ask_run *run, uint8_t *show_out) {
    args_field field = {.name = "show", .missing = NULL, .wrong = "bad"};
    core_str_t word = {NULL, 0};
    args_rc res = args_string(run->reader, &field, &word);
    *show_out = MAIL_INBOX_SHOW_ALLOWED;
    if (res == ARGS_ABSENT) return true;
    if (res != ARGS_GIVEN) return false;
    if (core_str_eq(word, core_str_from_cstr("allowed"))) return true;
    if (core_str_eq(word, core_str_from_cstr("refused"))) {
        *show_out = MAIL_INBOX_SHOW_REFUSED;
        return true;
    }
    return false;
}

static bool inbox_ask_read_day_opt(const inbox_ask_run *run, inbox_view_audit_filter *filter, bool is_to) {
    const char *name = is_to ? "to_day" : "from_day";
    uint8_t bit = is_to ? MAIL_INBOX_FILTER_TO_DAY : MAIL_INBOX_FILTER_FROM_DAY;
    int32_t *dest = is_to ? &filter->to_day : &filter->from_day;
    args_field field = {.name = name, .missing = NULL, .wrong = "bad", .low = INT32_MIN, .high = INT32_MAX};
    int64_t val = 0;
    args_rc res = args_i64(run->reader, &field, &val);
    *dest = 0;
    if (res == ARGS_ABSENT) return true;
    if (res != ARGS_GIVEN || val < INT32_MIN || val > INT32_MAX) return false;
    memcpy(dest, &val, sizeof *dest);
    filter->flags |= bit;
    return true;
}

static bool inbox_ask_read_audit_days(const inbox_ask_run *run, inbox_view_audit_filter *filter) {
    if (!inbox_ask_read_day_opt(run, filter, false) || !inbox_ask_read_day_opt(run, filter, true)) return false;
    if ((filter->flags & (MAIL_INBOX_FILTER_FROM_DAY | MAIL_INBOX_FILTER_TO_DAY)) ==
        (MAIL_INBOX_FILTER_FROM_DAY | MAIL_INBOX_FILTER_TO_DAY)) {
        return filter->from_day <= filter->to_day;
    }
    return true;
}

static bool inbox_ask_read_person_action(const inbox_ask_run *run, inbox_view_audit_filter *filter) {
    args_field person_f = {.name = "person", .missing = NULL, .wrong = "bad", .low = 1, .high = UINT32_MAX};
    args_field action_f = {.name = "audit_action", .missing = NULL, .wrong = "bad", .low = MAIL_INBOX_ACTION_WAITING,
                           .high = MAIL_INBOX_ACTION_AUDIT};
    uint64_t val = 0;
    args_rc res = args_u64(run->reader, &person_f, &val);
    if (res == ARGS_FAILED) return false;
    if (res == ARGS_GIVEN && inbox_ask_narrow_u32(val, &filter->person)) filter->flags |= MAIL_INBOX_FILTER_PERSON;
    res = args_u64(run->reader, &action_f, &val);
    if (res == ARGS_FAILED) return false;
    if (res == ARGS_GIVEN && val >= MAIL_INBOX_ACTION_WAITING && val <= MAIL_INBOX_ACTION_AUDIT) memcpy(&filter->action, &val, 1U);
    return true;
}

static bool inbox_ask_read_audit_args(inbox_ask_run *run, inbox_view_audit_filter *filter, uint32_t *offset) {
    inbox_ask_hex_opt thread_opt = {.bytes = filter->thread_id, .count = MAIL_ID_BYTES};
    if (!inbox_ask_read_show(run, &run->answer->audit_show)) return false;
    filter->show_refused = run->answer->audit_show == MAIL_INBOX_SHOW_REFUSED ? 1U : 0U;
    if (!inbox_ask_read_person_action(run, filter)) return false;
    if (!inbox_ask_read_hex_opt(run, "thread_id", &thread_opt)) return false;
    return inbox_ask_read_audit_days(run, filter) && inbox_ask_read_offset(run, offset);
}

static uint16_t inbox_ask_count_audit(const inbox_ask_run *run, const inbox_view_audit_filter *filter) {
    bool refused = filter->show_refused != 0U;
    uint32_t held = inbox_view_audit_held(run->audit, refused);
    uint32_t matching = 0;
    uint16_t items = 0;
    for (uint32_t back = 0; back < held; back++) {
        if (inbox_view_audit_matches(inbox_view_audit_newest(run->audit, refused, back), filter)) matching += 1U;
    }
    (void)inbox_ask_narrow_u16(matching <= UINT16_MAX ? matching : UINT16_MAX, &items);
    return items;
}

static void inbox_ask_store_audit_filter(inbox_ask_run *run, const inbox_view_audit_filter *filter,
                                         uint32_t offset) {
    memcpy(run->answer->thread_id, filter->thread_id, MAIL_ID_BYTES);
    memcpy(run->viewed->thread_id, filter->thread_id, MAIL_ID_BYTES);
    run->answer->audit_filter_action = filter->action;
    run->answer->audit_filter_flags = filter->flags;
    run->answer->audit_filter_person = filter->person;
    run->answer->from_day = filter->from_day;
    run->answer->to_day = filter->to_day;
    run->answer->offset = offset;
}

void inbox_ask_handle_audit(inbox_ask_run *run) {
    inbox_view_audit_filter filter;
    uint32_t offset = 0;
    uint16_t items;
    memset(&filter, 0, sizeof filter);
    if (!inbox_ask_keys_ok(run, inbox_ask_audit_keys, sizeof inbox_ask_audit_keys / sizeof inbox_ask_audit_keys[0])) return;
    if (!inbox_ask_read_audit_args(run, &filter, &offset)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, 0U);
        return;
    }
    inbox_ask_store_audit_filter(run, &filter, offset);
    items = inbox_ask_count_audit(run, &filter);
    run->answer->items = items;
    run->viewed->items = items;
    inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_ALLOWED, MAIL_INBOX_AUDIT_ALLOWED, 0U);
}
