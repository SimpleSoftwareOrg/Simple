#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/mail_actor/tests/mail_actor_bench.h"

enum { MAIL_ACTOR_AREA_BYTES = 1048576, MAIL_ACTOR_STEP_BYTES = 524288, MAIL_ACTOR_JOURNAL_BYTES = 2097152 };

static _Alignas(8) unsigned char mail_actor_area_room[MAIL_ACTOR_AREA_BYTES];
static _Alignas(8) unsigned char mail_actor_journal_room[MAIL_ACTOR_JOURNAL_BYTES];
static _Alignas(8) unsigned char mail_actor_scratch_room[INBOX_VIEW_SCRATCH_BYTES];

static const ev_kind_ref mail_actor_bench_inputs[] = {
    {MAIL_RECEIVE_MESSAGE, &mail_receive_message_entry},
    {MAIL_RECEIVE_WINDOW, &mail_receive_window_entry},
    {MAIL_MARK_DROPPED, &mail_mark_dropped_entry},
    {MAIL_REPLY_DRAFT, &mail_reply_draft_entry},
    {MAIL_REPLY_EDIT, &mail_reply_edit_entry},
    {MAIL_REPLY_APPROVE, &mail_reply_approve_entry},
    {MAIL_REPLY_APPROVED, &mail_reply_approved_entry},
    {MAIL_REPLY_READY, &mail_reply_ready_entry},
    {MAIL_REPLY_WITHDRAW, &mail_reply_withdraw_entry},
    {MAIL_THREAD_ERASED, &mail_thread_erased_entry},
    {MAIL_MESSAGE_REMOVED, &mail_message_removed_entry},
    {MAIL_RECIPIENT_BLOB, &mail_recipient_blob_entry},
    {MAIL_RECIPIENT_BLOB_LONG, &mail_recipient_blob_long_entry},
    {MAIL_SEND_ENDED, &mail_send_ended_entry},
    {MAIL_REPLY_SENT, &mail_reply_sent_entry},
    {MAIL_REPLY_FAILED, &mail_reply_failed_entry},
    {MAIL_REPLY_FAILED_TOO_LONG, &mail_reply_failed_too_long_entry},
    {MAIL_REPLY_UNKNOWN, &mail_reply_unknown_entry},
    {MAIL_REPLY_RESOLVED, &mail_reply_resolved_entry},
    {MAIL_REPLY_WITHDRAWN, &mail_reply_withdrawn_entry},
    {MAIL_REPLY_EDITED, &mail_reply_edited_entry},
    {MAIL_REPLY_REWRITTEN, &mail_reply_rewritten_entry},
    {MAIL_SEND_WANTED, &mail_send_wanted_entry},
    {MAIL_SEND_WANTED_LONG, &mail_send_wanted_long_entry},
    {MAIL_SEND_WANTED_PAGE, &mail_send_wanted_page_entry},
    {MAIL_REPLY_FAILED_WINDOW_CLOSED, &mail_reply_failed_window_closed_entry},
};

static const unsigned char *mail_actor_bench_blob_fn(void *context, const unsigned char *hash, uint32_t *bytes) {
    mail_actor_bench *bench = context;
    uint32_t bound = bench->blob_count <= MAIL_ACTOR_BENCH_BLOBS_MAX
                         ? bench->blob_count : (uint32_t)MAIL_ACTOR_BENCH_BLOBS_MAX;
    for (uint32_t index = 0; index < bound; index++) {
        if (bench->blobs[index].used == 0U) continue;
        if (memcmp(bench->blobs[index].hash, hash, MAIL_HASH_BYTES) != 0) continue;
        if (bytes != NULL) *bytes = bench->blobs[index].len;
        return bench->blobs[index].bytes;
    }
    return NULL;
}

static void mail_actor_bench_fill_insts(mail_actor_bench *bench, ev_instance insts[4]) {
    insts[0] = (ev_instance){.module = &messages_module, .state = &bench->messages,
                             .state_bytes = sizeof bench->messages};
    insts[1] = (ev_instance){.module = &replies_module, .state = &bench->replies,
                             .state_bytes = sizeof bench->replies};
    insts[2] = (ev_instance){.module = &inbox_view_module, .state = &bench->view,
                             .state_bytes = sizeof bench->view};
    insts[3] = (ev_instance){.module = &mail_actor_module, .state = &bench->actor,
                             .state_bytes = sizeof bench->actor};
}

