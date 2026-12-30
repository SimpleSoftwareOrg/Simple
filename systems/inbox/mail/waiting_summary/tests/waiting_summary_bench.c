#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/waiting_summary/tests/waiting_summary_bench.h"

enum {
    WAITING_SUMMARY_BENCH_AREA_BYTES = 131072,
    WAITING_SUMMARY_BENCH_JOURNAL_BYTES = 1048576,
    WAITING_SUMMARY_BENCH_STEP_BYTES = 65536,
    WAITING_SUMMARY_BENCH_USEC = 1000000
};

static _Alignas(8) unsigned char waiting_summary_bench_area[WAITING_SUMMARY_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char waiting_summary_bench_journal[WAITING_SUMMARY_BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char waiting_summary_bench_scratch[WAITING_SUMMARY_SCRATCH_BYTES];
static mail_messages_book waiting_summary_bench_snap_messages;
static mail_replies_book waiting_summary_bench_snap_replies;
static waiting_summary_book waiting_summary_bench_snap_summary;
static mail_thread_opened waiting_summary_bench_old_opened;
static mail_message_received waiting_summary_bench_old_received;
static mail_reply_drafted waiting_summary_bench_old_drafted;
static mail_reply_approved waiting_summary_bench_old_approved;
static mail_reply_ready waiting_summary_bench_old_ready;

static const ev_kind_ref waiting_summary_bench_inputs[] = {
    {MAIL_RECEIVE_MESSAGE, &mail_receive_message_entry},
    {MAIL_MARK_SEEN, &mail_mark_seen_entry},
    {MAIL_MARK_ANSWERED, &mail_mark_answered_entry},
    {MAIL_MARK_DROPPED, &mail_mark_dropped_entry},
    {MAIL_CLOCK_TICK, &clock_tick_entry},
    {MAIL_REPLY_DRAFT, &mail_reply_draft_entry},
    {MAIL_REPLY_APPROVE, &mail_reply_approve_entry},
    {MAIL_REPLY_SENT, &mail_reply_sent_entry},
    {MAIL_REPLY_UNKNOWN, &mail_reply_unknown_entry},
    {MAIL_REPLY_RESOLVE_UNKNOWN, &mail_reply_resolve_unknown_entry},
};

static bool waiting_summary_bench_narrow_u8(uint32_t value, uint8_t *out) {
    if (value > UINT8_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static uint8_t waiting_summary_bench_byte(uint32_t value) {
    uint8_t out = 0;
    if (!waiting_summary_bench_narrow_u8(value, &out)) return 0;
    return out;
}

static uint8_t waiting_summary_bench_add_byte(uint8_t base, uint32_t delta) {
    uint32_t raw = base;
    raw += delta;
    return waiting_summary_bench_byte(raw);
}

static void waiting_summary_bench_set_hash(uint8_t out[MAIL_HASH_BYTES], int value) {
    memset(out, value, MAIL_HASH_BYTES);
}

static bool waiting_summary_bench_set_time(waiting_summary_bench *bench, int64_t utc_sec) {
    if (utc_sec < 0 || utc_sec > INT64_MAX / WAITING_SUMMARY_BENCH_USEC) return false;
    bench->time_us = utc_sec * WAITING_SUMMARY_BENCH_USEC;
    return true;
}

static bool waiting_summary_bench_step(waiting_summary_bench *bench, uint16_t kind,
                                       const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = bench->time_us, .stored = false};
    return evtest_kit_step(&bench->kit, &event) == EVTEST_OK;
}

static bool waiting_summary_bench_fold(waiting_summary_bench *bench, uint16_t kind,
                                       const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = bench->time_us, .stored = true};
    return evtest_kit_fold(&bench->kit, &event) == EVTEST_OK;
}

static void waiting_summary_bench_init_instances(waiting_summary_bench *bench, ev_instance wired[3]) {
    wired[0] = (ev_instance){.module = &messages_module, .state = &bench->messages,
                             .state_bytes = sizeof bench->messages};
    wired[1] = (ev_instance){.module = &replies_module, .state = &bench->replies,
                             .state_bytes = sizeof bench->replies};
    wired[2] = (ev_instance){.module = &waiting_summary_module, .state = &bench->summary,
                             .state_bytes = sizeof bench->summary};
}

static evtest_config waiting_summary_bench_make_config(waiting_summary_bench *bench, ev_subsystem *sub) {
    evtest_config config = {.system_name = "inbox", .subsystem = sub, .foreign = &inbox_foreign,
                            .module = "mail.waiting_summary",
                            .area = waiting_summary_bench_area, .area_bytes = sizeof waiting_summary_bench_area,
                            .scratch = waiting_summary_bench_scratch,
                            .scratch_bytes = sizeof waiting_summary_bench_scratch,
                            .system_number = MAIL_SYSTEM_NUMBER};
    (void)bench;
    return config;
}

static evtest_kit_config waiting_summary_bench_make_extra(void) {
    evtest_kit_config extra = {.journal = waiting_summary_bench_journal,
                               .journal_bytes = sizeof waiting_summary_bench_journal,
                               .step_bytes = WAITING_SUMMARY_BENCH_STEP_BYTES,
                               .inputs = waiting_summary_bench_inputs,
                               .input_count = sizeof waiting_summary_bench_inputs /
                                              sizeof waiting_summary_bench_inputs[0]};
    return extra;
}

bool waiting_summary_bench_open(waiting_summary_bench *bench) {
    ev_instance wired[3];
    ev_subsystem sub;
    evtest_config config;
    evtest_kit_config extra;
    memset(bench, 0, sizeof *bench);
    memset(waiting_summary_bench_scratch, 0, sizeof waiting_summary_bench_scratch);
    waiting_summary_bench_init_instances(bench, wired);
    sub = (ev_subsystem){.name = "mail", .catalog = &mail_catalog, .instances = wired, .instance_count = 3};
    config = waiting_summary_bench_make_config(bench, &sub);
    extra = waiting_summary_bench_make_extra();
    if (!waiting_summary_bench_set_time(bench, WAITING_SUMMARY_BENCH_START_UTC)) return false;
    return evtest_kit_open(&bench->kit, &config, &extra, NULL) == EVTEST_OK;
}

bool waiting_summary_bench_start(waiting_summary_bench *bench, int64_t utc_sec) {
    if (!waiting_summary_bench_set_time(bench, utc_sec)) return false;
    return evtest_kit_start(&bench->kit, 1, bench->time_us) == EVTEST_OK;
}

bool waiting_summary_bench_tick(waiting_summary_bench *bench, int64_t utc_sec) {
    clock_tick tick;
    uint32_t at_sec = 0;
    if (utc_sec < 0 || utc_sec > (int64_t)UINT32_MAX) return false;
    if (!waiting_summary_bench_set_time(bench, utc_sec)) return false;
    memcpy(&at_sec, &utc_sec, sizeof at_sec);
    tick = (clock_tick){.at_s = at_sec, .asked_s = at_sec};
    return waiting_summary_bench_step(bench, MAIL_CLOCK_TICK, &tick, sizeof tick);
}

static bool waiting_summary_bench_fill_message(const mail_receive_message *req,
                                               waiting_summary_bench_message *out_message) {
    if (!mail_messages_derive_id(req->channel, req->ext_id_hash, req->thread_key_hash,
                                 out_message->message_id)) return false;
    return mail_messages_derive_thread_id(req->channel, req->thread_key_hash, out_message->thread_id);
}

bool waiting_summary_bench_receive(waiting_summary_bench *bench, int64_t utc_sec, uint8_t tag,
                                   waiting_summary_bench_message *out_message) {
    mail_receive_message req;
    uint8_t base = waiting_summary_bench_byte((tag & 0x3FU) | 1U);
    uint8_t channel = waiting_summary_bench_byte((tag % MAIL_CHANNELS_MAX) + 1U);
    if (base == 0U || channel == 0U) return false;
    memset(&req, 0, sizeof req);
    req.channel = channel;
    req.text_bytes = 64U;
    waiting_summary_bench_set_hash(req.ext_id_hash, base);
    waiting_summary_bench_set_hash(req.thread_key_hash, waiting_summary_bench_add_byte(base, 0x40U));
    waiting_summary_bench_set_hash(req.text_hash, waiting_summary_bench_add_byte(base, 0x20U));
    waiting_summary_bench_set_hash(req.sender_hash, waiting_summary_bench_add_byte(base, 0x60U));
    if (out_message != NULL && !waiting_summary_bench_fill_message(&req, out_message)) return false;
    if (!waiting_summary_bench_set_time(bench, utc_sec)) return false;
    return waiting_summary_bench_step(bench, MAIL_RECEIVE_MESSAGE, &req, sizeof req);
}

bool waiting_summary_bench_mark(waiting_summary_bench *bench, int64_t utc_sec, uint16_t kind,
                                const uint8_t message_id[MAIL_ID_BYTES]) {
    mail_mark_state req = {.person = 7U};
    memcpy(req.message_id, message_id, MAIL_ID_BYTES);
    if (!waiting_summary_bench_set_time(bench, utc_sec)) return false;
    return waiting_summary_bench_step(bench, kind, &req, sizeof req);
}

static uint8_t waiting_summary_bench_tag_byte(uint8_t tag) {
    uint32_t raw = tag;
    raw = (raw & 0x7FU) + 1U;
    return waiting_summary_bench_byte(raw);
}

bool waiting_summary_bench_reply_id(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t tag,
                                    uint8_t out_reply_id[MAIL_ID_BYTES]) {
    uint8_t nonce[MAIL_ID_BYTES];
    uint8_t nonce_value = waiting_summary_bench_tag_byte(tag);
    memset(nonce, nonce_value, MAIL_ID_BYTES);
    return mail_replies_derive_id(thread_id, nonce, out_reply_id);
}

bool waiting_summary_bench_draft_reply(waiting_summary_bench *bench, int64_t utc_sec,
                                       const uint8_t thread_id[MAIL_ID_BYTES], uint8_t tag) {
    mail_reply_draft req;
    uint8_t nonce_value = waiting_summary_bench_tag_byte(tag);
    memset(&req, 0, sizeof req);
    memcpy(req.thread_id, thread_id, MAIL_ID_BYTES);
    memset(req.nonce, nonce_value, MAIL_ID_BYTES);
    waiting_summary_bench_set_hash(req.text_hash, waiting_summary_bench_add_byte(nonce_value, 0x20U));
    req.text_bytes = 24U;
    req.person = 7U;
    req.author_kind = MAIL_AUTHOR_PERSON;
    if (!waiting_summary_bench_set_time(bench, utc_sec)) return false;
    return waiting_summary_bench_step(bench, MAIL_REPLY_DRAFT, &req, sizeof req);
}

bool waiting_summary_bench_approve_reply(waiting_summary_bench *bench, int64_t utc_sec,
                                         const uint8_t reply_id[MAIL_ID_BYTES], uint8_t tag) {
    mail_reply_approve req;
    memset(&req, 0, sizeof req);
    memcpy(req.reply_id, reply_id, MAIL_ID_BYTES);
    waiting_summary_bench_set_hash(req.expected_hash,
                                   waiting_summary_bench_add_byte(waiting_summary_bench_tag_byte(tag), 0x20U));
    req.revision = 1U;
    req.person = 7U;
    if (!waiting_summary_bench_set_time(bench, utc_sec)) return false;
    return waiting_summary_bench_step(bench, MAIL_REPLY_APPROVE, &req, sizeof req);
}

bool waiting_summary_bench_reply_unknown(waiting_summary_bench *bench, int64_t utc_sec,
                                         const uint8_t reply_id[MAIL_ID_BYTES], uint8_t reason) {
    mail_reply_unknown fact;
    if (!waiting_summary_bench_set_time(bench, utc_sec)) return false;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.reply_id, reply_id, MAIL_ID_BYTES);
    fact.unknown_utc = utc_sec;
    fact.reason = reason;
    return waiting_summary_bench_step(bench, MAIL_REPLY_UNKNOWN, &fact, sizeof fact);
}

bool waiting_summary_bench_reply_sent(waiting_summary_bench *bench, int64_t utc_sec,
                                      const uint8_t reply_id[MAIL_ID_BYTES]) {
    mail_reply_sent fact;
    if (!waiting_summary_bench_set_time(bench, utc_sec)) return false;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.reply_id, reply_id, MAIL_ID_BYTES);
    waiting_summary_bench_set_hash(fact.far_id_hash, 0x91);
    fact.sent_utc = utc_sec;
    return waiting_summary_bench_step(bench, MAIL_REPLY_SENT, &fact, sizeof fact);
}

