#include <string.h>

#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"
#include "lib/view/rows/rows.h"

static messages_state mail_link_bench_msg_state;
static replies_state mail_link_bench_rep_state;
static inbox_view_state mail_link_bench_view_state;
static mail_link_state mail_link_bench_mod_state;
static _Alignas(8) unsigned char mail_link_bench_area_buf[MAIL_LINK_BENCH_AREA];
static _Alignas(8) unsigned char mail_link_bench_journal[MAIL_LINK_BENCH_JOURNAL];
static _Alignas(8) unsigned char mail_link_bench_scratch[MAIL_LINK_SCRATCH_BYTES];
static _Alignas(8) unsigned char mail_link_bench_buf[CALL_REQUEST_BYTES + 4096];
static bool mail_link_bench_has_reply;
static call_reply mail_link_bench_reply_fixed;
static char mail_link_bench_reply_text[8192];
static bool mail_link_bench_has_viewed;
static mail_link_viewed mail_link_bench_viewed_rec;
static bool mail_link_bench_has_linked;
static mail_thread_linked mail_link_bench_linked_rec;
static bool mail_link_bench_has_unlinked;
static mail_thread_unlinked mail_link_bench_unlinked_rec;
static uint32_t mail_link_bench_viewed_seen;
static uint32_t mail_link_bench_linked_seen;
static uint32_t mail_link_bench_unlinked_seen;

static const ev_instance mail_link_bench_insts[] = {
    {.module = &messages_module, .state = &mail_link_bench_msg_state,
     .state_bytes = sizeof mail_link_bench_msg_state},
    {.module = &replies_module, .state = &mail_link_bench_rep_state,
     .state_bytes = sizeof mail_link_bench_rep_state},
    {.module = &inbox_view_module, .state = &mail_link_bench_view_state,
     .state_bytes = sizeof mail_link_bench_view_state},
    {.module = &mail_link_module, .state = &mail_link_bench_mod_state,
     .state_bytes = sizeof mail_link_bench_mod_state},
};

static const ev_subsystem mail_link_bench_sub = {
    .name = "mail", .catalog = &mail_catalog, .instances = mail_link_bench_insts, .instance_count = 4};

static const ev_kind_ref mail_link_bench_inputs[] = {
    {MAIL_RECEIVE_MESSAGE, &mail_receive_message_entry},
    {MAIL_CALL_ASKED, &call_asked_entry},
};

static void mail_link_bench_clear_obs(void) {
    mail_link_bench_has_reply = false;
    mail_link_bench_has_viewed = false;
    mail_link_bench_has_linked = false;
    mail_link_bench_has_unlinked = false;
    memset(&mail_link_bench_reply_fixed, 0, sizeof mail_link_bench_reply_fixed);
    memset(&mail_link_bench_viewed_rec, 0, sizeof mail_link_bench_viewed_rec);
    memset(&mail_link_bench_linked_rec, 0, sizeof mail_link_bench_linked_rec);
    memset(&mail_link_bench_unlinked_rec, 0, sizeof mail_link_bench_unlinked_rec);
    mail_link_bench_viewed_seen = 0U;
    mail_link_bench_linked_seen = 0U;
    mail_link_bench_unlinked_seen = 0U;
}

static void mail_link_bench_record_reply(const ev_head *head, const unsigned char *payload) {
    core_buf_t render;
    call_reply fixed;
    if (head->len < sizeof fixed) return;
    memcpy(&fixed, payload, sizeof fixed);
    if (head->len != sizeof fixed + fixed.bytes) return;
    if (!core_buf_init(&render, mail_link_bench_reply_text, sizeof mail_link_bench_reply_text)) return;
    if (rows_render(payload + sizeof fixed, fixed.bytes, &render) != ROWS_RENDERED) return;
    {
        size_t used = core_buf_len(&render);
        uint32_t used32 = 0;
        if (used > UINT32_MAX) return;
        memcpy(&used32, &used, sizeof used32);
        fixed.bytes = used32;
    }
    mail_link_bench_reply_fixed = fixed;
    mail_link_bench_has_reply = true;
}

