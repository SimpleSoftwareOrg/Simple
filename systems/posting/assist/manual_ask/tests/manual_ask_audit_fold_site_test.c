#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual_ask/tests/manual_ask_bench.h"

static manual_ask_state manual_ask_audit_fold_site_state;
static manual_ask_state manual_ask_audit_fold_site_saved;
static unsigned char manual_ask_audit_fold_site_buf[256];

static void manual_ask_audit_fold_site_reset(void) {
    manual_ask_init(&manual_ask_audit_fold_site_state);
}

static void manual_ask_audit_fold_site_save(void) {
    memcpy(&manual_ask_audit_fold_site_saved, &manual_ask_audit_fold_site_state,
           sizeof manual_ask_audit_fold_site_state);
}

static bool manual_ask_audit_fold_site_same(void) {
    return memcmp(&manual_ask_audit_fold_site_saved, &manual_ask_audit_fold_site_state,
                  sizeof manual_ask_audit_fold_site_state) == 0;
}

static bool manual_ask_audit_fold_site_unapplied_bumped(void) {
    uint32_t before = manual_ask_audit_fold_site_saved.unapplied;
    uint32_t after = manual_ask_audit_fold_site_state.unapplied;
    bool same;
    if (after != before + 1u) return false;
    manual_ask_audit_fold_site_state.unapplied = before;
    same = manual_ask_audit_fold_site_same();
    manual_ask_audit_fold_site_state.unapplied = after;
    return same;
}

static void manual_ask_audit_fold_site_expect_drop(ctest_t *test, const ev_head *head, const void *payload) {
    manual_ask_audit_fold_site_save();
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_site_state, head, payload));
    CHECK(test, manual_ask_audit_fold_site_unapplied_bumped());
}

static void manual_ask_audit_fold_site_expect_shape_refused(ctest_t *test, const ev_head *head,
                                                            const void *payload) {
    manual_ask_audit_fold_site_save();
    CHECK(test, !manual_ask_fold(&manual_ask_audit_fold_site_state, head, payload));
    CHECK(test, manual_ask_audit_fold_site_unapplied_bumped());
}

static void manual_ask_audit_fold_site_channel_set_case(ctest_t *test, uint8_t channel, uint8_t name_bytes,
                                                        uint32_t tail_len) {
    editorial_channel_set item = {.channel = channel, .name_bytes = name_bytes};
    ev_head head = {.kind = EDITORIAL_CHANNEL_SET, .len = (uint32_t)sizeof item + tail_len, .time_us = 100};
    memcpy(manual_ask_audit_fold_site_buf, &item, sizeof item);
    if (tail_len > 0u) memset(manual_ask_audit_fold_site_buf + sizeof item, 'a', tail_len);
    manual_ask_audit_fold_site_reset();
    manual_ask_audit_fold_site_expect_drop(test, &head, manual_ask_audit_fold_site_buf);
}

static void t_manual_ask_audit_fold_channel_set_bad_len_refused(ctest_t *test) {
    editorial_channel_set item = {.channel = 6u, .name_bytes = 4u};
    ev_head head = {.kind = EDITORIAL_CHANNEL_SET, .len = sizeof item - 1u, .time_us = 100};
    manual_ask_audit_fold_site_reset();
    memset(manual_ask_audit_fold_site_buf, 'a', sizeof manual_ask_audit_fold_site_buf);
    memcpy(manual_ask_audit_fold_site_buf, &item, sizeof item);
    manual_ask_audit_fold_site_expect_shape_refused(test, &head, manual_ask_audit_fold_site_buf);
    head.len = sizeof item + MANUAL_ASK_SITE_NAME_MAX + 1u;
    manual_ask_audit_fold_site_expect_shape_refused(test, &head, manual_ask_audit_fold_site_buf);
}

static void t_manual_ask_audit_fold_channel_desc_bad_len_refused(ctest_t *test) {
    editorial_channel_desc item = {.channel = 6u, .name_bytes = 4u};
    ev_head head = {.kind = EDITORIAL_CHANNEL_DESC, .len = sizeof item - 1u, .time_us = 100};
    manual_ask_audit_fold_site_reset();
    memset(manual_ask_audit_fold_site_buf, 'a', sizeof manual_ask_audit_fold_site_buf);
    memcpy(manual_ask_audit_fold_site_buf, &item, sizeof item);
    manual_ask_audit_fold_site_expect_shape_refused(test, &head, manual_ask_audit_fold_site_buf);
    head.len = sizeof item + MANUAL_ASK_SITE_NAME_MAX + 1u;
    manual_ask_audit_fold_site_expect_shape_refused(test, &head, manual_ask_audit_fold_site_buf);
}

static void t_manual_ask_audit_fold_channel_set_channel_0_dropped(ctest_t *test) {
    manual_ask_audit_fold_site_channel_set_case(test, 0u, 4u, 4u);
}

static void t_manual_ask_audit_fold_channel_set_channel_17_dropped(ctest_t *test) {
    manual_ask_audit_fold_site_channel_set_case(test, 17u, 4u, 4u);
}

static void t_manual_ask_audit_fold_channel_set_name_bytes_0_dropped(ctest_t *test) {
    manual_ask_audit_fold_site_channel_set_case(test, 6u, 0u, 0u);
}

static void t_manual_ask_audit_fold_channel_set_name_bytes_33_dropped(ctest_t *test) {
    manual_ask_audit_fold_site_channel_set_case(test, 6u, 33u, 32u);
}

static void t_manual_ask_audit_fold_channel_set_tail_mismatch_dropped(ctest_t *test) {
    manual_ask_audit_fold_site_channel_set_case(test, 6u, 3u, 2u);
}

