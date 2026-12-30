#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/inbox/mail/inbox_ask/tests/inbox_ask_bench.h"
#include "lib/view/rows/rows.h"

static messages_state inbox_ask_bench_msg_state;
static replies_state inbox_ask_bench_rep_state;
static inbox_view_state inbox_ask_bench_view_state;
static _Alignas(8) unsigned char inbox_ask_bench_area_buf[INBOX_ASK_BENCH_AREA];
static _Alignas(8) unsigned char inbox_ask_bench_journal[INBOX_ASK_BENCH_JOURNAL];
static _Alignas(8) unsigned char inbox_ask_bench_scratch[INBOX_ASK_SCRATCH_BYTES];
static _Alignas(8) unsigned char inbox_ask_bench_buf[CALL_REQUEST_BYTES + 4096];
static inbox_ask_bench *inbox_ask_bench_active;
static bool inbox_ask_bench_has_reply;
static call_reply inbox_ask_bench_reply_fixed;
static char inbox_ask_bench_reply_text[65536];
static bool inbox_ask_bench_has_viewed;
static mail_inbox_viewed inbox_ask_bench_viewed_rec;
static bool inbox_ask_bench_has_answered;
static mail_inbox_answered inbox_ask_bench_answered_rec;

typedef struct inbox_ask_bench_tally {
    uint16_t kind;
    uint32_t count;
} inbox_ask_bench_tally;

static inbox_ask_bench_tally inbox_ask_bench_tallies[] = {
    {.kind = MAIL_INBOX_VIEWED},
    {.kind = MAIL_CALL_REPLY},
    {.kind = MAIL_INBOX_ANSWERED},
    {.kind = MAIL_MARK_SEEN},
    {.kind = MAIL_MARK_DROPPED},
    {.kind = MAIL_MESSAGE_SEEN},
    {.kind = MAIL_MESSAGE_DROPPED},
    {.kind = MAIL_REPLY_DRAFT},
    {.kind = MAIL_REPLY_DRAFTED},
    {.kind = MAIL_REPLY_REWRITE},
    {.kind = MAIL_REPLY_REWRITTEN},
    {.kind = MAIL_REPLY_APPROVE},
    {.kind = MAIL_REPLY_APPROVED},
    {.kind = MAIL_REPLY_READY},
    {.kind = MAIL_REPLY_WITHDRAW},
    {.kind = MAIL_REPLY_WITHDRAWN},
    {.kind = MAIL_REPLY_RESOLVE_UNKNOWN},
    {.kind = MAIL_REPLY_RESOLVED},
    {.kind = MAIL_REPLY_REJECTED},
};

static const ev_instance inbox_ask_bench_insts[] = {
    {.module = &messages_module, .state = &inbox_ask_bench_msg_state,
     .state_bytes = sizeof inbox_ask_bench_msg_state},
    {.module = &replies_module, .state = &inbox_ask_bench_rep_state,
     .state_bytes = sizeof inbox_ask_bench_rep_state},
    {.module = &inbox_view_module, .state = &inbox_ask_bench_view_state,
     .state_bytes = sizeof inbox_ask_bench_view_state},
    {.module = &inbox_ask_module},
};

static const ev_subsystem inbox_ask_bench_sub = {
    .name = "mail", .catalog = &mail_catalog, .instances = inbox_ask_bench_insts,
    .instance_count = 4};

static const ev_kind_ref inbox_ask_bench_inputs[] = {
    {MAIL_RECEIVE_MESSAGE, &mail_receive_message_entry},
    {MAIL_ACCESS_SET, &mail_access_set_entry},
    {MAIL_THREAD_ERASED, &mail_thread_erased_entry},
    {MAIL_SET_ANSWER_WINDOW, &mail_set_answer_window_entry},
    {MAIL_REPLY_UNKNOWN, &mail_reply_unknown_entry},
    {MAIL_CALL_ASKED, &call_asked_entry},
};