static bool mail_link_bench_u8(size_t value, uint8_t *result) {
    if (value > UINT8_MAX || result == NULL) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static bool mail_link_bench_u16(size_t value, uint16_t *result) {
    if (value > UINT16_MAX || result == NULL) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static bool mail_link_bench_u32(size_t value, uint32_t *result) {
    if (value > UINT32_MAX || result == NULL) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static void mail_link_bench_record_event(const ev_head *head, const unsigned char *payload) {
    if (head->kind == MAIL_LINK_VIEWED && head->len == sizeof(mail_link_viewed)) {
        memcpy(&mail_link_bench_viewed_rec, payload, sizeof(mail_link_viewed));
        mail_link_bench_has_viewed = true;
        mail_link_bench_viewed_seen += 1U;
    } else if (head->kind == MAIL_THREAD_LINKED && head->len == sizeof(mail_thread_linked)) {
        memcpy(&mail_link_bench_linked_rec, payload, sizeof(mail_thread_linked));
        mail_link_bench_has_linked = true;
        mail_link_bench_linked_seen += 1U;
    } else if (head->kind == MAIL_THREAD_UNLINKED && head->len == sizeof(mail_thread_unlinked)) {
        memcpy(&mail_link_bench_unlinked_rec, payload, sizeof(mail_thread_unlinked));
        mail_link_bench_has_unlinked = true;
        mail_link_bench_unlinked_seen += 1U;
    }
}

static void mail_link_bench_collect(const mail_link_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) continue;
        if (head.kind == MAIL_CALL_REPLY) mail_link_bench_record_reply(&head, payload);
        else mail_link_bench_record_event(&head, payload);
    }
}

bool mail_link_bench_open(mail_link_bench *bench) {
    evtest_config config = {.system_name = "inbox", .subsystem = &mail_link_bench_sub,
        .foreign = &inbox_foreign, .module = "mail.mail_link",
        .area = mail_link_bench_area_buf, .area_bytes = sizeof mail_link_bench_area_buf,
        .scratch = mail_link_bench_scratch, .scratch_bytes = sizeof mail_link_bench_scratch,
        .system_number = 8};
    evtest_kit_config extra = {.journal = mail_link_bench_journal,
        .journal_bytes = sizeof mail_link_bench_journal, .step_bytes = 524288,
        .inputs = mail_link_bench_inputs, .input_count = 2};
    memset(bench, 0, sizeof *bench);
    memset(&mail_link_bench_msg_state, 0, sizeof mail_link_bench_msg_state);
    memset(&mail_link_bench_rep_state, 0, sizeof mail_link_bench_rep_state);
    memset(&mail_link_bench_view_state, 0, sizeof mail_link_bench_view_state);
    memset(&mail_link_bench_mod_state, 0, sizeof mail_link_bench_mod_state);
    mail_link_bench_clear_obs();
    bench->next_conn = 1U;
    bench->time_us = (int64_t)MAIL_LINK_BENCH_START_S * 1000000LL;
    return evtest_kit_open(&bench->kit, &config, &extra, NULL) == EVTEST_OK;
}

static bool mail_link_bench_step(mail_link_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench->time_us};
    if (evtest_kit_step(&bench->kit, &event) != EVTEST_OK) return false;
    mail_link_bench_collect(bench);
    return true;
}

bool mail_link_bench_fold_raw(mail_link_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = bench->time_us, .stored = true};
    return evtest_kit_fold(&bench->kit, &event) == EVTEST_OK;
}

bool mail_link_bench_seed_owner(mail_link_bench *bench, const char *email) {
    size_t len = strlen(email);
    people_owners_seeded event;
    uint8_t len_u8 = 0;
    uint32_t total = 0;
    memset(&event, 0, sizeof event);
    if (!mail_link_bench_u8(len, &len_u8) || !mail_link_bench_u32(sizeof event + len, &total)) return false;
    event.count = 1U;
    event.email_1_bytes = len_u8;
    memcpy(mail_link_bench_buf, &event, sizeof event);
    memcpy(mail_link_bench_buf + sizeof event, email, len);
    return mail_link_bench_fold_raw(bench, INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, mail_link_bench_buf, total);
}

bool mail_link_bench_add_person(mail_link_bench *bench, uint32_t person, const char *name, const char *email) {
    size_t name_len = strlen(name);
    size_t email_len = strlen(email);
    uint16_t name_u16 = 0;
    uint16_t email_u16 = 0;
    uint32_t total = 0;
    people_added event;
    if (!mail_link_bench_u16(name_len, &name_u16) || !mail_link_bench_u16(email_len, &email_u16)) return false;
    if (!mail_link_bench_u32(sizeof event + name_len + email_len, &total)) return false;
    event = (people_added){.person = person, .name_bytes = name_u16, .email_bytes = email_u16};
    memcpy(mail_link_bench_buf, &event, sizeof event);
    memcpy(mail_link_bench_buf + sizeof event, name, name_len);
    memcpy(mail_link_bench_buf + sizeof event + name_len, email, email_len);
    return mail_link_bench_fold_raw(bench, INBOX_FOREIGN_PEOPLE_ADDED, mail_link_bench_buf, total);
}

bool mail_link_bench_remove_person(mail_link_bench *bench, uint32_t person) {
    people_removed event = {.person = person};
    return mail_link_bench_fold_raw(bench, INBOX_FOREIGN_PEOPLE_REMOVED, &event, sizeof event);
}

