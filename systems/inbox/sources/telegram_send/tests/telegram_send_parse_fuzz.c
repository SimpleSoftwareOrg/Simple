#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_audit_support.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

typedef struct telegram_send_audit_fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t cursor;
} telegram_send_audit_fuzz_reader;

typedef void (*telegram_send_audit_fuzz_case)(telegram_send_audit_fuzz_reader *reader);

static const uint16_t telegram_send_audit_fuzz_statuses[16] = {
    200U, 0U, 204U, 302U, 400U, 401U, 403U, 404U, 406U, 413U, 415U, 422U, 429U, 500U, 502U, 599U};
static const uint32_t telegram_send_audit_fuzz_retries[6] = {0U, 1U, 15U, 3600U, 3601U, 65535U};
static const uint32_t telegram_send_audit_fuzz_done_retries[5] = {0U, 1U, 10U, 3600U, 3601U};
static const uint32_t telegram_send_audit_fuzz_headers[4] = {0U, 1U, 3600U, 3601U};
static const uint32_t telegram_send_audit_fuzz_deltas[5] = {0U, 1U, 10U, 3600U, 3601U};
static const char *const telegram_send_audit_fuzz_bodies[4] = {
    "{\"ok\":false,\"error_code\":429}",
    "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":1}}",
    "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":3600}}",
    "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":3601}}",
};
static telegram_send_book telegram_send_audit_fuzz_saved;

static void telegram_send_audit_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t telegram_send_audit_fuzz_byte(telegram_send_audit_fuzz_reader *reader) {
    uint8_t value = reader->cursor < reader->size ? reader->data[reader->cursor]
                                                  : (uint8_t)(reader->cursor * 37U);
    reader->cursor += 1U;
    return value;
}

static void telegram_send_audit_fuzz_refold(void) {
    memcpy(&telegram_send_audit_fuzz_saved, telegram_send_bench_book(),
           sizeof telegram_send_audit_fuzz_saved);
    telegram_send_audit_fuzz_require(telegram_send_bench_refold());
    telegram_send_audit_fuzz_require(memcmp(&telegram_send_audit_fuzz_saved, telegram_send_bench_book(),
                                            sizeof telegram_send_audit_fuzz_saved) == 0);
}

static uint32_t telegram_send_audit_fuzz_size(uint8_t selector) {
    static const uint32_t table[8] = {0U, 1U, 8U, 20U, 21U, 42U, 8192U, 8193U};
    return table[selector % 8U];
}

static void telegram_send_audit_fuzz_make_wanted(telegram_send_audit_fuzz_reader *reader,
                                                 sources_send_wanted *out_wanted) {
    uint8_t flags = telegram_send_audit_fuzz_byte(reader);
    uint8_t tag = telegram_send_audit_fuzz_byte(reader);
    uint8_t sizes = telegram_send_audit_fuzz_byte(reader);
    telegram_send_bench_make_wanted(tag, (uint64_t)telegram_send_audit_fuzz_byte(reader) + 1U, 42U, out_wanted);
    out_wanted->text_bytes = telegram_send_audit_fuzz_size(sizes);
    out_wanted->recipient_blob_bytes = telegram_send_audit_fuzz_size((uint8_t)(sizes >> 3U));
    if ((flags & 0x01U) != 0U) out_wanted->send_seq = 0U;
    if ((flags & 0x02U) != 0U) out_wanted->channel = 2U;
    if ((flags & 0x04U) != 0U) memset(out_wanted->reply_id, 0, sizeof out_wanted->reply_id);
    if ((flags & 0x08U) != 0U) memset(out_wanted->recipient_blob_hash, 0, sizeof out_wanted->recipient_blob_hash);
    if ((flags & 0x10U) != 0U) memset(out_wanted->text_hash, 0, sizeof out_wanted->text_hash);
}

static const telegram_send_item *telegram_send_audit_fuzz_start_item(bool send_go) {
    sources_send_wanted wanted;
    const telegram_send_item *item;
    telegram_send_audit_fuzz_require(telegram_send_bench_open());
    telegram_send_bench_make_wanted(0x22U, 1U, 16U, &wanted);
    telegram_send_audit_fuzz_require(telegram_send_bench_send_wanted(&wanted));
    item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    telegram_send_audit_fuzz_require(item != NULL);
    if (item == NULL) return NULL;
    if (send_go) {
        telegram_send_audit_fuzz_require(telegram_send_bench_go_for(item));
        item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
        telegram_send_audit_fuzz_require(item != NULL);
    }
    return item;
}

