#include <string.h>

#include "systems/inbox/mail/inbox_setup/src/inbox_setup_internal.h"

static const char *const inbox_setup_settings_keys[] = {"channel"};
static const char *const inbox_setup_grant_keys[] = {"person", "thread_id", "end_utc"};
static const char *const inbox_setup_revoke_keys[] = {"person", "thread_id"};
static const char *const inbox_setup_window_keys[] = {"channel", "window_s"};
static const char *const inbox_setup_retention_keys[] = {"channel", "open_days", "closed_days"};
static const char *const inbox_setup_erase_keys[] = {"thread_id", "confirm"};

static void inbox_setup_retention_of(const mail_messages_book *messages, uint8_t channel,
                                     uint16_t *open_days, uint16_t *closed_days) {
    const mail_retention_slot *slot = &messages->retention[channel - 1U];
    *open_days = slot->configured != 0U ? slot->open_days : MAIL_RETENTION_OPEN_DEFAULT_DAYS;
    *closed_days = slot->configured != 0U ? slot->closed_days : MAIL_RETENTION_CLOSED_DEFAULT_DAYS;
}

static bool inbox_setup_read_channel(const inbox_setup_run *run, bool optional, uint8_t *channel) {
    uint64_t raw = 0;
    bool given = false;
    *channel = 1U;
    if (optional) {
        if (!inbox_setup_read_u64_opt(run, "channel", &raw, &given)) return false;
        if (!given) return true;
    } else if (!inbox_setup_read_u64_req(run, "channel", &raw)) {
        return false;
    }
    return raw >= 1U && raw <= MAIL_CHANNELS_MAX && inbox_setup_narrow_u8(raw, channel);
}

static void inbox_setup_put_settings_tail(inbox_setup_writer *writer, const inbox_setup_run *run, uint8_t channel) {
    inbox_setup_put_cstr(writer, ",\"answer_window_s\":");
    inbox_setup_put_u64(writer, mail_replies_window_s(run->replies, channel));
    inbox_setup_put_cstr(writer, ",\"grants\":");
    inbox_setup_put_u64(writer, run->access->grant_count);
    inbox_setup_put_cstr(writer, ",\"erased\":");
    inbox_setup_put_u64(writer, run->access->erased_count);
    inbox_setup_put_cstr(writer, "}\n");
}

