#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/inbox/mail/inbox_view/tests/inbox_view_bench.h"
#include "lib/view/rows/rows.h"

static messages_state inbox_view_bench_msg_state;
static replies_state inbox_view_bench_rep_state;
static inbox_view_state inbox_view_bench_state;
static _Alignas(8) unsigned char inbox_view_bench_area_buf[INBOX_VIEW_BENCH_AREA];
static _Alignas(8) unsigned char inbox_view_bench_journal[INBOX_VIEW_BENCH_JOURNAL];
static _Alignas(8) unsigned char inbox_view_bench_scratch[INBOX_VIEW_SCRATCH_BYTES];
static _Alignas(8) unsigned char inbox_view_bench_tail_buf[512];
static bool inbox_view_bench_has_reply;
static call_reply inbox_view_bench_reply_fixed;
static char inbox_view_bench_reply_text[65536];
static char inbox_view_bench_blob_buf[65536];
static uint32_t inbox_view_bench_blob_used;
static uint32_t inbox_view_bench_parts;
static uint32_t inbox_view_bench_closes;
static uint32_t inbox_view_bench_replies_seen;

static const ev_instance inbox_view_bench_insts[] = {
    {.module = &messages_module, .state = &inbox_view_bench_msg_state,
     .state_bytes = sizeof inbox_view_bench_msg_state},
    {.module = &replies_module, .state = &inbox_view_bench_rep_state,
     .state_bytes = sizeof inbox_view_bench_rep_state},
    {.module = &inbox_view_module, .state = &inbox_view_bench_state,
     .state_bytes = sizeof inbox_view_bench_state},
};

static const ev_subsystem inbox_view_bench_sub = {
    .name = "mail", .catalog = &mail_catalog, .instances = inbox_view_bench_insts,
    .instance_count = 3};

static const ev_kind_ref inbox_view_bench_inputs[] = {
    {MAIL_RECEIVE_MESSAGE, &mail_receive_message_entry},
    {MAIL_CLOCK_TICK, &clock_tick_entry},
    {MAIL_ACCESS_SET, &mail_access_set_entry},
    {MAIL_THREAD_ERASED, &mail_thread_erased_entry},
    {MAIL_INBOX_VIEWED, &mail_inbox_viewed_entry},
    {MAIL_INBOX_ANSWERED, &mail_inbox_answered_entry},
};

static void inbox_view_bench_clear_obs(void) {
    inbox_view_bench_has_reply = false;
    memset(&inbox_view_bench_reply_fixed, 0, sizeof inbox_view_bench_reply_fixed);
    inbox_view_bench_blob_used = 0U;
    inbox_view_bench_parts = 0U;
    inbox_view_bench_closes = 0U;
    inbox_view_bench_replies_seen = 0U;
}

