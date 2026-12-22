#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static instagram_state instagram_audit_state_buffer;
static const instagram_state instagram_audit_state_zero;
static unsigned char instagram_audit_state_payload[sizeof(channels_carousel_item_ready) + 64u];
static const char instagram_audit_state_long_id[] = "1234567890123456789012345678901";

static void instagram_audit_state_set_ref_bytes(outcall_go *event, uint8_t ref_bytes) {
    channels_call_arg arg;
    memcpy(&arg, event->arg, sizeof arg);
    arg.ref_bytes = ref_bytes;
    memcpy(event->arg, &arg, sizeof arg);
}

static void instagram_audit_state_fold_go(instagram_state *state, uint64_t seq,
                                          const outcall_go *event) {
    ev_head head = bench_make_head(CHANNELS_OUTCALL_GO, seq, 1769889600);
    bench_host_fold(&instagram_2_module, state, &head, event);
}

static void instagram_audit_state_fold_result(instagram_state *state, uint64_t seq,
                                              const outcall_result *result) {
    ev_head head = bench_make_head(CHANNELS_OUTCALL_RESULT, seq, 1769889600);
    bench_host_fold(&instagram_2_module, state, &head, result);
}

static void instagram_audit_state_fold_started(instagram_state *state) {
    ev_started started;
    ev_head head = bench_make_head(EV_KIND_STARTED, 70, 1769889600);
    memset(&started, 0, sizeof started);
    started.starts = 1;
    bench_host_fold(&instagram_2_module, state, &head, &started);
}

static channels_carousel_item_ready instagram_audit_state_ready(uint8_t pub_mark, uint8_t slot,
                                                               uint8_t total) {
    channels_carousel_item_ready ready;
    memset(&ready, 0, sizeof ready);
    ready.pub_id[0] = pub_mark;
    ready.channel = 5u;
    ready.slot = slot;
    ready.total = total;
    ready.container_id_bytes = 3u;
    return ready;
}

static void instagram_audit_state_fold_carousel(instagram_state *state,
    const channels_carousel_item_ready *ready, const char *id_text) {
    ev_head head = bench_make_head(CHANNELS_CAROUSEL_ITEM_READY, 70u, 1769889600);
    size_t len = id_text != NULL ? strlen(id_text) : 0;
    memcpy(instagram_audit_state_payload, ready, sizeof *ready);
    if (len > 0) memcpy(instagram_audit_state_payload + sizeof *ready, id_text, len);
    head.len = posting_media_to_u32(sizeof *ready + len);
    bench_host_fold(&instagram_2_module, state, &head, instagram_audit_state_payload);
}

static void instagram_audit_state_carousel_ignored(ctest_t *test,
    const channels_carousel_item_ready *ready, const char *id_text) {
    memset(&instagram_audit_state_buffer, 0, sizeof instagram_audit_state_buffer);
    instagram_audit_state_fold_carousel(&instagram_audit_state_buffer, ready, id_text);
    CHECK_EQ_MEM(test, &instagram_audit_state_buffer.calls.carousel,
                 sizeof instagram_audit_state_buffer.calls.carousel,
                 &instagram_audit_state_zero.calls.carousel,
                 sizeof instagram_audit_state_zero.calls.carousel);
}

static void instagram_audit_state_go_other_service_ignored(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    memset(&instagram_audit_state_buffer, 0, sizeof instagram_audit_state_buffer);
    event.service = 4u;
    instagram_audit_state_fold_go(&instagram_audit_state_buffer, 55, &event);
    CHECK_EQ_MEM(test, &instagram_audit_state_buffer, sizeof instagram_audit_state_buffer,
                 &instagram_audit_state_zero, sizeof instagram_audit_state_zero);
}

static void instagram_audit_state_go_clamps_step_and_ref_bytes(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, 3u, "ctr");
    memset(&instagram_audit_state_buffer, 0, sizeof instagram_audit_state_buffer);
    instagram_audit_state_set_ref_bytes(&event, 32);
    instagram_audit_state_fold_go(&instagram_audit_state_buffer, 55, &event);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].go_seq, 55);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].operation, CHANNELS_OP_SEND);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].step, CHANNELS_STEP_SINGLE);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].ref_bytes, 0);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].pub_id[0], 0xAAu);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].channel, 5);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.next_slot, 1);
}

