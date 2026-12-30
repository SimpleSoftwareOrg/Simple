#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

enum {
    REPLIES_AREA_BYTES = 131072,
    REPLIES_STEP_BYTES = 32768,
    REPLIES_JOURNAL_BYTES = 4194304,
    REPLIES_USEC_PER_SEC = 1000000
};

static _Alignas(8) unsigned char replies_area[REPLIES_AREA_BYTES];
static _Alignas(8) unsigned char replies_journal[REPLIES_JOURNAL_BYTES];
static replies_state replies_store;
static evtest_kit replies_kit;
static simclock_t replies_clock;
static bool replies_clock_runs;

static const ev_instance replies_instances[] = {
    {.module = &replies_module, .state = &replies_store, .state_bytes = sizeof replies_store},
};

static const ev_subsystem replies_subsystem = {
    .name = "mail", .catalog = &mail_catalog, .instances = replies_instances, .instance_count = 1};

static const ev_kind_ref replies_inputs[] = {
    {MAIL_REPLY_DRAFT, &mail_reply_draft_entry},
    {MAIL_REPLY_EDIT, &mail_reply_edit_entry},
    {MAIL_REPLY_REWRITE, &mail_reply_rewrite_entry},
    {MAIL_REPLY_APPROVE, &mail_reply_approve_entry},
    {MAIL_REPLY_WITHDRAW, &mail_reply_withdraw_entry},
    {MAIL_REPLY_RESOLVE_UNKNOWN, &mail_reply_resolve_unknown_entry},
    {MAIL_SET_ANSWER_WINDOW, &mail_set_answer_window_entry},
    {MAIL_REPLY_SENT, &mail_reply_sent_entry},
    {MAIL_CLOCK_TICK, &clock_tick_entry},
};

bool replies_bench_open(void) {
    evtest_config config = {.system_name = "inbox", .subsystem = &replies_subsystem, .module = "mail.replies",
                            .area = replies_area, .area_bytes = sizeof replies_area,
                            .system_number = MAIL_SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = replies_journal, .journal_bytes = sizeof replies_journal,
                               .step_bytes = REPLIES_STEP_BYTES, .inputs = replies_inputs,
                               .input_count = sizeof replies_inputs / sizeof replies_inputs[0]};
    memset(&replies_store, 0, sizeof replies_store);
    replies_bench_reset_clock(REPLIES_BENCH_BASE_UTC);
    return evtest_kit_open(&replies_kit, &config, &extra, NULL) == EVTEST_OK;
}

void replies_bench_reset_clock(int64_t utc_sec) {
    simclock_init(&replies_clock, 1);
    simclock_wall_set(&replies_clock, utc_sec, 0);
    replies_clock_runs = true;
}

void replies_bench_advance_seconds(uint64_t seconds) {
    simclock_advance(&replies_clock, seconds * 1000U);
}

int64_t replies_bench_now_sec(void) {
    ports_wall_time_t now = {0};
    if (!replies_clock_runs) replies_bench_reset_clock(REPLIES_BENCH_BASE_UTC);
    testfit_sure(simclock_wall_now(&replies_clock, &now) == PORTS_WALL_OK);
    return now.sec;
}

evtest_kit *replies_bench_kit(void) {
    return &replies_kit;
}

const mail_replies_book *replies_bench_book(void) {
    return &replies_store.book;
}

bool replies_bench_refold(void) {
    return evtest_kit_refold(&replies_kit) == EVTEST_OK;
}

bool replies_bench_fold_stored(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload,
                          .time_us = replies_bench_now_sec() * REPLIES_USEC_PER_SEC, .stored = true};
    return evtest_kit_fold(&replies_kit, &event) == EVTEST_OK;
}

void replies_bench_hash(uint8_t out[MAIL_HASH_BYTES], uint8_t tag, uint32_t number) {
    memset(out, 0, MAIL_HASH_BYTES);
    out[0] = tag;
    memcpy(out + 12, &number, sizeof number);
    memcpy(out + 28, &number, sizeof number);
}