bool waiting_summary_bench_resolve_unknown(waiting_summary_bench *bench, int64_t utc_sec,
                                           const uint8_t reply_id[MAIL_ID_BYTES], uint8_t resolution) {
    mail_reply_resolve_unknown req;
    if (!waiting_summary_bench_set_time(bench, utc_sec)) return false;
    memset(&req, 0, sizeof req);
    memcpy(req.reply_id, reply_id, MAIL_ID_BYTES);
    waiting_summary_bench_set_hash(req.far_id_hash, 0x92);
    req.person = 7U;
    req.resolution = resolution;
    return waiting_summary_bench_step(bench, MAIL_REPLY_RESOLVE_UNKNOWN, &req, sizeof req);
}

static void waiting_summary_bench_fill_old_message(mail_thread_opened *opened, mail_message_received *received,
                                              int64_t utc_sec, uint8_t tag) {
    uint8_t base = waiting_summary_bench_byte((tag & 0x3FU) | 1U);
    memset(opened, 0, sizeof *opened);
    memset(received, 0, sizeof *received);
    memset(opened->thread_id, base, MAIL_ID_BYTES);
    memset(received->message_id, waiting_summary_bench_add_byte(base, 0x10U), MAIL_ID_BYTES);
    memcpy(received->thread_id, opened->thread_id, MAIL_ID_BYTES);
    waiting_summary_bench_set_hash(received->text_hash, waiting_summary_bench_add_byte(base, 0x20U));
    waiting_summary_bench_set_hash(received->sender_hash, waiting_summary_bench_add_byte(base, 0x30U));
    opened->opened_utc = utc_sec;
    opened->channel = 1U;
    received->received_utc = utc_sec;
    received->text_bytes = 16U;
    received->channel = 1U;
}

