#include <string.h>

#include "systems/inbox/mail/inbox_setup/tests/inbox_setup_bench.h"
#include "lib/view/rows/rows.h"

static messages_state inbox_setup_bench_msg_state;
static replies_state inbox_setup_bench_rep_state;
static inbox_view_state inbox_setup_bench_view_state;
static inbox_setup_state inbox_setup_bench_mod_state;
static _Alignas(8) unsigned char inbox_setup_bench_area_buf[INBOX_SETUP_BENCH_AREA];
static _Alignas(8) unsigned char inbox_setup_bench_journal[INBOX_SETUP_BENCH_JOURNAL];
static _Alignas(8) unsigned char inbox_setup_bench_scratch[INBOX_SETUP_SCRATCH_BYTES];
static _Alignas(8) unsigned char inbox_setup_bench_buf[CALL_REQUEST_BYTES + 4096];
static bool inbox_setup_bench_has_reply;
static call_reply inbox_setup_bench_reply_fixed;
static char inbox_setup_bench_reply_text[8192];
static bool inbox_setup_bench_has_viewed;
static mail_setup_viewed inbox_setup_bench_viewed_rec;
static uint32_t inbox_setup_bench_viewed_seen;
static uint32_t inbox_setup_bench_removed_seen;
static uint32_t inbox_setup_bench_erased_seen;
static uint32_t inbox_setup_bench_access_seen;
static uint32_t inbox_setup_bench_window_seen;
static uint32_t inbox_setup_bench_retention_seen;
static uint32_t inbox_setup_bench_outputs_seen;

static const ev_instance inbox_setup_bench_insts[] = {
    {.module = &messages_module, .state = &inbox_setup_bench_msg_state,
     .state_bytes = sizeof inbox_setup_bench_msg_state},
    {.module = &replies_module, .state = &inbox_setup_bench_rep_state,
     .state_bytes = sizeof inbox_setup_bench_rep_state},
    {.module = &inbox_view_module, .state = &inbox_setup_bench_view_state,
     .state_bytes = sizeof inbox_setup_bench_view_state},
    {.module = &inbox_setup_module, .state = &inbox_setup_bench_mod_state,
     .state_bytes = sizeof inbox_setup_bench_mod_state},
};

static const ev_subsystem inbox_setup_bench_sub = {
    .name = "mail", .catalog = &mail_catalog, .instances = inbox_setup_bench_insts, .instance_count = 4};

static const ev_kind_ref inbox_setup_bench_inputs[] = {
    {MAIL_RECEIVE_MESSAGE, &mail_receive_message_entry},
    {MAIL_CALL_ASKED, &call_asked_entry},
};

static void inbox_setup_bench_clear_obs(void) {
    inbox_setup_bench_has_reply = false;
    inbox_setup_bench_has_viewed = false;
    memset(&inbox_setup_bench_reply_fixed, 0, sizeof inbox_setup_bench_reply_fixed);
    memset(&inbox_setup_bench_viewed_rec, 0, sizeof inbox_setup_bench_viewed_rec);
    inbox_setup_bench_viewed_seen = 0U;
    inbox_setup_bench_removed_seen = 0U;
    inbox_setup_bench_erased_seen = 0U;
    inbox_setup_bench_access_seen = 0U;
    inbox_setup_bench_window_seen = 0U;
    inbox_setup_bench_retention_seen = 0U;
    inbox_setup_bench_outputs_seen = 0U;
}

static void inbox_setup_bench_record_reply(const ev_head *head, const unsigned char *payload) {
    core_buf_t render;
    call_reply fixed;
    if (head->len < sizeof fixed) return;
    memcpy(&fixed, payload, sizeof fixed);
    if (head->len != sizeof fixed + fixed.bytes) return;
    if (!core_buf_init(&render, inbox_setup_bench_reply_text, sizeof inbox_setup_bench_reply_text)) return;
    if (rows_render(payload + sizeof fixed, fixed.bytes, &render) != ROWS_RENDERED) return;
    {
        size_t used = core_buf_len(&render);
        uint32_t used32 = 0;
        if (used > UINT32_MAX) return;
        memcpy(&used32, &used, sizeof used32);
        fixed.bytes = used32;
    }
    inbox_setup_bench_reply_fixed = fixed;
    inbox_setup_bench_has_reply = true;
}