static const telegram_send_item *telegram_send_audit_fuzz_start_ticked_item(bool send_go) {
    sources_send_wanted wanted;
    const telegram_send_item *item;
    telegram_send_audit_fuzz_require(telegram_send_bench_open());
    telegram_send_audit_fuzz_require(telegram_send_bench_tick(TELEGRAM_SEND_BENCH_BASE_S));
    telegram_send_bench_make_wanted(0x22U, 1U, 16U, &wanted);
    telegram_send_audit_fuzz_require(telegram_send_bench_send_wanted(&wanted));
    item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    telegram_send_audit_fuzz_require(item != NULL);
    if (item == NULL || !send_go) return item;
    telegram_send_audit_fuzz_require(telegram_send_bench_go_for(item));
    item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    telegram_send_audit_fuzz_require(item != NULL);
    return item;
}

static void telegram_send_audit_fuzz_fill_answer_spec(telegram_send_audit_fuzz_reader *reader,
                                                      telegram_send_answer_spec *spec) {
    uint8_t flags = telegram_send_audit_fuzz_byte(reader);
    uint8_t status_selector = telegram_send_audit_fuzz_byte(reader);
    uint8_t outcome_selector = telegram_send_audit_fuzz_byte(reader);
    uint8_t retry_selector = telegram_send_audit_fuzz_byte(reader);
    size_t body_at = reader->cursor;
    const unsigned char *body = body_at < reader->size ? reader->data + body_at : (const unsigned char *)"";
    size_t body_len = body_at < reader->size ? reader->size - body_at : 0U;
    memset(spec, 0, sizeof *spec);
    spec->status = telegram_send_audit_fuzz_statuses[status_selector % 16U];
    spec->driver_outcome = (uint8_t)(outcome_selector % 11U);
    spec->exchanged = (flags & 0x01U) != 0U ? 1U : 0U;
    spec->in_blob = (flags & 0x02U) != 0U ? 1U : 0U;
    spec->retry_after_s = telegram_send_audit_fuzz_retries[retry_selector % 6U];
    if (spec->in_blob != 0U) {
        if ((flags & 0x04U) != 0U) {
            if (body_len > TELEGRAM_SEND_BENCH_BLOB_CAP) body_len = TELEGRAM_SEND_BENCH_BLOB_CAP;
            telegram_send_audit_fuzz_require(sha256_of(body, body_len, spec->blob_hash));
            telegram_send_bench_set_blob(body, (uint32_t)body_len, spec->blob_hash);
        } else {
            memset(spec->blob_hash, 0x5AU, sizeof spec->blob_hash);
        }
        return;
    }
    if (body_len > OUTCALL_ANSWERED_TAIL_MAX) body_len = OUTCALL_ANSWERED_TAIL_MAX;
    spec->body = body;
    spec->body_len = (uint32_t)body_len;
}

static void telegram_send_audit_fuzz_fill_answered_head(telegram_send_audit_fuzz_reader *reader,
                                                        outcall_answered_blobs *head) {
    head->status = (uint16_t)(((uint16_t)telegram_send_audit_fuzz_byte(reader) << 8U) |
                              telegram_send_audit_fuzz_byte(reader));
    head->outcome = telegram_send_audit_fuzz_byte(reader);
    head->exchanged = telegram_send_audit_fuzz_byte(reader);
    head->retry_after_s = ((uint32_t)telegram_send_audit_fuzz_byte(reader) << 8U) |
                          telegram_send_audit_fuzz_byte(reader);
}

static void telegram_send_audit_fuzz_fill_go(telegram_send_audit_fuzz_reader *reader, uint8_t flags,
                                             const telegram_send_item *item, outcall_go *out_go) {
    telegram_send_arg arg;
    memset(out_go, 0, sizeof *out_go);
    memset(&arg, 0, sizeof arg);
    out_go->starts = 1U;
    out_go->call = (flags & 0x01U) != 0U ? item->call : (uint32_t)telegram_send_audit_fuzz_byte(reader);
    out_go->service = (flags & 0x02U) != 0U ? SOURCES_SERVICE_TELEGRAM_SEND
                                            : (uint16_t)telegram_send_audit_fuzz_byte(reader);
    out_go->operation = (flags & 0x04U) != 0U ? SOURCES_OP_SEND_MESSAGE
                                              : (uint16_t)telegram_send_audit_fuzz_byte(reader);
    out_go->budget_ms = (uint32_t)telegram_send_audit_fuzz_byte(reader) * 100U;
    out_go->attempt = 1U + (telegram_send_audit_fuzz_byte(reader) % 8U);
    arg.send_seq = (flags & 0x08U) != 0U ? item->send_seq
                                         : (uint64_t)telegram_send_audit_fuzz_byte(reader);
    memcpy(arg.reply_id, item->reply_id, 16U);
    if ((flags & 0x10U) != 0U) arg.reply_id[0] ^= 0xFFU;
    if ((flags & 0x20U) != 0U) arg.reserved[0] = 1U;
    memcpy(out_go->arg, &arg, sizeof arg);
}