static void waiting_summary_bench_fill_old_drafted(const mail_message_received *received, uint8_t tag,
                                              mail_reply_drafted *drafted) {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t base = waiting_summary_bench_byte(tag & 0x3FU);
    memset(reply_id, waiting_summary_bench_add_byte(base, 0x71U), MAIL_ID_BYTES);
    memset(drafted, 0, sizeof *drafted);
    memcpy(drafted->reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(drafted->thread_id, received->thread_id, MAIL_ID_BYTES);
    memcpy(drafted->recipient_mark_hash, received->sender_hash, MAIL_HASH_BYTES);
    memcpy(drafted->text_hash, received->text_hash, MAIL_HASH_BYTES);
    drafted->created_utc = received->received_utc;
    drafted->text_bytes = 16U;
    drafted->person = 7U;
    drafted->channel = received->channel;
    drafted->author_kind = MAIL_AUTHOR_PERSON;
}

static void waiting_summary_bench_fill_old_ready(const mail_reply_drafted *drafted,
                                            mail_reply_approved *approved, mail_reply_ready *ready) {
    memset(approved, 0, sizeof *approved);
    memcpy(approved->reply_id, drafted->reply_id, MAIL_ID_BYTES);
    memcpy(approved->approved_hash, drafted->text_hash, MAIL_HASH_BYTES);
    approved->approved_utc = drafted->created_utc;
    approved->revision = 1U;
    approved->person = 7U;
    memset(ready, 0, sizeof *ready);
    memcpy(ready->reply_id, drafted->reply_id, MAIL_ID_BYTES);
    memcpy(ready->thread_id, drafted->thread_id, MAIL_ID_BYTES);
    memcpy(ready->recipient_mark_hash, drafted->recipient_mark_hash, MAIL_HASH_BYTES);
    memcpy(ready->text_hash, drafted->text_hash, MAIL_HASH_BYTES);
    ready->ready_utc = drafted->created_utc;
    ready->revision = 1U;
    ready->text_bytes = drafted->text_bytes;
    ready->approved_by = 7U;
    ready->channel = drafted->channel;
}

bool waiting_summary_bench_fold_old_log(waiting_summary_bench *bench, int64_t utc_sec, uint8_t tag) {
    waiting_summary_bench_fill_old_message(&waiting_summary_bench_old_opened, &waiting_summary_bench_old_received,
                                      utc_sec, tag);
    waiting_summary_bench_fill_old_drafted(&waiting_summary_bench_old_received, tag,
                                      &waiting_summary_bench_old_drafted);
    waiting_summary_bench_fill_old_ready(&waiting_summary_bench_old_drafted, &waiting_summary_bench_old_approved,
                                    &waiting_summary_bench_old_ready);
    if (!waiting_summary_bench_set_time(bench, utc_sec)) return false;
    if (!waiting_summary_bench_fold(bench, MAIL_THREAD_OPENED, &waiting_summary_bench_old_opened,
                                    sizeof waiting_summary_bench_old_opened)) return false;
    if (!waiting_summary_bench_fold(bench, MAIL_MESSAGE_RECEIVED, &waiting_summary_bench_old_received,
                                    sizeof waiting_summary_bench_old_received)) return false;
    if (!waiting_summary_bench_fold(bench, MAIL_REPLY_DRAFTED, &waiting_summary_bench_old_drafted,
                                    sizeof waiting_summary_bench_old_drafted)) return false;
    if (!waiting_summary_bench_fold(bench, MAIL_REPLY_APPROVED, &waiting_summary_bench_old_approved,
                                    sizeof waiting_summary_bench_old_approved)) return false;
    return waiting_summary_bench_fold(bench, MAIL_REPLY_READY, &waiting_summary_bench_old_ready,
                                      sizeof waiting_summary_bench_old_ready);
}

bool waiting_summary_bench_refold_matches(waiting_summary_bench *bench) {
    memcpy(&waiting_summary_bench_snap_messages, &bench->messages, sizeof waiting_summary_bench_snap_messages);
    memcpy(&waiting_summary_bench_snap_replies, &bench->replies, sizeof waiting_summary_bench_snap_replies);
    memcpy(&waiting_summary_bench_snap_summary, &bench->summary, sizeof waiting_summary_bench_snap_summary);
    if (evtest_kit_refold(&bench->kit) != EVTEST_OK) return false;
    if (memcmp(&waiting_summary_bench_snap_messages, &bench->messages,
               sizeof waiting_summary_bench_snap_messages) != 0) return false;
    if (memcmp(&waiting_summary_bench_snap_replies, &bench->replies,
               sizeof waiting_summary_bench_snap_replies) != 0) return false;
    return memcmp(&waiting_summary_bench_snap_summary, &bench->summary,
                  sizeof waiting_summary_bench_snap_summary) == 0;
}

uint32_t waiting_summary_bench_output_count(const waiting_summary_bench *bench, uint16_t kind) {
    uint32_t total = evtest_output_count(&bench->kit.bench);
    uint32_t found = 0U;
    for (uint32_t index = 0U; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench->kit.bench, index, &head, &payload) && head.kind == kind) found += 1U;
    }
    return found;
}

