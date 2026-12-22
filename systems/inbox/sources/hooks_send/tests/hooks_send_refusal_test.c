#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_send/tests/hooks_send_bench.h"

static bool hooks_send_refusal_last_ended(sources_send_ended *out_end) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_end) return false;
    memcpy(out_end, payload, sizeof *out_end);
    return true;
}

static void hooks_send_refusal_check_wanted(ctest_t *test, const sources_send_wanted *event, uint64_t reason) {
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    CHECK(test, hooks_send_bench_send_wanted(event));
    CHECK(test, hooks_send_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, reason);
    CHECK_EQ_MEM(test, ended.reply_id, 16U, event->reply_id, 16U);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
    CHECK(test, hooks_send_bench_output_count() == 1U);
}

static void hooks_send_refusal_check_page(ctest_t *test, const sources_send_wanted_page *event, uint64_t reason) {
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    CHECK(test, hooks_send_bench_send_wanted_page(event));
    CHECK(test, hooks_send_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, reason);
    CHECK_EQ_MEM(test, ended.reply_id, 16U, event->reply_id, 16U);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
    CHECK(test, hooks_send_bench_output_count() == 1U);
}

static void t_hooks_send_refusal_wanted_send_seq_zero(ctest_t *test) {
    sources_send_wanted wanted;
    hooks_send_bench_make_wanted(0x11U, 0U, 10U, &wanted);
    hooks_send_refusal_check_wanted(test, &wanted, 4);
}

static void t_hooks_send_refusal_wanted_reserved_nonzero(ctest_t *test) {
    sources_send_wanted wanted;
    hooks_send_bench_make_wanted(0x12U, 7U, 10U, &wanted);
    wanted.reserved[0] = 1U;
    CHECK(test, hooks_send_bench_open());
    CHECK(test, !hooks_send_bench_send_wanted(&wanted));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void t_hooks_send_refusal_wanted_text_zero(ctest_t *test) {
    sources_send_wanted wanted;
    hooks_send_bench_make_wanted(0x13U, 8U, 0U, &wanted);
    hooks_send_refusal_check_wanted(test, &wanted, 4);
}

static void t_hooks_send_refusal_wanted_reply_id_zero(ctest_t *test) {
    sources_send_wanted wanted;
    hooks_send_bench_make_wanted(0x14U, 9U, 10U, &wanted);
    memset(wanted.reply_id, 0, sizeof wanted.reply_id);
    hooks_send_refusal_check_wanted(test, &wanted, 4);
}

static void t_hooks_send_refusal_wanted_recipient_hash_zero(ctest_t *test) {
    sources_send_wanted wanted;
    hooks_send_bench_make_wanted(0x15U, 10U, 10U, &wanted);
    memset(wanted.recipient_blob_hash, 0, sizeof wanted.recipient_blob_hash);
    hooks_send_refusal_check_wanted(test, &wanted, 4);
}

static void t_hooks_send_refusal_wanted_text_hash_zero(ctest_t *test) {
    sources_send_wanted wanted;
    hooks_send_bench_make_wanted(0x16U, 11U, 10U, &wanted);
    memset(wanted.text_hash, 0, sizeof wanted.text_hash);
    hooks_send_refusal_check_wanted(test, &wanted, 4);
}

static void t_hooks_send_refusal_wanted_duplicate_ignored(ctest_t *test) {
    sources_send_wanted wanted;
    const hooks_send_item *item;
    CHECK(test, hooks_send_bench_open());
    hooks_send_bench_make_wanted(0x17U, 12U, 10U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 1);
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL && item->state == 2U);
}