static void telegram_send_audit_fuzz_answer(telegram_send_audit_fuzz_reader *reader) {
    sources_send_wanted wanted;
    telegram_send_answer_spec spec;
    const telegram_send_item *item;
    telegram_send_audit_fuzz_require(telegram_send_bench_open());
    telegram_send_bench_make_wanted(0x15U, 1U, 16U, &wanted);
    telegram_send_audit_fuzz_require(telegram_send_bench_send_wanted(&wanted));
    item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    telegram_send_audit_fuzz_require(item != NULL);
    if (item == NULL) return;
    telegram_send_audit_fuzz_require(telegram_send_bench_go_for(item));
    item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    telegram_send_audit_fuzz_require(item != NULL);
    if (item == NULL) return;
    telegram_send_audit_fuzz_fill_answer_spec(reader, &spec);
    telegram_send_audit_fuzz_require(telegram_send_bench_answer(&spec, item->go_seq));
    telegram_send_audit_fuzz_refold();
}

static void telegram_send_audit_fuzz_request(telegram_send_audit_fuzz_reader *reader) {
    sources_send_wanted wanted;
    outcall_go go_event;
    const telegram_send_item *item;
    uint8_t flags = telegram_send_audit_fuzz_byte(reader);
    telegram_send_audit_fuzz_require(telegram_send_bench_open());
    telegram_send_audit_fuzz_make_wanted(reader, &wanted);
    telegram_send_audit_fuzz_require(telegram_send_bench_send_wanted(&wanted));
    item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    if (item == NULL) {
        telegram_send_audit_fuzz_refold();
        return;
    }
    telegram_send_audit_fuzz_fill_go(reader, flags, item, &go_event);
    telegram_send_audit_fuzz_require(telegram_send_audit_step(SOURCES_OUTCALL_GO, &go_event,
                                                              sizeof go_event, true));
    if ((flags & 0x40U) != 0U) {
        item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
        if (item != NULL) telegram_send_audit_fuzz_require(telegram_send_bench_go_for(item));
    }
    telegram_send_audit_fuzz_refold();
}

static void telegram_send_audit_fuzz_queue(telegram_send_audit_fuzz_reader *reader) {
    sources_send_wanted wanted;
    sources_send_cancel cancel;
    uint8_t flags = telegram_send_audit_fuzz_byte(reader);
    uint8_t count = (uint8_t)(1U + (telegram_send_audit_fuzz_byte(reader) % 20U));
    telegram_send_audit_fuzz_require(telegram_send_bench_open());
    for (uint32_t index = 0U; index < count; index++) {
        telegram_send_bench_make_wanted((uint8_t)(index + 1U), index + 1U, 10U, &wanted);
        telegram_send_audit_fuzz_require(telegram_send_bench_send_wanted(&wanted));
    }
    if ((flags & 0x40U) != 0U) {
        telegram_send_bench_make_wanted(1U, 99U, 10U, &wanted);
        telegram_send_audit_fuzz_require(telegram_send_bench_send_wanted(&wanted));
    }
    memset(&cancel, 0, sizeof cancel);
    memset(cancel.reply_id, (uint8_t)(1U + (flags % count)), sizeof cancel.reply_id);
    cancel.reason = 1U + (uint8_t)(flags % 3U);
    if ((flags & 0x80U) != 0U) {
        cancel.reserved[0] = 1U;
        telegram_send_audit_fuzz_require(!telegram_send_audit_step(SOURCES_SEND_CANCEL, &cancel,
                                                                  sizeof cancel, true));
    } else {
        telegram_send_audit_fuzz_require(telegram_send_audit_step(SOURCES_SEND_CANCEL, &cancel,
                                                                  sizeof cancel, true));
    }
    telegram_send_audit_fuzz_refold();
}