static bool inbox_view_bench_u16_of(size_t value, uint16_t *result) {
    if (value > UINT16_MAX) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static bool inbox_view_bench_u32_of(size_t value, uint32_t *result) {
    if (value > UINT32_MAX) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

bool inbox_view_bench_open(inbox_view_bench *bench) {
    evtest_config config = {.system_name = "inbox", .subsystem = &inbox_view_bench_sub,
                            .foreign = &inbox_foreign, .module = "mail.inbox_view",
                            .area = inbox_view_bench_area_buf, .area_bytes = sizeof inbox_view_bench_area_buf,
                            .scratch = inbox_view_bench_scratch,
                            .scratch_bytes = sizeof inbox_view_bench_scratch,
                            .system_number = 8};
    evtest_kit_config extra = {.journal = inbox_view_bench_journal,
                               .journal_bytes = sizeof inbox_view_bench_journal, .step_bytes = 524288,
                               .inputs = inbox_view_bench_inputs,
                               .input_count = sizeof inbox_view_bench_inputs / sizeof inbox_view_bench_inputs[0]};
    memset(bench, 0, sizeof *bench);
    memset(&inbox_view_bench_msg_state, 0, sizeof inbox_view_bench_msg_state);
    memset(&inbox_view_bench_rep_state, 0, sizeof inbox_view_bench_rep_state);
    memset(&inbox_view_bench_state, 0, sizeof inbox_view_bench_state);
    inbox_view_bench_clear_obs();
    bench->time_us = (int64_t)INBOX_VIEW_BENCH_START_S * 1000000LL;
    return evtest_kit_open(&bench->kit, &config, &extra, NULL) == EVTEST_OK;
}

void inbox_view_bench_reset(inbox_view_bench *bench) {
    testfit_sure(inbox_view_bench_open(bench));
}

static bool inbox_view_bench_reply_bytes(const core_buf_t *render, uint32_t *bytes) {
    size_t used = core_buf_len(render);
    uint32_t used32 = 0;
    if (used > UINT32_MAX) return false;
    memcpy(&used32, &used, sizeof used32);
    *bytes = used32;
    return true;
}

static void inbox_view_bench_record_reply(const ev_head *head, const unsigned char *payload) {
    core_buf_t render;
    call_reply fixed;
    uint32_t bytes32 = 0;
    if (head->len < sizeof fixed) return;
    memcpy(&fixed, payload, sizeof fixed);
    if (head->len != sizeof fixed + fixed.bytes) return;
    if (!core_buf_init(&render, inbox_view_bench_reply_text, sizeof inbox_view_bench_reply_text)) return;
    if (rows_render(payload + sizeof fixed, fixed.bytes, &render) != ROWS_RENDERED) return;
    if (!inbox_view_bench_reply_bytes(&render, &bytes32)) return;
    fixed.bytes = bytes32;
    inbox_view_bench_reply_fixed = fixed;
    inbox_view_bench_replies_seen += 1U;
    inbox_view_bench_has_reply = true;
}

static void inbox_view_bench_record_part(const ev_head *head, const unsigned char *payload) {
    io_blob_part part;
    if (head->len < sizeof part) return;
    memcpy(&part, payload, sizeof part);
    if (head->len != sizeof part + part.bytes) return;
    if (inbox_view_bench_blob_used + part.bytes >= sizeof inbox_view_bench_blob_buf) return;
    memcpy(inbox_view_bench_blob_buf + inbox_view_bench_blob_used, payload + sizeof part, part.bytes);
    inbox_view_bench_blob_used += part.bytes;
    inbox_view_bench_parts += 1U;
}

static void inbox_view_bench_collect(const inbox_view_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) continue;
        if (head.kind == MAIL_CALL_REPLY) inbox_view_bench_record_reply(&head, payload);
        else if (head.kind == MAIL_IO_BLOB_PART) inbox_view_bench_record_part(&head, payload);
        else if (head.kind == MAIL_IO_BLOB_CLOSE) inbox_view_bench_closes += 1U;
    }
}

bool inbox_view_bench_step(inbox_view_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = bench->time_us, .stored = false};
    if (evtest_kit_step(&bench->kit, &event) != EVTEST_OK) return false;
    inbox_view_bench_collect(bench);
    return true;
}

bool inbox_view_bench_step_stored(inbox_view_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = bench->time_us, .stored = true};
    if (evtest_kit_step(&bench->kit, &event) != EVTEST_OK) return false;
    inbox_view_bench_collect(bench);
    return true;
}

static bool inbox_view_bench_fold(inbox_view_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = bench->time_us, .stored = true};
    return evtest_kit_fold(&bench->kit, &event) == EVTEST_OK;
}

bool inbox_view_bench_add_person(inbox_view_bench *bench, uint32_t person, const char *name, const char *email) {
    size_t name_len = strlen(name);
    size_t email_len = strlen(email);
    uint16_t name_u16 = 0;
    uint16_t email_u16 = 0;
    uint32_t total = 0;
    people_added event;
    if (!inbox_view_bench_u16_of(name_len, &name_u16) || !inbox_view_bench_u16_of(email_len, &email_u16)) return false;
    event = (people_added){.person = person, .name_bytes = name_u16, .email_bytes = email_u16};
    if (!inbox_view_bench_u32_of(sizeof event + name_len + email_len, &total)) return false;
    if (total > sizeof inbox_view_bench_tail_buf) return false;
    memcpy(inbox_view_bench_tail_buf, &event, sizeof event);
    memcpy(inbox_view_bench_tail_buf + sizeof event, name, name_len);
    memcpy(inbox_view_bench_tail_buf + sizeof event + name_len, email, email_len);
    return inbox_view_bench_fold(bench, INBOX_FOREIGN_PEOPLE_ADDED, inbox_view_bench_tail_buf, total);
}