static bool inbox_ask_bench_u16_of(size_t value, uint16_t *result) {
    if (value > UINT16_MAX) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static bool inbox_ask_bench_u32_of(size_t value, uint32_t *result) {
    if (value > UINT32_MAX) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static void inbox_ask_bench_clear_obs(void) {
    inbox_ask_bench_has_reply = false;
    inbox_ask_bench_has_viewed = false;
    inbox_ask_bench_has_answered = false;
    memset(&inbox_ask_bench_reply_fixed, 0, sizeof inbox_ask_bench_reply_fixed);
    memset(&inbox_ask_bench_viewed_rec, 0, sizeof inbox_ask_bench_viewed_rec);
    memset(&inbox_ask_bench_answered_rec, 0, sizeof inbox_ask_bench_answered_rec);
    for (size_t index = 0; index < sizeof inbox_ask_bench_tallies / sizeof inbox_ask_bench_tallies[0]; index++) {
        inbox_ask_bench_tallies[index].count = 0U;
    }
}

static void inbox_ask_bench_tally_kind(uint16_t kind) {
    for (size_t index = 0; index < sizeof inbox_ask_bench_tallies / sizeof inbox_ask_bench_tallies[0]; index++) {
        if (inbox_ask_bench_tallies[index].kind == kind) inbox_ask_bench_tallies[index].count += 1U;
    }
}

static void inbox_ask_bench_zero_states(inbox_ask_bench *bench) {
    memset(bench, 0, sizeof *bench);
    memset(&inbox_ask_bench_msg_state, 0, sizeof inbox_ask_bench_msg_state);
    memset(&inbox_ask_bench_rep_state, 0, sizeof inbox_ask_bench_rep_state);
    memset(&inbox_ask_bench_view_state, 0, sizeof inbox_ask_bench_view_state);
    inbox_ask_bench_clear_obs();
    inbox_ask_bench_active = bench;
    bench->next_conn = 1U;
    bench->time_us = (int64_t)INBOX_ASK_BENCH_START_S * 1000000LL;
}

bool inbox_ask_bench_open(inbox_ask_bench *bench) {
    evtest_config config = {.system_name = "inbox", .subsystem = &inbox_ask_bench_sub,
                            .foreign = &inbox_foreign, .module = "mail.inbox_ask",
                            .area = inbox_ask_bench_area_buf, .area_bytes = sizeof inbox_ask_bench_area_buf,
                            .scratch = inbox_ask_bench_scratch,
                            .scratch_bytes = sizeof inbox_ask_bench_scratch,
                            .system_number = 8};
    evtest_kit_config extra = {.journal = inbox_ask_bench_journal,
                               .journal_bytes = sizeof inbox_ask_bench_journal, .step_bytes = 524288,
                               .inputs = inbox_ask_bench_inputs,
                               .input_count = sizeof inbox_ask_bench_inputs / sizeof inbox_ask_bench_inputs[0]};
    inbox_ask_bench_zero_states(bench);
    return evtest_kit_open(&bench->kit, &config, &extra, NULL) == EVTEST_OK;
}

void inbox_ask_bench_reset(inbox_ask_bench *bench) {
    testfit_sure(inbox_ask_bench_open(bench));
}

static bool inbox_ask_bench_reply_bytes(const core_buf_t *render, uint32_t *bytes) {
    size_t used = core_buf_len(render);
    uint32_t used32 = 0;
    if (used > UINT32_MAX) return false;
    memcpy(&used32, &used, sizeof used32);
    *bytes = used32;
    return true;
}

static void inbox_ask_bench_record_reply(const ev_head *head, const unsigned char *payload) {
    core_buf_t render;
    call_reply fixed;
    uint32_t bytes32 = 0;
    if (head->len < sizeof fixed) return;
    memcpy(&fixed, payload, sizeof fixed);
    if (head->len != sizeof fixed + fixed.bytes) return;
    if (!core_buf_init(&render, inbox_ask_bench_reply_text, sizeof inbox_ask_bench_reply_text)) return;
    if (rows_render(payload + sizeof fixed, fixed.bytes, &render) != ROWS_RENDERED) return;
    if (!inbox_ask_bench_reply_bytes(&render, &bytes32)) return;
    fixed.bytes = bytes32;
    inbox_ask_bench_reply_fixed = fixed;
    inbox_ask_bench_has_reply = true;
}

static void inbox_ask_bench_collect(const inbox_ask_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) continue;
        inbox_ask_bench_tally_kind(head.kind);
        if (head.kind == MAIL_CALL_REPLY) inbox_ask_bench_record_reply(&head, payload);
        else if (head.kind == MAIL_INBOX_VIEWED && head.len == sizeof inbox_ask_bench_viewed_rec) {
            memcpy(&inbox_ask_bench_viewed_rec, payload, sizeof inbox_ask_bench_viewed_rec);
            inbox_ask_bench_has_viewed = true;
        } else if (head.kind == MAIL_INBOX_ANSWERED && head.len == sizeof inbox_ask_bench_answered_rec) {
            memcpy(&inbox_ask_bench_answered_rec, payload, sizeof inbox_ask_bench_answered_rec);
            inbox_ask_bench_has_answered = true;
        }
    }
}