void replies_bench_id(uint8_t out[MAIL_ID_BYTES], uint8_t tag, uint32_t number) {
    memset(out, 0, MAIL_ID_BYTES);
    out[0] = tag;
    memcpy(out + 12, &number, sizeof number);
}

bool replies_bench_seed_inbound(uint8_t channel, uint32_t thread_num, uint32_t msg_num, uint32_t mark_num) {
    uint8_t mark[MAIL_HASH_BYTES];
    replies_bench_hash(mark, 0x5E, mark_num);
    return replies_bench_seed_inbound_at(channel, thread_num, msg_num, mark);
}

bool replies_bench_seed_inbound_at(uint8_t channel, uint32_t thread_num, uint32_t msg_num,
                                   const uint8_t mark_hash[MAIL_HASH_BYTES]) {
    mail_thread_opened opened;
    mail_message_received received;
    int64_t now_utc = replies_bench_now_sec();
    memset(&opened, 0, sizeof opened);
    replies_bench_id(opened.thread_id, 0x7A, thread_num);
    opened.opened_utc = now_utc;
    opened.channel = channel;
    if (!replies_bench_fold_stored(MAIL_THREAD_OPENED, &opened, sizeof opened)) return false;
    memset(&received, 0, sizeof received);
    replies_bench_id(received.message_id, 0x3C, msg_num);
    memcpy(received.thread_id, opened.thread_id, MAIL_ID_BYTES);
    replies_bench_hash(received.text_hash, 0xB0, msg_num);
    memcpy(received.sender_hash, mark_hash, MAIL_HASH_BYTES);
    received.received_utc = now_utc;
    received.text_bytes = 64;
    received.channel = channel;
    return replies_bench_fold_stored(MAIL_MESSAGE_RECEIVED, &received, sizeof received);
}

static bool replies_bench_derive_ids(const mail_receive_message *recv,
                                     uint8_t msg_id[MAIL_ID_BYTES],
                                     uint8_t thread_id[MAIL_ID_BYTES]) {
    uint8_t msg_pre[1 + MAIL_HASH_BYTES + MAIL_HASH_BYTES];
    uint8_t thr_pre[1 + MAIL_HASH_BYTES];
    uint8_t digest[MAIL_HASH_BYTES];
    msg_pre[0] = recv->channel;
    memcpy(msg_pre + 1, recv->ext_id_hash, MAIL_HASH_BYTES);
    memcpy(msg_pre + 1 + MAIL_HASH_BYTES, recv->thread_key_hash, MAIL_HASH_BYTES);
    if (!sha256_of(msg_pre, sizeof msg_pre, digest)) return false;
    memcpy(msg_id, digest, MAIL_ID_BYTES);
    thr_pre[0] = recv->channel;
    memcpy(thr_pre + 1, recv->thread_key_hash, MAIL_HASH_BYTES);
    if (!sha256_of(thr_pre, sizeof thr_pre, digest)) return false;
    memcpy(thread_id, digest, MAIL_ID_BYTES);
    return true;
}

static void replies_bench_fill_recv(mail_receive_message *recv, uint8_t channel,
                                    uint32_t ext_num, uint32_t thread_num) {
    memset(recv, 0, sizeof *recv);
    recv->channel = channel;
    recv->text_bytes = 64;
    replies_bench_hash(recv->ext_id_hash, 0xE2, ext_num);
    replies_bench_hash(recv->thread_key_hash, 0x7B, thread_num);
    replies_bench_hash(recv->text_hash, 0xB1, ext_num);
    replies_bench_hash(recv->sender_hash, 0x5F, thread_num);
}

static void replies_bench_fill_fact(mail_message_received *fact, const mail_receive_message *recv,
                                    int64_t now_utc) {
    memcpy(fact->text_hash, recv->text_hash, MAIL_HASH_BYTES);
    memcpy(fact->sender_hash, recv->sender_hash, MAIL_HASH_BYTES);
    fact->received_utc = now_utc;
    fact->text_bytes = 64;
    fact->channel = recv->channel;
}