static bool waiting_summary_bench_last_payload(const waiting_summary_bench *bench, uint16_t kind,
                                               const unsigned char **out_payload, uint32_t *out_len) {
    uint32_t total = evtest_output_count(&bench->kit.bench);
    bool found = false;
    for (uint32_t index = 0U; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) continue;
        if (head.kind != kind) continue;
        *out_payload = payload;
        *out_len = head.len;
        found = true;
    }
    return found;
}

bool waiting_summary_bench_output_summary(const waiting_summary_bench *bench, mail_waiting_summary *out_summary) {
    const unsigned char *payload = NULL;
    uint32_t len = 0U;
    if (out_summary == NULL) return false;
    if (!waiting_summary_bench_last_payload(bench, MAIL_WAITING_SUMMARY, &payload, &len)) return false;
    if (len != sizeof *out_summary || payload == NULL) return false;
    memcpy(out_summary, payload, sizeof *out_summary);
    return true;
}

bool waiting_summary_bench_output_bytes(const waiting_summary_bench *bench,
                                        unsigned char out_bytes[MAIL_WAITING_SUMMARY_BYTES]) {
    const unsigned char *payload = NULL;
    uint32_t len = 0U;
    if (out_bytes == NULL) return false;
    if (!waiting_summary_bench_last_payload(bench, MAIL_WAITING_SUMMARY, &payload, &len)) return false;
    if (len != MAIL_WAITING_SUMMARY_BYTES || payload == NULL) return false;
    memcpy(out_bytes, payload, MAIL_WAITING_SUMMARY_BYTES);
    return true;
}