static bool inbox_setup_bench_u8(size_t value, uint8_t *result) {
    if (value > UINT8_MAX || result == NULL) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static bool inbox_setup_bench_u16(size_t value, uint16_t *result) {
    if (value > UINT16_MAX || result == NULL) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static bool inbox_setup_bench_u32(size_t value, uint32_t *result) {
    if (value > UINT32_MAX || result == NULL) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static void inbox_setup_bench_note_event(uint16_t kind) {
    if (kind == MAIL_MESSAGE_REMOVED) inbox_setup_bench_removed_seen += 1U;
    else if (kind == MAIL_THREAD_ERASED) inbox_setup_bench_erased_seen += 1U;
    else if (kind == MAIL_ACCESS_SET) inbox_setup_bench_access_seen += 1U;
    else if (kind == MAIL_ANSWER_WINDOW_SET) inbox_setup_bench_window_seen += 1U;
    else if (kind == MAIL_RETENTION_SET) inbox_setup_bench_retention_seen += 1U;
}

static void inbox_setup_bench_collect(const inbox_setup_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) continue;
        inbox_setup_bench_outputs_seen += 1U;
        if (head.kind == MAIL_CALL_REPLY) inbox_setup_bench_record_reply(&head, payload);
        else if (head.kind == MAIL_SETUP_VIEWED && head.len == sizeof(mail_setup_viewed)) {
            memcpy(&inbox_setup_bench_viewed_rec, payload, sizeof(mail_setup_viewed));
            inbox_setup_bench_has_viewed = true;
            inbox_setup_bench_viewed_seen += 1U;
        } else {
            inbox_setup_bench_note_event(head.kind);
        }
    }
}

bool inbox_setup_bench_open(inbox_setup_bench *bench) {
    evtest_config config = {.system_name = "inbox", .subsystem = &inbox_setup_bench_sub,
        .foreign = &inbox_foreign, .module = "mail.inbox_setup",
        .area = inbox_setup_bench_area_buf, .area_bytes = sizeof inbox_setup_bench_area_buf,
        .scratch = inbox_setup_bench_scratch, .scratch_bytes = sizeof inbox_setup_bench_scratch,
        .system_number = 8};
    evtest_kit_config extra = {.journal = inbox_setup_bench_journal,
        .journal_bytes = sizeof inbox_setup_bench_journal, .step_bytes = 524288,
        .inputs = inbox_setup_bench_inputs, .input_count = 2};
    memset(bench, 0, sizeof *bench);
    memset(&inbox_setup_bench_msg_state, 0, sizeof inbox_setup_bench_msg_state);
    memset(&inbox_setup_bench_rep_state, 0, sizeof inbox_setup_bench_rep_state);
    memset(&inbox_setup_bench_view_state, 0, sizeof inbox_setup_bench_view_state);
    memset(&inbox_setup_bench_mod_state, 0, sizeof inbox_setup_bench_mod_state);
    inbox_setup_bench_clear_obs();
    bench->next_conn = 1U;
    bench->time_us = (int64_t)INBOX_SETUP_BENCH_START_S * 1000000LL;
    return evtest_kit_open(&bench->kit, &config, &extra, NULL) == EVTEST_OK;
}

static bool inbox_setup_bench_step(inbox_setup_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench->time_us};
    if (evtest_kit_step(&bench->kit, &event) != EVTEST_OK) return false;
    inbox_setup_bench_collect(bench);
    return true;
}

static bool inbox_setup_bench_fold(inbox_setup_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = bench->time_us, .stored = true};
    return evtest_kit_fold(&bench->kit, &event) == EVTEST_OK;
}

bool inbox_setup_bench_seed_owner(inbox_setup_bench *bench, const char *email) {
    size_t len = strlen(email);
    people_owners_seeded event;
    uint8_t len_u8 = 0;
    uint32_t total = 0;
    memset(&event, 0, sizeof event);
    if (!inbox_setup_bench_u8(len, &len_u8) || !inbox_setup_bench_u32(sizeof event + len, &total)) return false;
    event.count = 1U;
    event.email_1_bytes = len_u8;
    memcpy(inbox_setup_bench_buf, &event, sizeof event);
    memcpy(inbox_setup_bench_buf + sizeof event, email, len);
    return inbox_setup_bench_fold(bench, INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, inbox_setup_bench_buf, total);
}