bool inbox_ask_bench_step(inbox_ask_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = bench->time_us, .stored = false};
    if (evtest_kit_step(&bench->kit, &event) != EVTEST_OK) return false;
    inbox_ask_bench_collect(bench);
    return true;
}

static bool inbox_ask_bench_fold(inbox_ask_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = bench->time_us, .stored = true};
    return evtest_kit_fold(&bench->kit, &event) == EVTEST_OK;
}

bool inbox_ask_bench_fold_stored(inbox_ask_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    return inbox_ask_bench_fold(bench, kind, payload, len);
}

bool inbox_ask_bench_add_person(inbox_ask_bench *bench, uint32_t person, const char *name, const char *email) {
    size_t name_len = strlen(name);
    size_t email_len = strlen(email);
    uint16_t name_u16 = 0;
    uint16_t email_u16 = 0;
    uint32_t total = 0;
    people_added event;
    if (!inbox_ask_bench_u16_of(name_len, &name_u16) || !inbox_ask_bench_u16_of(email_len, &email_u16)) return false;
    event = (people_added){.person = person, .name_bytes = name_u16, .email_bytes = email_u16};
    if (!inbox_ask_bench_u32_of(sizeof event + name_len + email_len, &total)) return false;
    if (total > sizeof inbox_ask_bench_buf) return false;
    memcpy(inbox_ask_bench_buf, &event, sizeof event);
    memcpy(inbox_ask_bench_buf + sizeof event, name, name_len);
    memcpy(inbox_ask_bench_buf + sizeof event + name_len, email, email_len);
    return inbox_ask_bench_fold(bench, INBOX_FOREIGN_PEOPLE_ADDED, inbox_ask_bench_buf, total);
}

bool inbox_ask_bench_seed_owner(inbox_ask_bench *bench, const char *email) {
    size_t len = strlen(email);
    uint8_t len_u8 = 0;
    uint32_t total = 0;
    people_owners_seeded event = {.count = 1};
    if (len > UINT8_MAX || !inbox_ask_bench_u32_of(sizeof event + len, &total)) return false;
    if (total > sizeof inbox_ask_bench_buf) return false;
    memcpy(&len_u8, &len, 1U);
    event.email_1_bytes = len_u8;
    memcpy(inbox_ask_bench_buf, &event, sizeof event);
    memcpy(inbox_ask_bench_buf + sizeof event, email, len);
    return inbox_ask_bench_fold(bench, INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, inbox_ask_bench_buf, total);
}

bool inbox_ask_bench_remove_person(inbox_ask_bench *bench, uint32_t person) {
    people_removed event = {.person = person};
    return inbox_ask_bench_fold(bench, INBOX_FOREIGN_PEOPLE_REMOVED, &event, sizeof event);
}

bool inbox_ask_bench_grant(inbox_ask_bench *bench, uint32_t person, const uint8_t thread_id[MAIL_ID_BYTES],
                           uint8_t enabled) {
    mail_access_set event = {.end_utc = 0, .person = person, .enabled = enabled};
    if (thread_id != NULL) memcpy(event.thread_id, thread_id, MAIL_ID_BYTES);
    return inbox_ask_bench_step(bench, MAIL_ACCESS_SET, &event, sizeof event);
}

bool inbox_ask_bench_receive(inbox_ask_bench *bench, uint8_t channel, uint8_t tag,
                             uint8_t out_thread[MAIL_ID_BYTES]) {
    mail_receive_message req;
    uint32_t text_byte = (uint32_t)tag ^ 0x5AU;
    uint32_t sender_byte = (uint32_t)tag ^ 0xA5U;
    memset(&req, 0, sizeof req);
    memset(req.ext_id_hash, tag, MAIL_HASH_BYTES);
    memset(req.thread_key_hash, tag, MAIL_HASH_BYTES);
    memset(req.text_hash, (int)text_byte, MAIL_HASH_BYTES);
    memset(req.sender_hash, (int)sender_byte, MAIL_HASH_BYTES);
    req.text_bytes = 32;
    req.channel = channel;
    if (out_thread != NULL && !mail_messages_derive_thread_id(channel, req.thread_key_hash, out_thread)) {
        return false;
    }
    return inbox_ask_bench_step(bench, MAIL_RECEIVE_MESSAGE, &req, sizeof req);
}