static void telegram_send_audit_fuzz_fill_blob(telegram_send_audit_fuzz_reader *reader, uint8_t flags,
                                               outcall_answered_blobs *head) {
    if ((flags & 0x08U) != 0U) {
        size_t body_at = reader->cursor;
        const unsigned char *body = body_at < reader->size ? reader->data + body_at : (const unsigned char *)"";
        size_t body_len = body_at < reader->size ? reader->size - body_at : 0U;
        if (body_len > TELEGRAM_SEND_BENCH_BLOB_CAP) body_len = TELEGRAM_SEND_BENCH_BLOB_CAP;
        telegram_send_audit_fuzz_require(sha256_of(body, body_len, head->blob_hash));
        telegram_send_bench_set_blob(body, (uint32_t)body_len, head->blob_hash);
        return;
    }
    memset(head->blob_hash, 0x5AU, sizeof head->blob_hash);
}

static void telegram_send_audit_fuzz_answer_blob(telegram_send_audit_fuzz_reader *reader) {
    outcall_answered_blobs head;
    const telegram_send_item *item;
    uint8_t flags = telegram_send_audit_fuzz_byte(reader);
    item = telegram_send_audit_fuzz_start_item((flags & 0x01U) != 0U);
    if (item == NULL) return;
    memset(&head, 0, sizeof head);
    head.go_seq = (flags & 0x02U) != 0U ? item->go_seq
                                        : (uint64_t)telegram_send_audit_fuzz_byte(reader) +
                                          ((flags & 0x04U) != 0U ? 1U : 0U);
    telegram_send_audit_fuzz_fill_answered_head(reader, &head);
    head.in_blob = 1U;
    telegram_send_audit_fuzz_fill_blob(reader, flags, &head);
    telegram_send_audit_fuzz_require(telegram_send_audit_step_answered(&head, NULL, 0U, true));
    telegram_send_audit_fuzz_refold();
}

static void telegram_send_audit_fuzz_fill_inline(telegram_send_audit_fuzz_reader *reader,
                                                 outcall_answered_blobs *head,
                                                 const unsigned char **out_tail, uint32_t *out_tail_len) {
    size_t body_at;
    size_t available;
    uint32_t tail_len;
    uint16_t plain;
    tail_len = (uint32_t)(telegram_send_audit_fuzz_byte(reader) % 33U);
    body_at = reader->cursor;
    *out_tail = body_at < reader->size ? reader->data + body_at : (const unsigned char *)"";
    available = body_at < reader->size ? reader->size - body_at : 0U;
    if (tail_len > available) tail_len = (uint32_t)available;
    plain = (uint16_t)(tail_len == 0U ? 0U
                                      : (uint32_t)telegram_send_audit_fuzz_byte(reader) % (tail_len + 1U));
    head->plain_bytes_1 = plain;
    head->body_bytes = tail_len - (uint32_t)plain;
    *out_tail_len = tail_len;
}

static void telegram_send_audit_fuzz_answer_inline(telegram_send_audit_fuzz_reader *reader) {
    outcall_answered_blobs head;
    const telegram_send_item *item;
    const unsigned char *tail = NULL;
    uint32_t tail_len = 0U;
    uint8_t flags = telegram_send_audit_fuzz_byte(reader);
    item = telegram_send_audit_fuzz_start_item((flags & 0x01U) != 0U);
    if (item == NULL) return;
    memset(&head, 0, sizeof head);
    head.go_seq = (flags & 0x02U) != 0U ? item->go_seq
                                        : (uint64_t)telegram_send_audit_fuzz_byte(reader);
    telegram_send_audit_fuzz_fill_answered_head(reader, &head);
    telegram_send_audit_fuzz_fill_inline(reader, &head, &tail, &tail_len);
    telegram_send_audit_fuzz_require(telegram_send_audit_step_answered(&head, tail, tail_len, true));
    telegram_send_audit_fuzz_refold();
}