static void instagram_audit_state_go_keeps_boundary_step_and_ref(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, instagram_audit_state_long_id);
    memset(&instagram_audit_state_buffer, 0, sizeof instagram_audit_state_buffer);
    instagram_audit_state_fold_go(&instagram_audit_state_buffer, 56, &event);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].step, CHANNELS_STEP_PUBLISH);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].ref_bytes, 31);
    CHECK_EQ_MEM(test, instagram_audit_state_buffer.calls.rows[0].ref, 31,
                 instagram_audit_state_long_id, 31);
}

static void instagram_audit_state_go_ring_overwrites_oldest_slot(ctest_t *test) {
    memset(&instagram_audit_state_buffer, 0, sizeof instagram_audit_state_buffer);
    for (uint64_t index = 1; index <= 5; index++) {
        outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
        instagram_audit_state_fold_go(&instagram_audit_state_buffer, index, &event);
    }
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.next_slot, 1);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].go_seq, 5);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[1].go_seq, 2);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[2].go_seq, 3);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[3].go_seq, 4);
}

static void instagram_audit_state_result_marks_only_matching_go_seq(ctest_t *test) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_result result;
    memset(&instagram_audit_state_buffer, 0, sizeof instagram_audit_state_buffer);
    memset(&result, 0, sizeof result);
    instagram_audit_state_fold_go(&instagram_audit_state_buffer, 55, &go_event);
    result.go_seq = 0;
    instagram_audit_state_fold_result(&instagram_audit_state_buffer, 60, &result);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].answered, 0);
    result.go_seq = 999;
    instagram_audit_state_fold_result(&instagram_audit_state_buffer, 61, &result);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].answered, 0);
    result.go_seq = 55;
    instagram_audit_state_fold_result(&instagram_audit_state_buffer, 62, &result);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].answered, 1);
}

static void instagram_audit_state_started_clears_rows_not_carousel(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    memset(&instagram_audit_state_buffer, 0, sizeof instagram_audit_state_buffer);
    instagram_audit_state_fold_go(&instagram_audit_state_buffer, 55, &event);
    instagram_audit_state_buffer.calls.carousel.slots[0].used = 1u;
    instagram_audit_state_fold_started(&instagram_audit_state_buffer);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.next_slot, 0);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.rows[0].go_seq, 0);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.carousel.slots[0].used, 1);
}

static void instagram_audit_state_carousel_ignores_bad_channel(ctest_t *test) {
    channels_carousel_item_ready ready = instagram_audit_state_ready(0xAAu, 1u, 2u);
    ready.channel = 0;
    instagram_audit_state_carousel_ignored(test, &ready, "ctr");
    ready = instagram_audit_state_ready(0xAAu, 1u, 2u);
    ready.channel = 17;
    instagram_audit_state_carousel_ignored(test, &ready, "ctr");
}

static void instagram_audit_state_carousel_ignores_bad_total(ctest_t *test) {
    channels_carousel_item_ready ready = instagram_audit_state_ready(0xAAu, 1u, 1u);
    instagram_audit_state_carousel_ignored(test, &ready, "ctr");
    ready = instagram_audit_state_ready(0xAAu, 1u, 5u);
    instagram_audit_state_carousel_ignored(test, &ready, "ctr");
}

static void instagram_audit_state_carousel_ignores_bad_slot(ctest_t *test) {
    channels_carousel_item_ready ready = instagram_audit_state_ready(0xAAu, 0u, 2u);
    instagram_audit_state_carousel_ignored(test, &ready, "ctr");
    ready = instagram_audit_state_ready(0xAAu, 3u, 2u);
    instagram_audit_state_carousel_ignored(test, &ready, "ctr");
}

static void instagram_audit_state_carousel_ignores_bad_id_length(ctest_t *test) {
    channels_carousel_item_ready ready = instagram_audit_state_ready(0xAAu, 1u, 2u);
    ready.container_id_bytes = 0;
    instagram_audit_state_carousel_ignored(test, &ready, "");
    ready = instagram_audit_state_ready(0xAAu, 1u, 2u);
    ready.container_id_bytes = 32;
    instagram_audit_state_carousel_ignored(test, &ready, "");
}