bool mail_actor_bench_open(mail_actor_bench *bench) {
    ev_instance insts[4];
    ev_subsystem sub;
    evtest_config cfg;
    evtest_kit_config extra;
    memset(bench, 0, sizeof *bench);
    bench->time_us = 1769940000LL * 1000000LL;
    mail_actor_bench_fill_insts(bench, insts);
    sub = (ev_subsystem){.name = "mail", .catalog = &mail_catalog, .instances = insts, .instance_count = 4};
    cfg = (evtest_config){.system_name = "inbox", .subsystem = &sub, .foreign = &inbox_foreign,
                          .module = "mail.actor",
                          .area = mail_actor_area_room, .area_bytes = sizeof mail_actor_area_room,
                          .scratch = mail_actor_scratch_room, .scratch_bytes = sizeof mail_actor_scratch_room,
                          .system_number = MAIL_SYSTEM_NUMBER};
    extra = (evtest_kit_config){.journal = mail_actor_journal_room, .journal_bytes = sizeof mail_actor_journal_room,
                                .step_bytes = MAIL_ACTOR_STEP_BYTES, .inputs = mail_actor_bench_inputs,
                                .input_count = sizeof mail_actor_bench_inputs / sizeof mail_actor_bench_inputs[0],
                                .blobs = mail_actor_bench_blob_fn, .blob_context = bench};
    return evtest_kit_open(&bench->kit, &cfg, &extra, NULL) == EVTEST_OK;
}

bool mail_actor_bench_step(mail_actor_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event wrapped = {.kind = kind, .len = len, .payload = payload,
                            .time_us = bench->time_us, .stored = true};
    return evtest_kit_step(&bench->kit, &wrapped) == EVTEST_OK;
}

bool mail_actor_bench_started(mail_actor_bench *bench, uint64_t starts) {
    return evtest_kit_start(&bench->kit, starts, bench->time_us) == EVTEST_OK;
}

bool mail_actor_bench_put_blob(mail_actor_bench *bench, const char *text, uint8_t out_hash[MAIL_HASH_BYTES],
                               uint32_t *out_bytes) {
    size_t len = strlen(text);
    uint32_t len_u32 = 0U;
    mail_actor_bench_blob *slot;
    if (len == 0U || len > MAIL_ACTOR_BENCH_BLOB_LEN || bench->blob_count >= MAIL_ACTOR_BENCH_BLOBS_MAX) return false;
    if (!sha256_of(text, len, out_hash)) return false;
    memcpy(&len_u32, &len, sizeof len_u32);
    slot = &bench->blobs[bench->blob_count];
    memset(slot, 0, sizeof *slot);
    memcpy(slot->hash, out_hash, MAIL_HASH_BYTES);
    memcpy(slot->bytes, text, len_u32);
    slot->len = len_u32;
    slot->used = 1U;
    bench->blob_count += 1U;
    if (out_bytes != NULL) *out_bytes = len_u32;
    return true;
}

void mail_actor_bench_drop_blobs(mail_actor_bench *bench) {
    memset(bench->blobs, 0, sizeof bench->blobs);
    bench->blob_count = 0U;
}

bool mail_actor_bench_seed_thread(mail_actor_bench *bench, uint8_t channel, uint8_t tag,
                                  uint8_t out_thread_id[MAIL_ID_BYTES]) {
    mail_receive_message msg;
    memset(&msg, 0, sizeof msg);
    memset(msg.ext_id_hash, tag, MAIL_HASH_BYTES);
    memset(msg.thread_key_hash, (int)(0x40U + tag), MAIL_HASH_BYTES);
    memset(msg.text_hash, (int)(0x70U + tag), MAIL_HASH_BYTES);
    memset(msg.sender_hash, (int)(0x90U + tag), MAIL_HASH_BYTES);
    msg.text_bytes = 24U;
    msg.channel = channel;
    if (!mail_messages_derive_thread_id(channel, msg.thread_key_hash, out_thread_id)) return false;
    return mail_actor_bench_step(bench, MAIL_RECEIVE_MESSAGE, &msg, sizeof msg);
}