bool mail_link_bench_grant(mail_link_bench *bench, uint32_t person, const uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_access_set event = {.end_utc = 0, .person = person, .enabled = 1U};
    if (thread_id != NULL) memcpy(event.thread_id, thread_id, MAIL_ID_BYTES);
    return mail_link_bench_fold_raw(bench, MAIL_ACCESS_SET, &event, sizeof event);
}

bool mail_link_bench_erase(mail_link_bench *bench, uint32_t person, const uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_thread_erased event = {.erased_utc = bench->time_us / 1000000LL, .person = person};
    memcpy(event.thread_id, thread_id, MAIL_ID_BYTES);
    return mail_link_bench_fold_raw(bench, MAIL_THREAD_ERASED, &event, sizeof event);
}

bool mail_link_bench_receive(mail_link_bench *bench, const mail_link_msg_spec *spec) {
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
    return mail_link_bench_step(bench, MAIL_RECEIVE_MESSAGE, &event, sizeof event);
}

bool mail_link_bench_call(mail_link_bench *bench, const mail_link_call_spec *spec) {
    size_t len = strlen(spec->args_json);
    uint32_t len_u32 = 0;
    uint32_t total = 0;
    call_request req;
    mail_link_bench_clear_obs();
    if (!mail_link_bench_u32(len, &len_u32) || !mail_link_bench_u32(sizeof req + len, &total)) return false;
    if (total > sizeof mail_link_bench_buf) return false;
    req = (call_request){.ticket = {.conn = bench->next_conn, .person = spec->person,
                                    .tool = spec->tool, .caller = spec->caller},
                         .starts = 1U, .address = {.system = 8U, .slot = 1U}, .args_bytes = len_u32};
    bench->next_conn += 1U;
    memcpy(mail_link_bench_buf, &req, sizeof req);
    if (len_u32 > 0U) memcpy(mail_link_bench_buf + sizeof req, spec->args_json, len_u32);
    return mail_link_bench_step(bench, MAIL_CALL_ASKED, mail_link_bench_buf, total);
}

bool mail_link_audit_bench_call_raw(mail_link_bench *bench, const call_request *request,
                                    const char *args_json, uint32_t tail_bytes) {
    call_request local;
    uint32_t total = 0;
    if (bench == NULL || request == NULL) return false;
    if (args_json == NULL && tail_bytes > 0U) return false;
    if (tail_bytes > sizeof mail_link_bench_buf - sizeof local) return false;
    local = *request;
    mail_link_bench_clear_obs();
    if (!mail_link_bench_u32(sizeof local + (size_t)tail_bytes, &total)) return false;
    memcpy(mail_link_bench_buf, &local, sizeof local);
    if (tail_bytes > 0U) memcpy(mail_link_bench_buf + sizeof local, args_json, tail_bytes);
    return mail_link_bench_step(bench, MAIL_CALL_ASKED, mail_link_bench_buf, total);
}

bool mail_link_bench_last_reply(call_reply *fixed, char *text, size_t cap) {
    size_t len = strlen(mail_link_bench_reply_text);
    if (!mail_link_bench_has_reply || len >= cap) return false;
    if (fixed != NULL) *fixed = mail_link_bench_reply_fixed;
    memcpy(text, mail_link_bench_reply_text, len + 1U);
    return true;
}

bool mail_link_bench_last_viewed(mail_link_viewed *viewed) {
    if (!mail_link_bench_has_viewed) return false;
    if (viewed != NULL) *viewed = mail_link_bench_viewed_rec;
    return true;
}

bool mail_link_bench_last_linked(mail_thread_linked *event) {
    if (!mail_link_bench_has_linked) return false;
    if (event != NULL) *event = mail_link_bench_linked_rec;
    return true;
}

bool mail_link_bench_last_unlinked(mail_thread_unlinked *event) {
    if (!mail_link_bench_has_unlinked) return false;
    if (event != NULL) *event = mail_link_bench_unlinked_rec;
    return true;
}

uint32_t mail_link_bench_viewed_count(void) { return mail_link_bench_viewed_seen; }
uint32_t mail_link_bench_linked_count(void) { return mail_link_bench_linked_seen; }
uint32_t mail_link_bench_unlinked_count(void) { return mail_link_bench_unlinked_seen; }
const mail_messages_book *mail_link_bench_messages(void) { return &mail_link_bench_msg_state.book; }
const mail_link_audit_book *mail_link_bench_audit(void) { return &mail_link_bench_mod_state.audit; }
const inbox_view_roles_book *mail_link_audit_bench_roles(void) { return &mail_link_bench_view_state.roles; }
const inbox_view_access_book *mail_link_audit_bench_access(void) { return &mail_link_bench_view_state.access; }

void mail_link_bench_hex(const uint8_t *bytes, size_t count, char *out) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < count; index++) {
        out[index * 2U] = digits[(bytes[index] >> 4U) & 0x0FU];
        out[index * 2U + 1U] = digits[bytes[index] & 0x0FU];
    }
    out[count * 2U] = '\0';
}