static void t_manual_ask_audit_fold_channel_desc_channel_0_dropped(ctest_t *test) {
    editorial_channel_desc item = {.channel = 0u, .name_bytes = 4u};
    ev_head head = {.kind = EDITORIAL_CHANNEL_DESC, .len = (uint32_t)sizeof item + 4u, .time_us = 100};
    manual_ask_audit_fold_site_reset();
    memcpy(manual_ask_audit_fold_site_buf, &item, sizeof item);
    memset(manual_ask_audit_fold_site_buf + sizeof item, 'a', 4u);
    manual_ask_audit_fold_site_expect_drop(test, &head, manual_ask_audit_fold_site_buf);
}

static void t_manual_ask_audit_fold_channel_set_names_stored(ctest_t *test) {
    editorial_channel_set item = {.channel = 16u, .name_bytes = 32u};
    ev_head head = {.kind = EDITORIAL_CHANNEL_SET, .len = (uint32_t)sizeof item + 32u, .time_us = 100};
    const manual_ask_site *site = &manual_ask_audit_fold_site_state.sites[15];
    manual_ask_audit_fold_site_reset();
    memcpy(manual_ask_audit_fold_site_buf, &item, sizeof item);
    memset(manual_ask_audit_fold_site_buf + sizeof item, 'b', 32u);
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_site_state, &head, manual_ask_audit_fold_site_buf));
    CHECK_EQ_U64(test, manual_ask_unapplied_count(&manual_ask_audit_fold_site_state), 0u);
    CHECK_EQ_U64(test, site->used, 1u);
    CHECK_EQ_U64(test, site->len, 32u);
    CHECK_EQ_MEM(test, site->name, site->len, "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", 32u);
}

static void t_manual_ask_audit_fold_channel_desc_stores_site(ctest_t *test) {
    editorial_channel_desc item = {.channel = 1u, .name_bytes = 3u};
    ev_head head = {.kind = EDITORIAL_CHANNEL_DESC, .len = (uint32_t)sizeof item + 3u, .time_us = 100};
    const manual_ask_site *site = &manual_ask_audit_fold_site_state.sites[0];
    manual_ask_audit_fold_site_reset();
    memcpy(manual_ask_audit_fold_site_buf, &item, sizeof item);
    memcpy(manual_ask_audit_fold_site_buf + sizeof item, "map", 3u);
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_site_state, &head, manual_ask_audit_fold_site_buf));
    CHECK_EQ_U64(test, site->used, 1u);
    CHECK_EQ_U64(test, site->len, 3u);
    CHECK_EQ_MEM(test, site->name, site->len, "map", 3u);
}

static void t_manual_ask_audit_fold_limits_come_from_desc_and_stay_on_set(ctest_t *test) {
    editorial_channel_desc desc = {.channel = 1u, .name_bytes = 3u, .title_max_chars = 80u, .text_max_chars = 70000u};
    editorial_channel_set set = {.channel = 1u, .name_bytes = 4u};
    ev_head head = {.kind = EDITORIAL_CHANNEL_DESC, .len = (uint32_t)sizeof desc + 3u, .time_us = 100};
    const manual_ask_site *site = &manual_ask_audit_fold_site_state.sites[0];
    manual_ask_audit_fold_site_reset();
    memcpy(manual_ask_audit_fold_site_buf, &desc, sizeof desc);
    memcpy(manual_ask_audit_fold_site_buf + sizeof desc, "map", 3u);
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_site_state, &head, manual_ask_audit_fold_site_buf));
    head = (ev_head){.kind = EDITORIAL_CHANNEL_SET, .len = (uint32_t)sizeof set + 4u, .time_us = 200};
    memcpy(manual_ask_audit_fold_site_buf, &set, sizeof set);
    memcpy(manual_ask_audit_fold_site_buf + sizeof set, "maps", 4u);
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_site_state, &head, manual_ask_audit_fold_site_buf));
    CHECK_EQ_MEM(test, site->name, site->len, "maps", 4u);
    CHECK_EQ_U64(test, site->title_max_chars, 80u);
    CHECK_EQ_U64(test, site->text_max_chars, 70000u);
}

CTEST_SUITE("manual_ask_audit_fold_site",
            {"limits_come_from_desc_and_stay_on_set", t_manual_ask_audit_fold_limits_come_from_desc_and_stay_on_set},
            {"channel_set_bad_len_refused", t_manual_ask_audit_fold_channel_set_bad_len_refused},
            {"channel_desc_bad_len_refused", t_manual_ask_audit_fold_channel_desc_bad_len_refused},
            {"channel_set_channel_0_dropped", t_manual_ask_audit_fold_channel_set_channel_0_dropped},
            {"channel_set_channel_17_dropped", t_manual_ask_audit_fold_channel_set_channel_17_dropped},
            {"channel_set_name_bytes_0_dropped", t_manual_ask_audit_fold_channel_set_name_bytes_0_dropped},
            {"channel_set_name_bytes_33_dropped", t_manual_ask_audit_fold_channel_set_name_bytes_33_dropped},
            {"channel_set_tail_mismatch_dropped", t_manual_ask_audit_fold_channel_set_tail_mismatch_dropped},
            {"channel_desc_channel_0_dropped", t_manual_ask_audit_fold_channel_desc_channel_0_dropped},
            {"channel_set_names_stored", t_manual_ask_audit_fold_channel_set_names_stored},
            {"channel_desc_stores_site", t_manual_ask_audit_fold_channel_desc_stores_site})
