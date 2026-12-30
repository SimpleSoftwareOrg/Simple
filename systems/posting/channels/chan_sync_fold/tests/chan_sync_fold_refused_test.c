#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync_fold/chan_sync_fold.h"

static chan_sync_book refused_book;

static void refused_ended(uint8_t operation, uint8_t result) {
    static const ev_bytes none = {.bytes = NULL, .len = 0};
    const ev_head head = {0};
    channels_ended event = {.channel = 1u, .operation = operation, .result = result, .http_status = 403u};
    event.pub_id[0] = 1u;
    chan_sync_book_on_ended(&refused_book, &head, &event, none);
}

static void refused_counts(ctest_t *test, uint8_t operation, uint32_t streak) {
    memset(&refused_book, 0, sizeof refused_book);
    refused_book.channels[0].fail_streak = 2u;
    refused_ended(operation, CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK_EQ_U64(test, refused_book.channels[0].fail_streak, streak);
    CHECK_EQ_U64(test, refused_book.channels[0].last_fail_status, 403);
    refused_ended(operation, CHANNELS_RESULT_UNKNOWN);
    CHECK_EQ_U64(test, refused_book.channels[0].fail_streak, streak + 1u);
}

static void t_refused_change_or_deletion_never_counts_towards_a_halt(ctest_t *test) {
    refused_counts(test, CHANNELS_OP_EDIT, 2u);
    refused_counts(test, CHANNELS_OP_DELETE, 2u);
}

static void t_refused_post_counts_towards_a_halt(ctest_t *test) { refused_counts(test, CHANNELS_OP_SEND, 3u); }

static void t_whole_post_leaves_without_containers(ctest_t *test) {
    chan_sync_item item;
    chan_sync_item empty;
    memset(&empty, 0, sizeof empty);
    memset(&item, 0x5a, sizeof item);
    chan_sync_item_leaves_as(&item, CHANNELS_STEP_CONTAINER);
    CHECK_EQ_U64(test, item.step, CHANNELS_STEP_CONTAINER);
    CHECK_EQ_U64(test, item.stage, 0x5a);
    CHECK_EQ_U64(test, item.container_bytes, 0x5a);
    chan_sync_item_leaves_as(&item, CHANNELS_STEP_SINGLE);
    CHECK_EQ_U64(test, item.step, CHANNELS_STEP_SINGLE);
    CHECK_EQ_U64(test, item.stage, CHAN_STAGE_FIRST);
    CHECK_EQ_U64(test, item.container_bytes, 0);
    CHECK_EQ_MEM(test, item.container_id, sizeof item.container_id, empty.container_id, sizeof empty.container_id);
    CHECK_EQ_MEM(test, &item.carousel, sizeof item.carousel, &empty.carousel, sizeof empty.carousel);
}

CTEST_SUITE("chan_sync_fold_refused",
            {"change_or_deletion_never_counts_towards_a_halt", t_refused_change_or_deletion_never_counts_towards_a_halt},
            {"post_counts_towards_a_halt", t_refused_post_counts_towards_a_halt},
            {"whole_post_leaves_without_containers", t_whole_post_leaves_without_containers})