bool inbox_view_bench_seed_owner(inbox_view_bench *bench, const char *email) {
    size_t len = strlen(email);
    uint8_t len_u8 = 0;
    uint32_t total = 0;
    people_owners_seeded event = {.count = 1};
    if (len > UINT8_MAX || !inbox_view_bench_u32_of(sizeof event + len, &total)) return false;
    if (total > sizeof inbox_view_bench_tail_buf) return false;
    memcpy(&len_u8, &len, 1U);
    event.email_1_bytes = len_u8;
    memcpy(inbox_view_bench_tail_buf, &event, sizeof event);
    memcpy(inbox_view_bench_tail_buf + sizeof event, email, len);
    return inbox_view_bench_fold(bench, INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, inbox_view_bench_tail_buf, total);
}

bool inbox_view_bench_remove_person(inbox_view_bench *bench, uint32_t person) {
    people_removed event = {.person = person};
    return inbox_view_bench_fold(bench, INBOX_FOREIGN_PEOPLE_REMOVED, &event, sizeof event);
}

bool inbox_view_bench_receive_msg(inbox_view_bench *bench, uint8_t channel, uint8_t tag, uint32_t text_bytes) {
    mail_receive_message req;
    uint32_t text_byte = (uint32_t)tag ^ 0x5AU;
    uint32_t sender_byte = (uint32_t)tag ^ 0xA5U;
    memset(&req, 0, sizeof req);
    memset(req.ext_id_hash, tag, MAIL_HASH_BYTES);
    memset(req.thread_key_hash, tag, MAIL_HASH_BYTES);
    memset(req.text_hash, (int)text_byte, MAIL_HASH_BYTES);
    memset(req.sender_hash, (int)sender_byte, MAIL_HASH_BYTES);
    req.text_bytes = text_bytes;
    req.channel = channel;
    return inbox_view_bench_step(bench, MAIL_RECEIVE_MESSAGE, &req, sizeof req);
}

bool inbox_view_bench_last_reply(const inbox_view_bench *bench, call_reply *fixed, char *text, size_t cap) {
    (void)bench;
    if (!inbox_view_bench_has_reply || inbox_view_bench_reply_fixed.bytes >= cap) return false;
    *fixed = inbox_view_bench_reply_fixed;
    if (fixed->bytes > 0U) memcpy(text, inbox_view_bench_reply_text, fixed->bytes);
    text[fixed->bytes] = '\0';
    return true;
}

uint32_t inbox_view_bench_count_kind(const inbox_view_bench *bench, uint16_t kind) {
    (void)bench;
    if (kind == MAIL_IO_BLOB_PART) return inbox_view_bench_parts;
    if (kind == MAIL_IO_BLOB_CLOSE) return inbox_view_bench_closes;
    if (kind == MAIL_CALL_REPLY) return inbox_view_bench_replies_seen;
    return 0U;
}

bool inbox_view_bench_reassemble_blob(const inbox_view_bench *bench, char *buf, size_t cap, uint32_t *len_out) {
    (void)bench;
    if (inbox_view_bench_blob_used == 0U || inbox_view_bench_blob_used >= cap) return false;
    memcpy(buf, inbox_view_bench_blob_buf, inbox_view_bench_blob_used);
    buf[inbox_view_bench_blob_used] = '\0';
    if (len_out != NULL) *len_out = inbox_view_bench_blob_used;
    return true;
}

const inbox_view_roles_book *inbox_view_bench_roles(const inbox_view_bench *bench) {
    return evtest_state(&bench->kit.bench, "mail.inbox_roles", NULL);
}

const inbox_view_access_book *inbox_view_bench_access(const inbox_view_bench *bench) {
    return evtest_state(&bench->kit.bench, "mail.inbox_access", NULL);
}

const inbox_view_audit_book *inbox_view_bench_audit(const inbox_view_bench *bench) {
    return evtest_state(&bench->kit.bench, "mail.inbox_audit", NULL);
}

const mail_messages_book *inbox_view_bench_messages(const inbox_view_bench *bench) {
    return evtest_state(&bench->kit.bench, "mail.messages", NULL);
}

const mail_replies_book *inbox_view_bench_replies(const inbox_view_bench *bench) {
    return evtest_state(&bench->kit.bench, "mail.replies", NULL);
}
