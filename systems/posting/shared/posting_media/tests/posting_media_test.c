#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_media/posting_media.h"

static posting_media_carousel_item carousel_item(uint8_t slot, uint8_t total, const char *cid) {
    posting_media_carousel_item item;
    size_t len = strlen(cid);
    memset(&item, 0, sizeof item);
    memcpy(item.container_id, cid, len);
    item.id_len = (uint8_t)len;
    item.slot = slot;
    item.total = total;
    return item;
}

static void t_carousel_add_records_slot(ctest_t *test) {
    posting_media_carousel_state state;
    posting_media_carousel_item item = carousel_item(2u, 3u, "ctr_2");
    memset(&state, 0, sizeof state);
    CHECK_EQ_U64(test, sizeof(posting_media_carousel_item), 36);
    CHECK_EQ_U64(test, sizeof(posting_media_carousel_state), 136);
    CHECK(test, posting_media_carousel_add(&state, &item));
    CHECK_EQ_U64(test, state.total, 3);
    CHECK_EQ_U64(test, state.done, 2);
    CHECK_EQ_U64(test, state.id_lens[1], 5);
    CHECK_EQ_MEM(test, state.ids[1], 5, "ctr_2", 5);
    CHECK_EQ_U64(test, state.id_lens[0], 0);
    item = carousel_item(1u, 3u, "ctr_1");
    CHECK(test, posting_media_carousel_add(&state, &item));
    CHECK_EQ_U64(test, state.done, 1);
}

static void t_carousel_add_rejects_bounds(ctest_t *test) {
    posting_media_carousel_state state;
    posting_media_carousel_item item;
    memset(&state, 0, sizeof state);
    item = carousel_item(0u, 3u, "ctr_1");
    CHECK(test, !posting_media_carousel_add(&state, &item));
    item = carousel_item(4u, 3u, "ctr_1");
    CHECK(test, !posting_media_carousel_add(&state, &item));
    item = carousel_item(1u, 1u, "ctr_1");
    CHECK(test, !posting_media_carousel_add(&state, &item));
    item = carousel_item(1u, 5u, "ctr_1");
    CHECK(test, !posting_media_carousel_add(&state, &item));
    item = carousel_item(1u, 3u, "bad id");
    item.id_len = 6;
    CHECK(test, !posting_media_carousel_add(&state, &item));
    item = carousel_item(1u, 3u, "");
    CHECK(test, !posting_media_carousel_add(&state, &item));
    CHECK(test, !posting_media_carousel_add(NULL, &item));
    CHECK(test, !posting_media_carousel_add(&state, NULL));
}

static int64_t live[POSTING_MEDIA_WINDOW_CAP];

static void t_quota_wait_uses_oldest_in_window_or_one_hour(ctest_t *test) {
    posting_media_window window = {.live_utc = live, .head = 0, .count = 2};
    int64_t now = 1800000000;
    memset(live, 0, sizeof live);
    live[0] = now - 86000;
    live[1] = now - 1000;
    CHECK_EQ_U64(test, posting_media_quota_wait(99, 100, now, &window), 0);
    CHECK_EQ_U64(test, posting_media_quota_wait(100, 100, now, &window), 400);
    CHECK_EQ_U64(test, posting_media_quota_wait(101, 100, now, &window), 400);
    live[0] = now - 100;
    CHECK_EQ_U64(test, posting_media_quota_wait(100, 100, now, &window), 3600);
    window.count = 0;
    CHECK_EQ_U64(test, posting_media_quota_wait(100, 100, now, &window), 3600);
    CHECK_EQ_U64(test, posting_media_quota_wait(100, 100, now, NULL), 3600);
    window.count = 1;
    window.head = 0;
    live[0] = now - 86399;
    CHECK_EQ_U64(test, posting_media_quota_wait(100, 100, now, &window), 1);
}

static void t_width_casts_clamp_at_type_max(ctest_t *test) {
    CHECK_EQ_U64(test, posting_media_to_u8(7u), 7);
    CHECK_EQ_U64(test, posting_media_to_u8(300u), 255);
    CHECK_EQ_U64(test, posting_media_to_u16(65535u), 65535);
    CHECK_EQ_U64(test, posting_media_to_u16(70000u), 65535);
    CHECK_EQ_U64(test, posting_media_to_u32(4294967295u), 4294967295u);
    CHECK_EQ_U64(test, posting_media_to_u32((size_t)4294967296u), 4294967295u);
}

static void t_container_id_validation(ctest_t *test) {
    CHECK(test, posting_media_container_id("ctr_7-A", 7));
    CHECK(test, !posting_media_container_id("ctr 7", 5));
    CHECK(test, !posting_media_container_id("", 0));
    CHECK(test, posting_media_container_id("1234567890123456789012345678901", 31));
    CHECK(test, !posting_media_container_id("12345678901234567890123456789012", 32));
    CHECK(test, !posting_media_container_id(NULL, 1));
}

CTEST_SUITE("posting_media",
            {"carousel_add_records_slot", t_carousel_add_records_slot},
            {"carousel_add_rejects_bounds", t_carousel_add_rejects_bounds},
            {"quota_wait_uses_oldest_in_window_or_one_hour", t_quota_wait_uses_oldest_in_window_or_one_hour},
            {"width_casts_clamp_at_type_max", t_width_casts_clamp_at_type_max},
            {"container_id_validation", t_container_id_validation})