static void inbox_setup_write_settings(inbox_setup_run *run, uint8_t channel, uint16_t open_days,
                                       uint16_t closed_days) {
    inbox_setup_writer writer;
    inbox_setup_writer_init(&writer, run->scratch->text, sizeof run->scratch->text);
    inbox_setup_put_cstr(&writer, "{\"channel\":");
    inbox_setup_put_u64(&writer, channel);
    inbox_setup_put_cstr(&writer, ",\"open_days\":");
    inbox_setup_put_u64(&writer, open_days);
    inbox_setup_put_cstr(&writer, ",\"closed_days\":");
    inbox_setup_put_u64(&writer, closed_days);
    inbox_setup_put_settings_tail(&writer, run, channel);
    if (writer.overflow) {
        inbox_setup_reply(run, "Error: reply buffer overflow.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    run->scratch->text[writer.used] = '\0';
    inbox_setup_reply(run, run->scratch->text, 0U, MAIL_INBOX_AUDIT_ALLOWED);
}

void inbox_setup_handle_settings(inbox_setup_run *run) {
    uint8_t channel = 1U;
    uint16_t open_days = 0;
    uint16_t closed_days = 0;
    if (!inbox_setup_keys_ok(run, inbox_setup_settings_keys, 1U)) return;
    if (!inbox_setup_read_channel(run, true, &channel)) {
        inbox_setup_reply(run, "Refused: channel must be between 1 and 16.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    inbox_setup_retention_of(run->messages, channel, &open_days, &closed_days);
    inbox_setup_write_settings(run, channel, open_days, closed_days);
}

static bool inbox_setup_person_active(const inbox_view_roles_book *roles, uint32_t person) {
    const inbox_view_person *slot;
    if (person == 0U || person > INBOX_VIEW_PEOPLE_CAP) return false;
    slot = &roles->people[person - 1U];
    return (slot->held & INBOX_VIEW_HAS_ACTIVE) != 0U && slot->active != 0U;
}

static bool inbox_setup_check_grant_end(const inbox_setup_run *run, uint64_t end_raw, int64_t *end_utc) {
    *end_utc = 0;
    if (end_raw == 0U) return true;
    if (end_raw > (uint64_t)INT64_MAX) return false;
    memcpy(end_utc, &end_raw, sizeof *end_utc);
    if (*end_utc < run->now_utc) {
        inbox_setup_reply(run, "Refused: end_utc is already in the past.\n", 1U, MAIL_INBOX_AUDIT_REFUSED);
        return false;
    }
    if (*end_utc - run->now_utc > MAIL_SETUP_GRANT_MAX_S) {
        inbox_setup_reply(run, "Refused: end_utc exceeds maximum of 31536000 seconds ahead.\n",
                          1U, MAIL_INBOX_AUDIT_REFUSED);
        return false;
    }
    return true;
}

static bool inbox_setup_read_grant_args(inbox_setup_run *run, mail_access_set *req) {
    uint64_t person_raw = 0;
    uint64_t end_raw = 0;
    bool end_given = false;
    inbox_setup_hex_opt thread_opt = {.bytes = req->thread_id, .count = MAIL_ID_BYTES};
    if (!inbox_setup_read_u64_req(run, "person", &person_raw) || person_raw < 1U ||
        !inbox_setup_narrow_u32(person_raw, &req->person) ||
        !inbox_setup_read_hex_opt(run, "thread_id", &thread_opt) ||
        !inbox_setup_read_u64_opt(run, "end_utc", &end_raw, &end_given)) {
        inbox_setup_reply(run, "Refused: invalid grant argument.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return false;
    }
    if (!inbox_setup_person_active(run->roles, req->person)) {
        inbox_setup_reply(run, "Refused: person is unknown or removed.\n", 1U, MAIL_INBOX_AUDIT_REFUSED);
        return false;
    }
    return !end_given || inbox_setup_check_grant_end(run, end_raw, &req->end_utc);
}

void inbox_setup_handle_grant(inbox_setup_run *run) {
    mail_access_set req;
    memset(&req, 0, sizeof req);
    if (!inbox_setup_keys_ok(run, inbox_setup_grant_keys, sizeof inbox_setup_grant_keys / sizeof inbox_setup_grant_keys[0])) return;
    if (!inbox_setup_read_grant_args(run, &req)) return;
    req.enabled = 1U;
    memcpy(run->viewed->thread_id, req.thread_id, MAIL_ID_BYTES);
    run->viewed->items = 1U;
    if (!inbox_setup_emit_access_set(run->out, &req)) {
        inbox_setup_reply(run, "Error: failed to emit grant.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    inbox_setup_reply(run, "Granted responder access.\n", 0U, MAIL_INBOX_AUDIT_ALLOWED);
}

void inbox_setup_handle_revoke(inbox_setup_run *run) {
    mail_access_set req;
    uint64_t person_raw = 0;
    inbox_setup_hex_opt thread_opt = {.bytes = req.thread_id, .count = MAIL_ID_BYTES};
    memset(&req, 0, sizeof req);
    if (!inbox_setup_keys_ok(run, inbox_setup_revoke_keys, sizeof inbox_setup_revoke_keys / sizeof inbox_setup_revoke_keys[0])) return;
    if (!inbox_setup_read_u64_req(run, "person", &person_raw) || person_raw < 1U ||
        !inbox_setup_narrow_u32(person_raw, &req.person) ||
        !inbox_setup_read_hex_opt(run, "thread_id", &thread_opt)) {
        inbox_setup_reply(run, "Refused: invalid revoke argument.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    memcpy(run->viewed->thread_id, req.thread_id, MAIL_ID_BYTES);
    run->viewed->items = 1U;
    if (!inbox_setup_emit_access_set(run->out, &req)) {
        inbox_setup_reply(run, "Error: failed to emit revoke.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    inbox_setup_reply(run, "Revoked responder access.\n", 0U, MAIL_INBOX_AUDIT_ALLOWED);
}

static bool inbox_setup_read_window_args(inbox_setup_run *run, mail_answer_window_set *req) {
    uint64_t window_raw = 0;
    if (!inbox_setup_read_channel(run, false, &req->channel)) {
        inbox_setup_reply(run, "Refused: channel must be between 1 and 16.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return false;
    }
    if (!inbox_setup_read_u64_req(run, "window_s", &window_raw) || window_raw > MAIL_ANSWER_WINDOW_MAX_S ||
        !inbox_setup_narrow_u32(window_raw, &req->window_s)) {
        inbox_setup_reply(run, "Refused: window_s must be between 0 and 31536000 seconds.\n",
                          1U, MAIL_INBOX_AUDIT_INVALID);
        return false;
    }
    return true;
}

void inbox_setup_handle_window_set(inbox_setup_run *run) {
    mail_answer_window_set req;
    memset(&req, 0, sizeof req);
    if (!inbox_setup_keys_ok(run, inbox_setup_window_keys, sizeof inbox_setup_window_keys / sizeof inbox_setup_window_keys[0])) return;
    if (!inbox_setup_read_window_args(run, &req)) return;
    run->viewed->items = 1U;
    if (!inbox_setup_emit_window_set(run->out, &req)) {
        inbox_setup_reply(run, "Error: failed to emit window setting.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    inbox_setup_reply(run, "Updated answer window.\n", 0U, MAIL_INBOX_AUDIT_ALLOWED);
}

static bool inbox_setup_read_retention_args(inbox_setup_run *run, mail_retention_set *req) {
    uint64_t open_raw = 0;
    uint64_t closed_raw = 0;
    if (!inbox_setup_read_channel(run, false, &req->channel)) {
        inbox_setup_reply(run, "Refused: channel must be between 1 and 16.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return false;
    }
    if (!inbox_setup_read_u64_req(run, "open_days", &open_raw) || open_raw < MAIL_RETENTION_MIN_DAYS ||
        open_raw > MAIL_SETUP_OPEN_MAX_DAYS || !inbox_setup_narrow_u16(open_raw, &req->open_days)) {
        inbox_setup_reply(run, "Refused: open_days must be between 1 and 30 days.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return false;
    }
    if (!inbox_setup_read_u64_req(run, "closed_days", &closed_raw) || closed_raw < MAIL_RETENTION_MIN_DAYS ||
        closed_raw > MAIL_SETUP_CLOSED_MAX_DAYS || !inbox_setup_narrow_u16(closed_raw, &req->closed_days)) {
        inbox_setup_reply(run, "Refused: closed_days must be between 1 and 7 days.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return false;
    }
    return true;
}

void inbox_setup_handle_retention_set(inbox_setup_run *run) {
    mail_retention_set req;
    memset(&req, 0, sizeof req);
    if (!inbox_setup_keys_ok(run, inbox_setup_retention_keys, sizeof inbox_setup_retention_keys / sizeof inbox_setup_retention_keys[0])) return;
    if (!inbox_setup_read_retention_args(run, &req)) return;
    run->viewed->items = 1U;
    if (!inbox_setup_emit_retention_set(run->out, &req)) {
        inbox_setup_reply(run, "Error: failed to emit retention setting.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    inbox_setup_reply(run, "Updated retention setting.\n", 0U, MAIL_INBOX_AUDIT_ALLOWED);
}

static bool inbox_setup_confirm_matches(const inbox_setup_run *run, const uint8_t thread_id[MAIL_ID_BYTES]) {
    args_field field = {.name = "confirm", .missing = "bad", .wrong = "bad"};
    core_str_t given = {NULL, 0};
    inbox_setup_writer writer;
    char want[64];
    if (args_string(run->reader, &field, &given) != ARGS_GIVEN) return false;
    inbox_setup_writer_init(&writer, want, sizeof want);
    inbox_setup_put_cstr(&writer, "erase thread ");
    inbox_setup_put_hex(&writer, thread_id, MAIL_ID_BYTES);
    if (writer.overflow || given.len != writer.used) return false;
    return memcmp(given.ptr, want, writer.used) == 0;
}

static uint32_t inbox_setup_count_live(const mail_messages_book *messages,
                                       const uint8_t thread_id[MAIL_ID_BYTES]) {
    uint32_t live = 0U;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &messages->messages[index];
        if (slot->state == MAIL_STATE_EMPTY || slot->state == MAIL_STATE_REMOVED) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        live += 1U;
    }
    return live;
}

static uint16_t inbox_setup_sweep_thread(const inbox_setup_run *run, const uint8_t thread_id[MAIL_ID_BYTES]) {
    uint16_t swept = 0U;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP && swept < INBOX_SETUP_ERASE_BATCH; index++) {
        const mail_message_slot *slot = &run->messages->messages[index];
        mail_message_removed fact;
        if (slot->state == MAIL_STATE_EMPTY || slot->state == MAIL_STATE_REMOVED) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        memset(&fact, 0, sizeof fact);
        memcpy(fact.message_id, slot->message_id, MAIL_ID_BYTES);
        memcpy(fact.blob_hash, slot->text_hash, MAIL_HASH_BYTES);
        fact.removed_utc = run->now_utc;
        fact.channel = slot->channel;
        fact.reason = MAIL_REMOVE_CLOSED_RETENTION;
        if (inbox_setup_emit_message_removed(run->out, &fact)) swept += 1U;
    }
    return swept;
}

static void inbox_setup_reply_erased(const inbox_setup_run *run, uint16_t swept, uint32_t remaining) {
    inbox_setup_writer writer;
    inbox_setup_writer_init(&writer, run->scratch->text, sizeof run->scratch->text);
    inbox_setup_put_cstr(&writer, "{\"erased\":true,\"swept\":");
    inbox_setup_put_u64(&writer, swept);
    inbox_setup_put_cstr(&writer, ",\"remaining\":");
    inbox_setup_put_u64(&writer, remaining);
    inbox_setup_put_cstr(&writer, "}\n");
    if (writer.overflow) {
        inbox_setup_reply(run, "Error: reply buffer overflow.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    run->scratch->text[writer.used] = '\0';
    inbox_setup_reply(run, run->scratch->text, 0U, MAIL_INBOX_AUDIT_ALLOWED);
}

static void inbox_setup_exec_erase(inbox_setup_run *run, const uint8_t thread_id[MAIL_ID_BYTES], bool already,
                                   uint32_t live) {
    uint16_t swept;
    if (!already) {
        mail_thread_erased erased = {.erased_utc = run->now_utc, .person = run->caller.person};
        memcpy(erased.thread_id, thread_id, MAIL_ID_BYTES);
        inbox_setup_emit_thread_erased(run->out, &erased);
    }
    swept = inbox_setup_sweep_thread(run, thread_id);
    run->viewed->items = swept;
    inbox_setup_reply_erased(run, swept, live > swept ? live - swept : 0U);
}

static void inbox_setup_run_erase(inbox_setup_run *run, const uint8_t thread_id[MAIL_ID_BYTES]) {
    bool already = inbox_view_thread_erased(run->access, thread_id);
    uint32_t live = inbox_setup_count_live(run->messages, thread_id);
    if (live == 0U) {
        inbox_setup_reply(run, inbox_view_not_found_text(), 1U, MAIL_INBOX_AUDIT_NOT_FOUND);
        return;
    }
    inbox_setup_exec_erase(run, thread_id, already, live);
}

void inbox_setup_handle_erase_thread(inbox_setup_run *run) {
    uint8_t thread_id[MAIL_ID_BYTES];
    if (!inbox_setup_keys_ok(run, inbox_setup_erase_keys, sizeof inbox_setup_erase_keys / sizeof inbox_setup_erase_keys[0])) return;
    if (!inbox_setup_read_hex_req(run, "thread_id", thread_id, MAIL_ID_BYTES)) {
        inbox_setup_reply(run, "Refused: invalid thread_id.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    memcpy(run->viewed->thread_id, thread_id, MAIL_ID_BYTES);
    if (!inbox_setup_confirm_matches(run, thread_id)) {
        inbox_setup_reply(run, "Refused: confirm must match 'erase thread <thread_id>'.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    inbox_setup_run_erase(run, thread_id);
}