static void instagram_audit_state_carousel_ignores_tail_length_mismatch(ctest_t *test) {
    channels_carousel_item_ready ready = instagram_audit_state_ready(0xAAu, 1u, 2u);
    instagram_audit_state_carousel_ignored(test, &ready, "ct");
}

static void instagram_audit_state_carousel_ignores_invalid_id_text(ctest_t *test) {
    channels_carousel_item_ready ready = instagram_audit_state_ready(0xAAu, 1u, 2u);
    instagram_audit_state_carousel_ignored(test, &ready, "a/b");
}

static void instagram_audit_state_carousel_ignores_zero_pub_id(ctest_t *test) {
    channels_carousel_item_ready ready = instagram_audit_state_ready(0u, 1u, 2u);
    instagram_audit_state_carousel_ignored(test, &ready, "ctr");
}

static void instagram_audit_state_carousel_accepts_31_byte_id(ctest_t *test) {
    channels_carousel_item_ready ready = instagram_audit_state_ready(0xAAu, 1u, 2u);
    ready.container_id_bytes = 31;
    memset(&instagram_audit_state_buffer, 0, sizeof instagram_audit_state_buffer);
    instagram_audit_state_fold_carousel(&instagram_audit_state_buffer, &ready,
                                        instagram_audit_state_long_id);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.carousel.slots[0].used, 1);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.carousel.slots[0].total, 2);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.carousel.slots[0].id_lens[0], 31);
    CHECK_EQ_MEM(test, instagram_audit_state_buffer.calls.carousel.slots[0].ids[0], 31,
                 instagram_audit_state_long_id, 31);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.carousel.next_slot, 1);
}

static void instagram_audit_state_carousel_fifth_pub_overwrites_oldest(ctest_t *test) {
    memset(&instagram_audit_state_buffer, 0, sizeof instagram_audit_state_buffer);
    for (uint8_t index = 1; index <= 5; index++) {
        channels_carousel_item_ready ready = instagram_audit_state_ready(index, 1u, 2u);
        instagram_audit_state_fold_carousel(&instagram_audit_state_buffer, &ready, "ctr");
    }
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.carousel.next_slot, 1);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.carousel.slots[0].used, 1);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.carousel.slots[0].pub_id[0], 5);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.carousel.slots[1].pub_id[0], 2);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.carousel.slots[2].pub_id[0], 3);
    CHECK_EQ_U64(test, instagram_audit_state_buffer.calls.carousel.slots[3].pub_id[0], 4);
}

CTEST_SUITE("instagram_audit_state",
            {"go_other_service_ignored", instagram_audit_state_go_other_service_ignored},
            {"go_clamps_step_and_ref_bytes", instagram_audit_state_go_clamps_step_and_ref_bytes},
            {"go_keeps_boundary_step_and_ref", instagram_audit_state_go_keeps_boundary_step_and_ref},
            {"go_ring_overwrites_oldest_slot", instagram_audit_state_go_ring_overwrites_oldest_slot},
            {"result_marks_only_matching_go_seq", instagram_audit_state_result_marks_only_matching_go_seq},
            {"started_clears_rows_not_carousel", instagram_audit_state_started_clears_rows_not_carousel},
            {"carousel_ignores_bad_channel", instagram_audit_state_carousel_ignores_bad_channel},
            {"carousel_ignores_bad_total", instagram_audit_state_carousel_ignores_bad_total},
            {"carousel_ignores_bad_slot", instagram_audit_state_carousel_ignores_bad_slot},
            {"carousel_ignores_bad_id_length", instagram_audit_state_carousel_ignores_bad_id_length},
            {"carousel_ignores_tail_length_mismatch",
             instagram_audit_state_carousel_ignores_tail_length_mismatch},
            {"carousel_ignores_invalid_id_text", instagram_audit_state_carousel_ignores_invalid_id_text},
            {"carousel_ignores_zero_pub_id", instagram_audit_state_carousel_ignores_zero_pub_id},
            {"carousel_accepts_31_byte_id", instagram_audit_state_carousel_accepts_31_byte_id},
            {"carousel_fifth_pub_overwrites_oldest",
             instagram_audit_state_carousel_fifth_pub_overwrites_oldest})