bool inbox_ask_bench_call_with(inbox_ask_bench *bench, const inbox_ask_bench_call_spec *spec) {
    uint32_t len_u32 = 0;
    uint32_t req_u32 = 0;
    call_request req;
    if (bench == NULL || spec == NULL || !inbox_ask_bench_u32_of(strlen(spec->args_json), &len_u32)) return false;
    if (!inbox_ask_bench_u32_of(sizeof req, &req_u32) || req_u32 + len_u32 > sizeof inbox_ask_bench_buf) return false;
    req = (call_request){.ticket = {.conn = bench->next_conn, .person = spec->person, .tool = spec->tool,
                                    .caller = spec->caller},
                         .starts = 1, .address = {.system = spec->system, .slot = spec->slot}, .args_bytes = len_u32};
    bench->next_conn += 1U;
    memcpy(inbox_ask_bench_buf, &req, sizeof req);
    if (len_u32 > 0U) memcpy(inbox_ask_bench_buf + sizeof req, spec->args_json, len_u32);
    return inbox_ask_bench_step(bench, MAIL_CALL_ASKED, inbox_ask_bench_buf, req_u32 + len_u32);
}

bool inbox_ask_bench_call(uint8_t caller, uint32_t person, uint16_t tool, const char *args_json) {
    inbox_ask_bench_call_spec spec = {.caller = caller, .person = person, .tool = tool,
                                      .system = 8, .slot = MAIL_SCOPE, .args_json = args_json};
    return inbox_ask_bench_call_with(inbox_ask_bench_active, &spec);
}

bool inbox_ask_bench_last_reply(call_reply *fixed, char *text, size_t cap) {
    if (!inbox_ask_bench_has_reply || inbox_ask_bench_reply_fixed.bytes >= cap) return false;
    *fixed = inbox_ask_bench_reply_fixed;
    if (fixed->bytes > 0U) memcpy(text, inbox_ask_bench_reply_text, fixed->bytes);
    text[fixed->bytes] = '\0';
    return true;
}

bool inbox_ask_bench_last_viewed(mail_inbox_viewed *viewed) {
    if (!inbox_ask_bench_has_viewed) return false;
    *viewed = inbox_ask_bench_viewed_rec;
    return true;
}

bool inbox_ask_bench_last_answered(mail_inbox_answered *answered) {
    if (!inbox_ask_bench_has_answered) return false;
    *answered = inbox_ask_bench_answered_rec;
    return true;
}

uint32_t inbox_ask_bench_count_kind(uint16_t kind) {
    for (size_t index = 0; index < sizeof inbox_ask_bench_tallies / sizeof inbox_ask_bench_tallies[0]; index++) {
        if (inbox_ask_bench_tallies[index].kind == kind) return inbox_ask_bench_tallies[index].count;
    }
    return 0U;
}

uint32_t inbox_ask_bench_action_count(void) {
    uint32_t total = 0U;
    for (size_t index = 0; index < sizeof inbox_ask_bench_tallies / sizeof inbox_ask_bench_tallies[0]; index++) {
        uint16_t kind = inbox_ask_bench_tallies[index].kind;
        if (kind == MAIL_INBOX_VIEWED || kind == MAIL_CALL_REPLY || kind == MAIL_INBOX_ANSWERED) continue;
        total += inbox_ask_bench_tallies[index].count;
    }
    return total;
}

void inbox_ask_bench_hex(const uint8_t *bytes, size_t count, char *result) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < count; index++) {
        result[index * 2U] = digits[(bytes[index] >> 4U) & 0x0FU];
        result[index * 2U + 1U] = digits[bytes[index] & 0x0FU];
    }
    result[count * 2U] = '\0';
}

const mail_messages_book *inbox_ask_bench_messages(const inbox_ask_bench *bench) {
    return evtest_state(&bench->kit.bench, "mail.messages", NULL);
}

const mail_replies_book *inbox_ask_bench_replies(const inbox_ask_bench *bench) {
    return evtest_state(&bench->kit.bench, "mail.replies", NULL);
}

const inbox_view_audit_book *inbox_ask_bench_audit(const inbox_ask_bench *bench) {
    return evtest_state(&bench->kit.bench, "mail.inbox_audit", NULL);
}