static void t_hooks_send_refusal_page_channel_other_ignored(ctest_t *test) {
    sources_send_wanted_page wanted;
    CHECK(test, hooks_send_bench_open());
    hooks_send_bench_make_page_wanted(0x21U, 20U, 10U, &wanted);
    wanted.channel = 4U;
    CHECK(test, hooks_send_bench_send_wanted_page(&wanted));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void t_hooks_send_refusal_page_send_seq_zero(ctest_t *test) {
    sources_send_wanted_page wanted;
    hooks_send_bench_make_page_wanted(0x22U, 0U, 10U, &wanted);
    hooks_send_refusal_check_page(test, &wanted, 4);
}

static void t_hooks_send_refusal_page_reserved_nonzero(ctest_t *test) {
    sources_send_wanted_page wanted;
    hooks_send_bench_make_page_wanted(0x23U, 21U, 10U, &wanted);
    wanted.reserved[0] = 1U;
    CHECK(test, hooks_send_bench_open());
    CHECK(test, !hooks_send_bench_send_wanted_page(&wanted));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
}

static void t_hooks_send_refusal_page_window_negative(ctest_t *test) {
    sources_send_wanted_page wanted;
    hooks_send_bench_make_page_wanted(0x24U, 22U, 10U, &wanted);
    wanted.window_closes_utc = -1;
    hooks_send_refusal_check_page(test, &wanted, 4);
}

static void t_hooks_send_refusal_page_text_zero(ctest_t *test) {
    sources_send_wanted_page wanted;
    hooks_send_bench_make_page_wanted(0x25U, 23U, 0U, &wanted);
    hooks_send_refusal_check_page(test, &wanted, 4);
}

static void t_hooks_send_refusal_page_text_over_8192_too_long(ctest_t *test) {
    sources_send_wanted_page wanted;
    hooks_send_bench_make_page_wanted(0x26U, 24U, 8193U, &wanted);
    hooks_send_refusal_check_page(test, &wanted, 5);
}

static void t_hooks_send_refusal_page_recipient_zero(ctest_t *test) {
    sources_send_wanted_page wanted;
    hooks_send_bench_make_page_wanted(0x27U, 25U, 10U, &wanted);
    wanted.recipient_blob_bytes = 0U;
    hooks_send_refusal_check_page(test, &wanted, 4);
}

static void t_hooks_send_refusal_page_recipient_over_128(ctest_t *test) {
    sources_send_wanted_page wanted;
    hooks_send_bench_make_page_wanted(0x28U, 26U, 10U, &wanted);
    wanted.recipient_blob_bytes = 129U;
    hooks_send_refusal_check_page(test, &wanted, 4);
}

static void t_hooks_send_refusal_page_reply_id_zero(ctest_t *test) {
    sources_send_wanted_page wanted;
    hooks_send_bench_make_page_wanted(0x29U, 27U, 10U, &wanted);
    memset(wanted.reply_id, 0, sizeof wanted.reply_id);
    hooks_send_refusal_check_page(test, &wanted, 4);
}

static void t_hooks_send_refusal_page_recipient_hash_zero(ctest_t *test) {
    sources_send_wanted_page wanted;
    hooks_send_bench_make_page_wanted(0x2aU, 28U, 10U, &wanted);
    memset(wanted.recipient_blob_hash, 0, sizeof wanted.recipient_blob_hash);
    hooks_send_refusal_check_page(test, &wanted, 4);
}

static void t_hooks_send_refusal_page_text_hash_zero(ctest_t *test) {
    sources_send_wanted_page wanted;
    hooks_send_bench_make_page_wanted(0x2bU, 29U, 10U, &wanted);
    memset(wanted.text_hash, 0, sizeof wanted.text_hash);
    hooks_send_refusal_check_page(test, &wanted, 4);
}

static void t_hooks_send_refusal_page_queue_full(ctest_t *test) {
    sources_send_wanted_page wanted;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    for (uint8_t index = 1U; index <= 16U; index++) {
        hooks_send_bench_make_page_wanted(index, index, 10U, &wanted);
        CHECK(test, hooks_send_bench_send_wanted_page(&wanted));
    }
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 16);
    hooks_send_bench_make_page_wanted(17U, 17U, 10U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_page(&wanted));
    CHECK(test, hooks_send_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 4);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 16);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 1);
}

static void t_hooks_send_refusal_page_duplicate_ignored(ctest_t *test) {
    sources_send_wanted_page wanted;
    const hooks_send_item *item;
    CHECK(test, hooks_send_bench_open());
    hooks_send_bench_make_page_wanted(0x2cU, 30U, 10U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_page(&wanted));
    CHECK(test, hooks_send_bench_send_wanted_page(&wanted));
    CHECK_EQ_U64(test, hooks_send_bench_output_count(), 0);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 1);
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL && item->state == 2U);
}

CTEST_SUITE("hooks_send_refusal",
            {"wanted_send_seq_zero", t_hooks_send_refusal_wanted_send_seq_zero},
            {"wanted_reserved_nonzero", t_hooks_send_refusal_wanted_reserved_nonzero},
            {"wanted_text_zero", t_hooks_send_refusal_wanted_text_zero},
            {"wanted_reply_id_zero", t_hooks_send_refusal_wanted_reply_id_zero},
            {"wanted_recipient_hash_zero", t_hooks_send_refusal_wanted_recipient_hash_zero},
            {"wanted_text_hash_zero", t_hooks_send_refusal_wanted_text_hash_zero},
            {"wanted_duplicate_ignored", t_hooks_send_refusal_wanted_duplicate_ignored},
            {"page_channel_other_ignored", t_hooks_send_refusal_page_channel_other_ignored},
            {"page_send_seq_zero", t_hooks_send_refusal_page_send_seq_zero},
            {"page_reserved_nonzero", t_hooks_send_refusal_page_reserved_nonzero},
            {"page_window_negative", t_hooks_send_refusal_page_window_negative},
            {"page_text_zero", t_hooks_send_refusal_page_text_zero},
            {"page_text_over_8192_too_long", t_hooks_send_refusal_page_text_over_8192_too_long},
            {"page_recipient_zero", t_hooks_send_refusal_page_recipient_zero},
            {"page_recipient_over_128", t_hooks_send_refusal_page_recipient_over_128},
            {"page_reply_id_zero", t_hooks_send_refusal_page_reply_id_zero},
            {"page_recipient_hash_zero", t_hooks_send_refusal_page_recipient_hash_zero},
            {"page_text_hash_zero", t_hooks_send_refusal_page_text_hash_zero},
            {"page_queue_full", t_hooks_send_refusal_page_queue_full},
            {"page_duplicate_ignored", t_hooks_send_refusal_page_duplicate_ignored})