bool mail_actor_bench_add_recipient(mail_actor_bench *bench, uint8_t channel, uint8_t tag,
                                    const char *chat_text) {
    mail_recipient_blob rec;
    uint16_t kind = (channel == 2U || channel == 3U || channel == 4U || channel == 5U || channel == 6U)
                        ? MAIL_RECIPIENT_BLOB_LONG : MAIL_RECIPIENT_BLOB;
    memset(&rec, 0, sizeof rec);
    memset(rec.thread_key_hash, (int)(0x40U + tag), MAIL_HASH_BYTES);
    memset(rec.recipient_mark_hash, (int)(0x90U + tag), MAIL_HASH_BYTES);
    rec.channel = channel;
    if (!mail_actor_bench_put_blob(bench, chat_text, rec.blob_hash, &rec.blob_bytes)) return false;
    return mail_actor_bench_step(bench, kind, &rec, sizeof rec);
}

static bool mail_actor_bench_approve_one(mail_actor_bench *bench, const uint8_t reply_id[MAIL_ID_BYTES],
                                         const uint8_t text_hash[MAIL_HASH_BYTES]) {
    mail_reply_approve approve;
    memset(&approve, 0, sizeof approve);
    memcpy(approve.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(approve.expected_hash, text_hash, MAIL_HASH_BYTES);
    approve.revision = 1U;
    approve.person = 7U;
    return mail_actor_bench_step(bench, MAIL_REPLY_APPROVE, &approve, sizeof approve);
}

bool mail_actor_bench_draft_only(mail_actor_bench *bench, const mail_actor_bench_draft *spec,
                                 uint8_t out_reply_id[MAIL_ID_BYTES],
                                 uint8_t out_text_hash[MAIL_HASH_BYTES]) {
    mail_reply_draft draft;
    memset(&draft, 0, sizeof draft);
    memcpy(draft.thread_id, spec->thread_id, MAIL_ID_BYTES);
    memset(draft.text_hash, (int)(0xB0U + spec->tag), MAIL_HASH_BYTES);
    memset(draft.nonce, spec->tag, MAIL_ID_BYTES);
    draft.text_bytes = spec->text_bytes;
    draft.author_kind = spec->author_kind;
    draft.person = spec->author_kind == MAIL_AUTHOR_PERSON ? 7U : 0U;
    if (!mail_replies_derive_id(spec->thread_id, draft.nonce, out_reply_id)) return false;
    memcpy(out_text_hash, draft.text_hash, MAIL_HASH_BYTES);
    return mail_actor_bench_step(bench, MAIL_REPLY_DRAFT, &draft, sizeof draft);
}

bool mail_actor_bench_draft_and_approve(mail_actor_bench *bench, const mail_actor_bench_draft *spec,
                                        uint8_t out_reply_id[MAIL_ID_BYTES]) {
    uint8_t text_hash[MAIL_HASH_BYTES];
    if (!mail_actor_bench_draft_only(bench, spec, out_reply_id, text_hash)) return false;
    return mail_actor_bench_approve_one(bench, out_reply_id, text_hash);
}

bool mail_actor_bench_find_kind(mail_actor_bench *bench, uint16_t kind, void *out_payload, uint32_t len) {
    uint32_t total = evtest_output_count(&bench->kit.bench);
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) continue;
        if (head.kind == kind && head.len == len) {
            memcpy(out_payload, payload, len);
            return true;
        }
    }
    return false;
}

uint32_t mail_actor_bench_count_kind(mail_actor_bench *bench, uint16_t kind) {
    uint32_t total = evtest_output_count(&bench->kit.bench);
    uint32_t found = 0U;
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench->kit.bench, index, &head, &payload) && head.kind == kind) found += 1U;
    }
    return found;
}

bool mail_actor_bench_refold(mail_actor_bench *bench) {
    return evtest_kit_refold(&bench->kit) == EVTEST_OK;
}