static void telegram_send_audit_fuzz_fill_done(telegram_send_audit_fuzz_reader *reader, uint8_t flags,
                                               const telegram_send_item *item, outcall_done *out_event) {
    telegram_send_done_arg done_arg;
    memset(out_event, 0, sizeof *out_event);
    out_event->call = (flags & 0x02U) != 0U ? item->call : (uint32_t)telegram_send_audit_fuzz_byte(reader);
    out_event->service = (flags & 0x04U) != 0U ? SOURCES_SERVICE_TELEGRAM_SEND
                                               : (uint16_t)telegram_send_audit_fuzz_byte(reader);
    out_event->operation = (uint16_t)telegram_send_audit_fuzz_byte(reader);
    out_event->retry_after_s = telegram_send_audit_fuzz_done_retries[telegram_send_audit_fuzz_byte(reader) % 5U];
    out_event->http_status = (uint16_t)(((uint16_t)telegram_send_audit_fuzz_byte(reader) << 8U) |
                                        telegram_send_audit_fuzz_byte(reader));
    out_event->outcome = (uint8_t)(telegram_send_audit_fuzz_byte(reader) % 12U);
    out_event->attempts = (uint8_t)(telegram_send_audit_fuzz_byte(reader) % 9U);
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.fail_reason = (uint8_t)(telegram_send_audit_fuzz_byte(reader) % 6U);
    done_arg.unk_reason = (uint8_t)(telegram_send_audit_fuzz_byte(reader) % 7U);
    done_arg.has_far_id = (uint8_t)(telegram_send_audit_fuzz_byte(reader) & 1U);
    for (uint32_t index = 0U; index < SOURCES_HASH_BYTES; index++) {
        done_arg.far_id_hash[index] = telegram_send_audit_fuzz_byte(reader);
    }
    memcpy(out_event->done_arg, &done_arg, sizeof done_arg);
}

static void telegram_send_audit_fuzz_done(telegram_send_audit_fuzz_reader *reader) {
    outcall_done event;
    const telegram_send_item *item;
    uint8_t flags = telegram_send_audit_fuzz_byte(reader);
    item = telegram_send_audit_fuzz_start_item((flags & 0x01U) != 0U);
    if (item == NULL) return;
    telegram_send_audit_fuzz_fill_done(reader, flags, item, &event);
    telegram_send_audit_fuzz_require(telegram_send_audit_step(SOURCES_OUTCALL_DONE, &event, sizeof event, true));
    telegram_send_audit_fuzz_refold();
}

static void telegram_send_audit_fuzz_started(telegram_send_audit_fuzz_reader *reader) {
    sources_send_wanted wanted;
    sources_send_cancel cancel;
    uint8_t flags = telegram_send_audit_fuzz_byte(reader);
    uint8_t count = (uint8_t)(telegram_send_audit_fuzz_byte(reader) % 18U);
    telegram_send_audit_fuzz_require(telegram_send_bench_open());
    for (uint32_t index = 0U; index < count; index++) {
        telegram_send_bench_make_wanted((uint8_t)(index + 1U), index + 1U, 10U, &wanted);
        telegram_send_audit_fuzz_require(telegram_send_bench_send_wanted(&wanted));
    }
    if (count > 1U && (flags & 0x01U) != 0U) {
        memset(&cancel, 0, sizeof cancel);
        memset(cancel.reply_id, 1U, sizeof cancel.reply_id);
        cancel.reason = 1U;
        telegram_send_audit_fuzz_require(telegram_send_audit_step(SOURCES_SEND_CANCEL, &cancel,
                                                                  sizeof cancel, true));
    }
    if (count > 1U && (flags & 0x02U) != 0U) {
        const telegram_send_item *item = telegram_send_find_reply(
            telegram_send_bench_book(), (const uint8_t[16]){1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1});
        if (item != NULL) telegram_send_audit_fuzz_require(telegram_send_bench_go_for(item));
    }
    telegram_send_audit_fuzz_require(telegram_send_bench_started());
    telegram_send_audit_fuzz_refold();
}

static void telegram_send_audit_fuzz_tick(telegram_send_audit_fuzz_reader *reader) {
    outcall_result result;
    telegram_send_done_arg done_arg;
    telegram_send_done_spec done_spec;
    const telegram_send_item *item;
    uint8_t flags = telegram_send_audit_fuzz_byte(reader);
    item = telegram_send_audit_fuzz_start_ticked_item(true);
    if (item == NULL) return;
    telegram_send_audit_fuzz_require(telegram_send_bench_tick(TELEGRAM_SEND_BENCH_BASE_S));
    telegram_send_audit_fuzz_require(telegram_send_bench_answer_inline(
        429U, telegram_send_audit_fuzz_bodies[flags % 4U],
        telegram_send_audit_fuzz_headers[(flags >> 2U) % 4U], item->go_seq));
    telegram_send_audit_fuzz_require(telegram_send_audit_last_result(&result));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    done_spec = (telegram_send_done_spec){.call = item->call, .retry_s = result.retry_after_s,
                                          .status = result.http_status, .outcome = result.outcome,
                                          .done_arg = &done_arg};
    telegram_send_audit_fuzz_require(telegram_send_bench_done(&done_spec));
    if ((flags & 0x80U) != 0U) {
        sources_send_cancel cancel;
        memset(&cancel, 0, sizeof cancel);
        memcpy(cancel.reply_id, item->reply_id, 16U);
        cancel.reason = 1U;
        telegram_send_audit_fuzz_require(telegram_send_audit_step(SOURCES_SEND_CANCEL, &cancel,
                                                                  sizeof cancel, true));
    }
    telegram_send_audit_fuzz_require(telegram_send_bench_tick(
        TELEGRAM_SEND_BENCH_BASE_S + telegram_send_audit_fuzz_deltas[(flags >> 4U) % 5U]));
    telegram_send_audit_fuzz_refold();
}