bool inbox_setup_bench_add_person(inbox_setup_bench *bench, uint32_t person, const char *name, const char *email) {
    size_t name_len = strlen(name);
    size_t email_len = strlen(email);
    uint16_t name_u16 = 0;
    uint16_t email_u16 = 0;
    uint32_t total = 0;
    people_added event;
    if (!inbox_setup_bench_u16(name_len, &name_u16) || !inbox_setup_bench_u16(email_len, &email_u16)) return false;
    if (!inbox_setup_bench_u32(sizeof event + name_len + email_len, &total)) return false;
    event = (people_added){.person = person, .name_bytes = name_u16, .email_bytes = email_u16};
    memcpy(inbox_setup_bench_buf, &event, sizeof event);
    memcpy(inbox_setup_bench_buf + sizeof event, name, name_len);
    memcpy(inbox_setup_bench_buf + sizeof event + name_len, email, email_len);
    return inbox_setup_bench_fold(bench, INBOX_FOREIGN_PEOPLE_ADDED, inbox_setup_bench_buf, total);
}

bool inbox_setup_bench_remove_person(inbox_setup_bench *bench, uint32_t person) {
    people_removed event = {.person = person};
    return inbox_setup_bench_fold(bench, INBOX_FOREIGN_PEOPLE_REMOVED, &event, sizeof event);
}

bool inbox_setup_bench_receive(inbox_setup_bench *bench, const inbox_setup_msg_spec *spec) {
    mail_receive_message event;
    memset(&event, 0, sizeof event);
    memset(event.ext_id_hash, spec->msg_tag, MAIL_HASH_BYTES);
    memset(event.thread_key_hash, spec->thread_tag, MAIL_HASH_BYTES);
    memset(event.text_hash, spec->msg_tag ^ 0x5AU, MAIL_HASH_BYTES);
    memset(event.sender_hash, spec->thread_tag ^ 0xA5U, MAIL_HASH_BYTES);
    event.text_bytes = 32U;
    event.channel = spec->channel;
    if (spec->out_thread != NULL &&
        !mail_messages_derive_thread_id(spec->channel, event.thread_key_hash, spec->out_thread)) {
        return false;
    }
    return inbox_setup_bench_step(bench, MAIL_RECEIVE_MESSAGE, &event, sizeof event);
}

bool inbox_setup_bench_call(inbox_setup_bench *bench, const inbox_setup_call_spec *spec) {
    size_t len = strlen(spec->args_json);
    uint32_t len_u32 = 0;
    uint32_t total = 0;
    call_request req;
    inbox_setup_bench_clear_obs();
    if (!inbox_setup_bench_u32(len, &len_u32) || !inbox_setup_bench_u32(sizeof req + len, &total)) return false;
    if (total > sizeof inbox_setup_bench_buf) return false;
    req = (call_request){.ticket = {.conn = bench->next_conn, .person = spec->person,
                                    .tool = spec->tool, .caller = spec->caller},
                         .starts = 1U, .address = {.system = 8U, .slot = 1U}, .args_bytes = len_u32};
    bench->next_conn += 1U;
    memcpy(inbox_setup_bench_buf, &req, sizeof req);
    if (len_u32 > 0U) memcpy(inbox_setup_bench_buf + sizeof req, spec->args_json, len_u32);
    return inbox_setup_bench_step(bench, MAIL_CALL_ASKED, inbox_setup_bench_buf, total);
}

bool inbox_setup_bench_last_reply(call_reply *fixed, char *text, size_t cap) {
    size_t len = strlen(inbox_setup_bench_reply_text);
    if (!inbox_setup_bench_has_reply || len >= cap) return false;
    if (fixed != NULL) *fixed = inbox_setup_bench_reply_fixed;
    memcpy(text, inbox_setup_bench_reply_text, len + 1U);
    return true;
}

bool inbox_setup_bench_last_viewed(mail_setup_viewed *viewed) {
    if (!inbox_setup_bench_has_viewed) return false;
    if (viewed != NULL) *viewed = inbox_setup_bench_viewed_rec;
    return true;
}