bool replies_bench_seed_receive(uint8_t channel, uint32_t ext_num, uint32_t thread_num,
                                uint8_t out_thread_id[MAIL_ID_BYTES]) {
    mail_receive_message recv;
    mail_thread_opened opened = {.opened_utc = replies_bench_now_sec(), .channel = channel};
    mail_message_received fact;
    replies_bench_fill_recv(&recv, channel, ext_num, thread_num);
    memset(&fact, 0, sizeof fact);
    if (!replies_bench_derive_ids(&recv, fact.message_id, fact.thread_id)) return false;
    if (!replies_bench_fold_stored(MAIL_RECEIVE_MESSAGE, &recv, sizeof recv)) return false;
    memcpy(opened.thread_id, fact.thread_id, MAIL_ID_BYTES);
    if (!replies_bench_fold_stored(MAIL_THREAD_OPENED, &opened, sizeof opened)) return false;
    replies_bench_fill_fact(&fact, &recv, opened.opened_utc);
    if (out_thread_id != NULL) memcpy(out_thread_id, fact.thread_id, MAIL_ID_BYTES);
    return replies_bench_fold_stored(MAIL_MESSAGE_RECEIVED, &fact, sizeof fact);
}

bool replies_bench_fold_window(uint8_t channel, uint32_t ext_num, int64_t closes_utc) {
    mail_receive_window win;
    memset(&win, 0, sizeof win);
    replies_bench_hash(win.ext_id_hash, 0xE2, ext_num);
    win.window_closes_utc = closes_utc;
    win.channel = channel;
    return replies_bench_fold_stored(MAIL_RECEIVE_WINDOW, &win, sizeof win);
}

static bool replies_bench_step(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload,
                          .time_us = replies_bench_now_sec() * REPLIES_USEC_PER_SEC, .stored = false};
    return evtest_kit_step(&replies_kit, &event) == EVTEST_OK;
}

bool replies_bench_draft(const mail_reply_draft *req) {
    return replies_bench_step(MAIL_REPLY_DRAFT, req, sizeof *req);
}

bool replies_bench_edit(const mail_reply_edit *req) {
    return replies_bench_step(MAIL_REPLY_EDIT, req, sizeof *req);
}

bool replies_bench_rewrite(const mail_reply_rewrite *req) {
    return replies_bench_step(MAIL_REPLY_REWRITE, req, sizeof *req);
}

bool replies_bench_approve(const mail_reply_approve *req) {
    return replies_bench_step(MAIL_REPLY_APPROVE, req, sizeof *req);
}

bool replies_bench_withdraw(const uint8_t reply_id[MAIL_ID_BYTES], uint32_t person) {
    mail_reply_withdraw req = {.person = person};
    memcpy(req.reply_id, reply_id, MAIL_ID_BYTES);
    return replies_bench_step(MAIL_REPLY_WITHDRAW, &req, sizeof req);
}

bool replies_bench_resolve(const mail_reply_resolve_unknown *req) {
    return replies_bench_step(MAIL_REPLY_RESOLVE_UNKNOWN, req, sizeof *req);
}

bool replies_bench_set_window(uint8_t channel, uint32_t window_s) {
    mail_answer_window_set req = {.window_s = window_s, .channel = channel};
    return replies_bench_step(MAIL_SET_ANSWER_WINDOW, &req, sizeof req);
}

bool replies_bench_send_outcome_sent(const uint8_t reply_id[MAIL_ID_BYTES], uint32_t far_num) {
    mail_reply_sent fact;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.reply_id, reply_id, MAIL_ID_BYTES);
    replies_bench_hash(fact.far_id_hash, 0xF0, far_num);
    fact.sent_utc = replies_bench_now_sec();
    return replies_bench_step(MAIL_REPLY_SENT, &fact, sizeof fact);
}

bool replies_bench_send_outcome_failed(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t reason) {
    mail_reply_failed fact;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.reply_id, reply_id, MAIL_ID_BYTES);
    fact.failed_utc = replies_bench_now_sec();
    fact.reason = reason;
    return replies_bench_fold_stored(MAIL_REPLY_FAILED, &fact, sizeof fact);
}