static void telegram_send_audit_fuzz_raw_go(telegram_send_audit_fuzz_reader *reader) {
    outcall_go go_event;
    memset(&go_event, 0, sizeof go_event);
    go_event.starts = (uint64_t)telegram_send_audit_fuzz_byte(reader);
    go_event.call = (uint32_t)telegram_send_audit_fuzz_byte(reader);
    go_event.service = (uint16_t)telegram_send_audit_fuzz_byte(reader);
    go_event.operation = (uint16_t)telegram_send_audit_fuzz_byte(reader);
    go_event.budget_ms = (uint32_t)telegram_send_audit_fuzz_byte(reader) * 100U;
    go_event.attempt = 1U + (telegram_send_audit_fuzz_byte(reader) % 8U);
    for (uint32_t index = 0U; index < OUTCALL_ARG_BYTES; index++) {
        go_event.arg[index] = telegram_send_audit_fuzz_byte(reader);
    }
    telegram_send_audit_fuzz_require(telegram_send_audit_step(SOURCES_OUTCALL_GO, &go_event,
                                                              sizeof go_event, true));
}

static void telegram_send_audit_fuzz_raw_cancel(telegram_send_audit_fuzz_reader *reader) {
    sources_send_cancel cancel;
    memset(&cancel, 0, sizeof cancel);
    for (uint32_t index = 0U; index < 16U; index++) {
        cancel.reply_id[index] = telegram_send_audit_fuzz_byte(reader);
    }
    cancel.reason = 1U + (uint8_t)(telegram_send_audit_fuzz_byte(reader) % 3U);
    telegram_send_audit_fuzz_require(telegram_send_audit_step(SOURCES_SEND_CANCEL, &cancel,
                                                              sizeof cancel, true));
}

static void telegram_send_audit_fuzz_raw_tick(telegram_send_audit_fuzz_reader *reader) {
    clock_tick tick;
    memset(&tick, 0, sizeof tick);
    tick.missed = (uint32_t)telegram_send_audit_fuzz_byte(reader);
    tick.at_s = (uint32_t)telegram_send_audit_fuzz_byte(reader);
    tick.asked_s = (uint32_t)telegram_send_audit_fuzz_byte(reader);
    telegram_send_audit_fuzz_require(telegram_send_audit_step(SOURCES_CLOCK_TICK, &tick, sizeof tick, true));
}

static void telegram_send_audit_fuzz_raw(telegram_send_audit_fuzz_reader *reader) {
    uint8_t choice = telegram_send_audit_fuzz_byte(reader);
    telegram_send_audit_fuzz_require(telegram_send_bench_open());
    if (choice % 3U == 0U) telegram_send_audit_fuzz_raw_go(reader);
    else if (choice % 3U == 1U) telegram_send_audit_fuzz_raw_cancel(reader);
    else telegram_send_audit_fuzz_raw_tick(reader);
    telegram_send_audit_fuzz_refold();
}

static const telegram_send_audit_fuzz_case telegram_send_audit_fuzz_cases[] = {
    telegram_send_audit_fuzz_answer,
    telegram_send_audit_fuzz_request,
    telegram_send_audit_fuzz_queue,
    telegram_send_audit_fuzz_answer_blob,
    telegram_send_audit_fuzz_answer_inline,
    telegram_send_audit_fuzz_done,
    telegram_send_audit_fuzz_started,
    telegram_send_audit_fuzz_tick,
    telegram_send_audit_fuzz_raw,
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    telegram_send_audit_fuzz_reader reader = {.data = data, .size = size, .cursor = 1U};
    uint8_t selector = size > 0U ? data[0] : 0U;
    telegram_send_audit_fuzz_cases[selector % (sizeof telegram_send_audit_fuzz_cases /
                                               sizeof telegram_send_audit_fuzz_cases[0])](&reader);
    return 0;
}