uint32_t inbox_setup_bench_viewed_count(void) { return inbox_setup_bench_viewed_seen; }
uint32_t inbox_setup_bench_removed_count(void) { return inbox_setup_bench_removed_seen; }
uint32_t inbox_setup_bench_erased_count(void) { return inbox_setup_bench_erased_seen; }
uint32_t inbox_setup_bench_access_count(void) { return inbox_setup_bench_access_seen; }
uint32_t inbox_setup_bench_window_count(void) { return inbox_setup_bench_window_seen; }
uint32_t inbox_setup_bench_retention_count(void) { return inbox_setup_bench_retention_seen; }
const mail_messages_book *inbox_setup_bench_messages(void) { return &inbox_setup_bench_msg_state.book; }
const mail_replies_book *inbox_setup_bench_replies(void) { return &inbox_setup_bench_rep_state.book; }
const inbox_view_access_book *inbox_setup_bench_access(void) { return &inbox_setup_bench_view_state.access; }
const inbox_setup_audit_book *inbox_setup_bench_audit(void) { return &inbox_setup_bench_mod_state.audit; }

void inbox_setup_bench_hex(const uint8_t *bytes, size_t count, char *out) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < count; index++) {
        out[index * 2U] = digits[(bytes[index] >> 4U) & 0x0FU];
        out[index * 2U + 1U] = digits[bytes[index] & 0x0FU];
    }
    out[count * 2U] = '\0';
}

bool inbox_setup_audit_fold_viewed(inbox_setup_bench *bench, const mail_setup_viewed *event) {
    if (bench == NULL || event == NULL) return false;
    return inbox_setup_bench_fold(bench, MAIL_SETUP_VIEWED, event, sizeof *event);
}

bool inbox_setup_audit_fold_removed(inbox_setup_bench *bench, const mail_message_removed *event) {
    if (bench == NULL || event == NULL) return false;
    return inbox_setup_bench_fold(bench, MAIL_MESSAGE_REMOVED, event, sizeof *event);
}

uint32_t inbox_setup_audit_output_total(void) {
    return inbox_setup_bench_outputs_seen;
}

static uint64_t inbox_setup_audit_digest_mix(uint64_t digest, const void *bytes, size_t count) {
    const unsigned char *data = bytes;
    for (size_t index = 0; index < count; index++) {
        digest ^= data[index];
        digest *= 1099511628211ULL;
    }
    return digest;
}

uint64_t inbox_setup_audit_state_digest(void) {
    uint64_t digest = 1469598103934665603ULL;
    digest = inbox_setup_audit_digest_mix(digest, &inbox_setup_bench_msg_state.book,
                                          sizeof inbox_setup_bench_msg_state.book);
    digest = inbox_setup_audit_digest_mix(digest, &inbox_setup_bench_rep_state.book,
                                          sizeof inbox_setup_bench_rep_state.book);
    digest = inbox_setup_audit_digest_mix(digest, &inbox_setup_bench_view_state.roles,
                                          sizeof inbox_setup_bench_view_state.roles);
    digest = inbox_setup_audit_digest_mix(digest, &inbox_setup_bench_view_state.access,
                                          sizeof inbox_setup_bench_view_state.access);
    return digest;
}

static bool inbox_setup_audit_step_prepare(const call_request *request, const char *args_json,
                                           uint32_t *total) {
    call_request copy = *request;
    uint32_t args_len = 0;
    size_t len;
    if (args_json == NULL) return false;
    len = strlen(args_json);
    if (len > sizeof inbox_setup_bench_buf - sizeof copy) return false;
    if (!inbox_setup_bench_u32(len, &args_len)) return false;
    if (!inbox_setup_bench_u32(sizeof copy + len, total)) return false;
    copy.args_bytes = args_len;
    memcpy(inbox_setup_bench_buf, &copy, sizeof copy);
    if (len > 0U) memcpy(inbox_setup_bench_buf + sizeof copy, args_json, len);
    return true;
}

evtest_rc inbox_setup_audit_step_call(inbox_setup_bench *bench, const call_request *request,
                                      const char *args_json, bool stored) {
    evtest_event event;
    evtest_rc result;
    uint32_t total = 0;
    if (bench == NULL || request == NULL) return EVTEST_ARG;
    if (!inbox_setup_audit_step_prepare(request, args_json, &total)) return EVTEST_ARG;
    inbox_setup_bench_clear_obs();
    event = (evtest_event){.kind = MAIL_CALL_ASKED, .len = total, .payload = inbox_setup_bench_buf,
                           .time_us = bench->time_us, .stored = stored};
    result = evtest_kit_step(&bench->kit, &event);
    if (result == EVTEST_OK) inbox_setup_bench_collect(bench);
    return result;
}