bool replies_bench_send_outcome_unknown(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t reason) {
    mail_reply_unknown fact;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.reply_id, reply_id, MAIL_ID_BYTES);
    fact.unknown_utc = replies_bench_now_sec();
    fact.reason = reason;
    return replies_bench_fold_stored(MAIL_REPLY_UNKNOWN, &fact, sizeof fact);
}

bool replies_bench_tick(void) {
    int64_t now_utc = replies_bench_now_sec();
    uint32_t at_sec = 0;
    clock_tick tick;
    if (now_utc > 0 && now_utc <= UINT32_MAX) memcpy(&at_sec, &now_utc, sizeof at_sec);
    tick = (clock_tick){.at_s = at_sec, .asked_s = at_sec};
    return replies_bench_step(MAIL_CLOCK_TICK, &tick, sizeof tick);
}

bool replies_bench_fold_retention(uint8_t channel, uint16_t open_days, uint16_t closed_days) {
    mail_retention_set fact = {.open_days = open_days, .closed_days = closed_days, .channel = channel};
    return replies_bench_fold_stored(MAIL_RETENTION_SET, &fact, sizeof fact);
}

bool replies_bench_fold_thread_erased(const uint8_t thread_id[MAIL_ID_BYTES], uint32_t person) {
    mail_thread_erased fact = {.erased_utc = replies_bench_now_sec(), .person = person};
    memcpy(fact.thread_id, thread_id, MAIL_ID_BYTES);
    return replies_bench_fold_stored(MAIL_THREAD_ERASED, &fact, sizeof fact);
}

bool replies_bench_fold_message_dropped(uint8_t channel, const uint8_t message_id[MAIL_ID_BYTES], uint32_t person) {
    mail_state_changed fact = {.changed_utc = replies_bench_now_sec(), .person = person, .channel = channel};
    memcpy(fact.message_id, message_id, MAIL_ID_BYTES);
    return replies_bench_fold_stored(MAIL_MESSAGE_DROPPED, &fact, sizeof fact);
}

bool replies_bench_fold_message_removed(uint8_t channel, const uint8_t message_id[MAIL_ID_BYTES],
                                        const uint8_t blob_hash[MAIL_HASH_BYTES], uint8_t reason) {
    mail_message_removed fact;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.message_id, message_id, MAIL_ID_BYTES);
    if (blob_hash != NULL) memcpy(fact.blob_hash, blob_hash, MAIL_HASH_BYTES);
    fact.removed_utc = replies_bench_now_sec();
    fact.channel = channel;
    fact.reason = reason;
    return replies_bench_fold_stored(MAIL_MESSAGE_REMOVED, &fact, sizeof fact);
}

bool replies_bench_journal_lacks(const char *needle) {
    size_t need = strlen(needle);
    if (need == 0 || need > replies_kit.journal_used) return true;
    for (uint32_t off = 0; (size_t)off + need <= replies_kit.journal_used; off++) {
        if (memcmp(replies_journal + off, needle, need) == 0) return false;
    }
    return true;
}

uint32_t replies_bench_outputs(void) {
    return evtest_output_count(&replies_kit.bench);
}

uint16_t replies_bench_output_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&replies_kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

const unsigned char *replies_bench_output_payload(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&replies_kit.bench, index, &head, &payload)) return NULL;
    return payload;
}

uint8_t replies_bench_last_reject(int64_t *out_detail_utc) {
    uint32_t count = replies_bench_outputs();
    for (uint32_t index = 0; index < count; index++) {
        if (replies_bench_output_kind(index) != MAIL_REPLY_REJECTED) continue;
        mail_reply_rejected fact;
        const unsigned char *payload = replies_bench_output_payload(index);
        if (payload == NULL) return 0;
        memcpy(&fact, payload, sizeof fact);
        if (out_detail_utc != NULL) *out_detail_utc = fact.detail_utc;
        return fact.reason;
    }
    return 0;
}

uint32_t replies_bench_count_output(uint16_t kind) {
    uint32_t count = replies_bench_outputs();
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (replies_bench_output_kind(index) == kind) found += 1U;
    }
    return found;
}