bool waiting_summary_bench_posted_summary(const waiting_summary_bench *bench,
                                          mail_waiting_for_posting *out_posting) {
    const unsigned char *payload = NULL;
    uint32_t len = 0U;
    if (out_posting == NULL) return false;
    if (!waiting_summary_bench_last_payload(bench, MAIL_WAITING_FOR_POSTING, &payload, &len)) return false;
    if (len != sizeof *out_posting || payload == NULL) return false;
    memcpy(out_posting, payload, sizeof *out_posting);
    return true;
}

bool waiting_summary_bench_posted_raw(const waiting_summary_bench *bench,
                                                 unsigned char out_bytes[MAIL_WAITING_FOR_POSTING_BYTES]) {
    const unsigned char *payload = NULL;
    uint32_t len = 0U;
    if (out_bytes == NULL) return false;
    if (!waiting_summary_bench_last_payload(bench, MAIL_WAITING_FOR_POSTING, &payload, &len)) return false;
    if (len != MAIL_WAITING_FOR_POSTING_BYTES || payload == NULL) return false;
    memcpy(out_bytes, payload, MAIL_WAITING_FOR_POSTING_BYTES);
    return true;
}

const waiting_summary_book *waiting_summary_bench_book(const waiting_summary_bench *bench) {
    return evtest_state(&bench->kit.bench, "mail.waiting_summary", NULL);
}
