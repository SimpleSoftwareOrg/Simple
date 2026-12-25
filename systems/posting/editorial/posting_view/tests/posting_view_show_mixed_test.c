#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

enum {
    SHOW_MIXED_PAUSED = 0,
    SHOW_MIXED_STOPPED = 1,
    SHOW_MIXED_DISABLED = 2,
    SHOW_MIXED_LIVE = 3,
    SHOW_MIXED_FAILED = 4,
    SHOW_MIXED_PAYLOAD_MAX = 65536
};

static const uint64_t show_mixed_look_conn = 13835058055282163719u;
static const int64_t show_mixed_due_post = 1800003600;
static const int64_t show_mixed_due_pub = 1800007200;

static posting_view_bench show_mixed_bench;
static char show_mixed_digits[ROWS_DIGITS_BYTES];
static rows_data show_mixed_data;
static unsigned char show_mixed_first_alone[SHOW_MIXED_PAYLOAD_MAX];
static unsigned char show_mixed_first_with[SHOW_MIXED_PAYLOAD_MAX];
static unsigned char show_mixed_second_plain[SHOW_MIXED_PAYLOAD_MAX];
static unsigned char show_mixed_second_with[SHOW_MIXED_PAYLOAD_MAX];
static uint32_t show_mixed_first_alone_len;
static uint32_t show_mixed_first_with_len;
static uint32_t show_mixed_second_plain_len;
static uint32_t show_mixed_second_with_len;

typedef struct show_mixed_post_spec {
    uint32_t slot;
    uint32_t post_num;
    uint8_t state;
    uint8_t approved;
    uint8_t reserved[2];
    int64_t due_utc;
    const char *text;
} show_mixed_post_spec;

static void show_mixed_put_entry(const show_mixed_post_spec *spec, uint16_t text_len) {
    posts_entry *entry = &posting_view_bench_posts()->entries[spec->slot];
    memset(entry, 0, sizeof *entry);
    entry->event_start_utc = POSTING_VIEW_SHOW_KIT_NOW + 10 * POSTING_VIEW_SHOW_KIT_DAY;
    entry->due_utc = spec->due_utc;
    entry->created_us = POSTING_VIEW_BENCH_BASE_US;
    entry->updated_us = POSTING_VIEW_BENCH_BASE_US;
    entry->revision = 1u;
    entry->channel = POSTING_VIEW_SHOW_KIT_CHAN;
    entry->brand = 1u;
    entry->state = spec->state;
    memcpy(entry->lang, "en", 2u);
    entry->text_bytes = text_len;
    posting_view_bench_id(entry->post_id, 0x10u, spec->post_num);
    posting_view_bench_id(entry->event_id, 0x20u, POSTING_VIEW_SHOW_KIT_EVENT);
    memcpy(posting_view_bench_posts()->texts[spec->slot], spec->text, text_len);
    (void)posts_post_content_hash(posting_view_bench_posts(), entry->post_id, entry->content_hash);
}

static void show_mixed_put_held(const show_mixed_post_spec *spec, uint16_t text_len) {
    posting_content_post *held = &posting_view_bench_content()->posts[spec->slot];
    memset(held, 0, sizeof *held);
    posting_view_bench_id(held->post_id, 0x10u, spec->post_num);
    posting_view_bench_id(held->event_id, 0x20u, POSTING_VIEW_SHOW_KIT_EVENT);
    held->used = 1u;
    held->channel = POSTING_VIEW_SHOW_KIT_CHAN;
    held->brand = 1u;
    held->state = spec->state;
    held->revision = 1u;
    held->event_start_utc = POSTING_VIEW_SHOW_KIT_NOW + 10 * POSTING_VIEW_SHOW_KIT_DAY;
    held->has_approval = spec->approved;
    memcpy(held->lang, "en", 2u);
    held->text_bytes = text_len;
    memcpy(held->text, spec->text, text_len);
}

static void show_mixed_seed_post(const show_mixed_post_spec *spec) {
    size_t raw_len = strlen(spec->text);
    uint16_t text_len = 0u;
    if (raw_len <= UINT16_MAX) memcpy(&text_len, &raw_len, sizeof text_len);
    show_mixed_put_entry(spec, text_len);
    show_mixed_put_held(spec, text_len);
    if (spec->slot + 1u > posting_view_bench_posts()->count) posting_view_bench_posts()->count = spec->slot + 1u;
}

static void show_mixed_seed_event(void) {
    posting_content_event *event = &posting_view_bench_content()->events[0];
    memset(event, 0, sizeof *event);
    posting_view_bench_id(event->event_id, 0x20u, POSTING_VIEW_SHOW_KIT_EVENT);
    event->used = 1u;
    event->has_core = 1u;
    event->has_name = 1u;
    event->brand = 1u;
    event->status = POSTING_CONTENT_STATUS_PUBLISHED;
    event->start_utc = POSTING_VIEW_SHOW_KIT_NOW + 10 * POSTING_VIEW_SHOW_KIT_DAY;
    event->end_utc = event->start_utc + 7200;
    event->name_len = 10u;
    memcpy(event->name, "Mixed Show", 10u);
    event->slug_len = 10u;
    memcpy(event->slug, "mixed-show", 10u);
}

static void show_mixed_put_content_pub(const publications_record *rec, uint8_t state, int64_t due_utc) {
    posting_content_pub *pub = &posting_view_bench_content()->pubs[0];
    memset(pub, 0, sizeof *pub);
    memcpy(pub->pub_id, rec->pub_id, EDITORIAL_ID_BYTES);
    memcpy(pub->post_id, rec->post_id, EDITORIAL_ID_BYTES);
    pub->used = 1u;
    pub->revision = 1u;
    pub->channel = POSTING_VIEW_SHOW_KIT_CHAN;
    pub->state = state;
    pub->mode = POSTING_BOOK_MODE_API;
    pub->due_utc = due_utc;
}

static void show_mixed_seed_pub(uint32_t post_num, uint8_t state, int64_t due_utc, const char *url) {
    posting_view_bench_pub_spec spec = {.num = post_num, .channel = POSTING_VIEW_SHOW_KIT_CHAN,
                                        .state = state, .stamp_us = POSTING_VIEW_BENCH_BASE_US, .url = url};
    publications_record *rec;
    posting_view_bench_pubs()->count = 0u;
    posting_view_bench_seed_pub(&spec);
    rec = &posting_view_bench_pubs()->records[0];
    rec->revision = 1u;
    rec->due_utc = due_utc;
    rec->mode = EDITORIAL_MODE_API;
    (void)publications_key(rec->post_id, rec->revision, rec->channel, rec->pub_id);
    show_mixed_put_content_pub(rec, state, due_utc);
}

static void show_mixed_halt_channel(void) {
    posting_alert_record *record = &posting_view_bench_alerts()->records[0];
    memset(record, 0, sizeof *record);
    record->active = 1u;
    record->kind = POSTING_ALERT_CHANNEL_HALTED;
    record->channel = POSTING_VIEW_SHOW_KIT_CHAN;
    record->reason = 1u;
    record->http_status = 500u;
}

static void show_mixed_apply_condition(uint32_t mode) {
    if (mode == SHOW_MIXED_PAUSED) {
        posting_stops_pause(&posting_view_bench_alerts()->stops, POSTING_VIEW_SHOW_KIT_CHAN,
                            POSTING_VIEW_BENCH_BASE_US, 900u);
    } else if (mode == SHOW_MIXED_STOPPED) {
        show_mixed_halt_channel();
    } else if (mode == SHOW_MIXED_DISABLED) {
        posting_view_bench_pubs()->channels[POSTING_VIEW_SHOW_KIT_CHAN - 1u].enabled = 0u;
    }
}

static void show_mixed_apply_pub(uint32_t mode) {
    if (mode == SHOW_MIXED_LIVE) {
        show_mixed_seed_pub(2u, EDITORIAL_PUB_LIVE_STATE, POSTING_VIEW_SHOW_KIT_NOW - 60,
                            "https://post.example.test/22");
        return;
    }
    if (mode == SHOW_MIXED_FAILED) {
        show_mixed_seed_pub(2u, EDITORIAL_PUB_FAILED_STATE, POSTING_VIEW_SHOW_KIT_NOW - 60, NULL);
        return;
    }
    show_mixed_seed_pub(2u, EDITORIAL_PUB_DUE_STATE, POSTING_VIEW_SHOW_KIT_NOW + 600, NULL);
}

static void show_mixed_reset_base(ctest_t *test, uint32_t mode) {
    CHECK(test, posting_view_show_kit_open(&show_mixed_bench));
    show_mixed_seed_event();
    show_mixed_apply_condition(mode);
}

static bool show_mixed_capture(uint32_t post_num, unsigned char *out, uint32_t *out_len) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = show_mixed_look_conn, .person = 1u, .caller = 1u},
                                               .address = {.system = 1u, .slot = 1u}},
                                      .action = POSTING_TOOL_SHOW, .outcome = 1u, .has_blob = 1u};
    ev_head head;
    const unsigned char *payload = NULL;
    posting_view_bench_id(ans.post_id, 0x10u, post_num);
    if (posting_view_bench_render(&show_mixed_bench, &ans, NULL, 0u) != EVTEST_OK) return false;
    if (!evtest_output(&show_mixed_bench.kit.bench, 0u, &head, &payload)) return false;
    if (head.kind != EDITORIAL_CALL_REPLY || head.len > SHOW_MIXED_PAYLOAD_MAX) return false;
    memcpy(out, payload, head.len);
    *out_len = head.len;
    return true;
}

static bool show_mixed_same(const unsigned char *first, uint32_t first_len,
                            const unsigned char *second, uint32_t second_len) {
    if (first_len != second_len) return false;
    return memcmp(first, second, first_len) == 0;
}

static void show_mixed_seed_pair_second(uint32_t mode, uint32_t slot, uint8_t state, uint8_t approved) {
    int64_t due_utc = mode == SHOW_MIXED_FAILED ? POSTING_VIEW_SHOW_KIT_NOW - 60 : POSTING_VIEW_SHOW_KIT_NOW + 600;
    const show_mixed_post_spec spec = {.slot = slot, .post_num = 2u, .state = state, .approved = approved,
                                       .due_utc = approved != 0u ? due_utc : 0, .text = "Second post."};
    show_mixed_seed_post(&spec);
}

static void show_mixed_check_pair(ctest_t *test, uint32_t mode, bool second_first) {
    const show_mixed_post_spec first_post = {.slot = second_first ? 1u : 0u, .post_num = 1u,
                                             .state = EDITORIAL_POST_DRAFT, .text = "First draft."};
    uint32_t second_slot = second_first ? 0u : 1u;
    show_mixed_reset_base(test, mode);
    show_mixed_seed_post(&first_post);
    CHECK(test, show_mixed_capture(1u, show_mixed_first_alone, &show_mixed_first_alone_len));
    show_mixed_seed_pair_second(mode, second_slot, EDITORIAL_POST_DRAFT, 0u);
    CHECK(test, show_mixed_capture(2u, show_mixed_second_plain, &show_mixed_second_plain_len));
    show_mixed_seed_pair_second(mode, second_slot, EDITORIAL_POST_SCHEDULED_STATE, 1u);
    show_mixed_apply_pub(mode);
    CHECK(test, show_mixed_capture(1u, show_mixed_first_with, &show_mixed_first_with_len));
    CHECK(test, show_mixed_capture(2u, show_mixed_second_with, &show_mixed_second_with_len));
    CHECK_EQ_MEM(test, show_mixed_first_with, show_mixed_first_with_len,
                 show_mixed_first_alone, show_mixed_first_alone_len);
    CHECK(test, !show_mixed_same(show_mixed_second_with, show_mixed_second_with_len,
                                 show_mixed_second_plain, show_mixed_second_plain_len));
}

static void t_show_mixed_other_post_after(ctest_t *test) {
    show_mixed_check_pair(test, SHOW_MIXED_PAUSED, false);
    show_mixed_check_pair(test, SHOW_MIXED_STOPPED, false);
    show_mixed_check_pair(test, SHOW_MIXED_DISABLED, false);
    show_mixed_check_pair(test, SHOW_MIXED_LIVE, false);
    show_mixed_check_pair(test, SHOW_MIXED_FAILED, false);
}

static void t_show_mixed_other_post_before(ctest_t *test) {
    show_mixed_check_pair(test, SHOW_MIXED_PAUSED, true);
    show_mixed_check_pair(test, SHOW_MIXED_STOPPED, true);
    show_mixed_check_pair(test, SHOW_MIXED_DISABLED, true);
    show_mixed_check_pair(test, SHOW_MIXED_LIVE, true);
    show_mixed_check_pair(test, SHOW_MIXED_FAILED, true);
}

static void show_mixed_open_row(ctest_t *test, const unsigned char *payload, uint32_t len, rows_place *place) {
    CHECK(test, len > CALL_REPLY_BYTES);
    CHECK(test, rows_data_open(&show_mixed_data, payload + CALL_REPLY_BYTES,
                               len - CALL_REPLY_BYTES, &posting_columns_show_table));
    *place = (rows_place){0};
    CHECK(test, rows_data_next(&show_mixed_data, place));
}

static void show_mixed_expect_cell(ctest_t *test, rows_place place, const char *name, const char *want) {
    core_str_t got = rows_data_text(&show_mixed_data, place, core_str_from_cstr(name), show_mixed_digits);
    if (want == NULL) {
        CHECK(test, got.ptr == NULL);
        return;
    }
    CHECK_EQ_U64(test, got.len, strlen(want));
    if (got.ptr != NULL) CHECK_EQ_MEM(test, got.ptr, got.len, want, strlen(want));
}

static void t_show_mixed_disabled_pub_enabled_chan(ctest_t *test) {
    const show_mixed_post_spec post = {.slot = 0u, .post_num = 1u, .state = EDITORIAL_POST_SCHEDULED_STATE,
                                       .approved = 1u, .due_utc = POSTING_VIEW_SHOW_KIT_NOW + 600,
                                       .text = "Disabled pub body."};
    rows_place place = {0};
    show_mixed_reset_base(test, SHOW_MIXED_DISABLED);
    show_mixed_seed_post(&post);
    show_mixed_seed_pub(1u, EDITORIAL_PUB_DUE_STATE, POSTING_VIEW_SHOW_KIT_NOW + 600, NULL);
    CHECK(test, show_mixed_capture(1u, show_mixed_first_with, &show_mixed_first_with_len));
    show_mixed_open_row(test, show_mixed_first_with, show_mixed_first_with_len, &place);
    show_mixed_expect_cell(test, place, "state", "switched_off");
    show_mixed_expect_cell(test, place, "channel_state", "disabled");
}

typedef struct show_mixed_leaves_spec {
    const char *want_leaves;
    const char *want_words;
    int64_t post_due;
    uint8_t post_state;
    uint8_t reserved[7];
} show_mixed_leaves_spec;

static void show_mixed_check_leaves(ctest_t *test, const show_mixed_leaves_spec *spec) {
    const show_mixed_post_spec post = {.slot = 0u, .post_num = 1u, .state = spec->post_state,
                                       .approved = 1u, .due_utc = spec->post_due, .text = "Time check."};
    rows_place place = {0};
    show_mixed_seed_post(&post);
    CHECK(test, show_mixed_capture(1u, show_mixed_first_with, &show_mixed_first_with_len));
    show_mixed_open_row(test, show_mixed_first_with, show_mixed_first_with_len, &place);
    show_mixed_expect_cell(test, place, "leaves", spec->want_leaves);
    show_mixed_expect_cell(test, place, "leaves_words", spec->want_words);
}

static void t_show_mixed_scheduled_no_pub(ctest_t *test) {
    const show_mixed_leaves_spec want = {.want_leaves = "1800003600",
                                         .want_words = "Friday, 15 January 2027 at 09:00",
                                         .post_due = show_mixed_due_post,
                                         .post_state = EDITORIAL_POST_SCHEDULED_STATE};
    CHECK(test, posting_view_show_kit_open(&show_mixed_bench));
    show_mixed_seed_event();
    show_mixed_check_leaves(test, &want);
    CHECK(test, posting_view_show_kit_render(&show_mixed_bench, SHOW_KIT_DRAFT_READY));
    CHECK(test, strstr(show_mixed_bench.rendered, "state: scheduled\n") != NULL);
    CHECK(test, strstr(show_mixed_bench.rendered, "proposed:") == NULL);
    CHECK(test, strstr(show_mixed_bench.rendered, "1800003600") == NULL);
}

static void t_show_mixed_scheduled_pub_times(ctest_t *test) {
    const show_mixed_leaves_spec no_pub_time = {.want_leaves = "1800003600",
                                                .want_words = "Friday, 15 January 2027 at 09:00",
                                                .post_due = show_mixed_due_post,
                                                .post_state = EDITORIAL_POST_SCHEDULED_STATE};
    const show_mixed_leaves_spec pub_wins = {.want_leaves = "1800007200",
                                             .want_words = "Friday, 15 January 2027 at 10:00",
                                             .post_due = show_mixed_due_post,
                                             .post_state = EDITORIAL_POST_SCHEDULED_STATE};
    CHECK(test, posting_view_show_kit_open(&show_mixed_bench));
    show_mixed_seed_event();
    show_mixed_seed_pub(1u, EDITORIAL_PUB_DUE_STATE, 0, NULL);
    show_mixed_check_leaves(test, &no_pub_time);
    show_mixed_seed_pub(1u, EDITORIAL_PUB_DUE_STATE, show_mixed_due_pub, NULL);
    show_mixed_check_leaves(test, &pub_wins);
}

static void t_show_mixed_approved_old_due(ctest_t *test) {
    const show_mixed_leaves_spec want = {.post_due = show_mixed_due_post,
                                         .post_state = EDITORIAL_POST_APPROVED_STATE};
    CHECK(test, posting_view_show_kit_open(&show_mixed_bench));
    show_mixed_seed_event();
    show_mixed_check_leaves(test, &want);
}

CTEST_SUITE("posting_view_show_mixed",
            {"other_post_after", t_show_mixed_other_post_after},
            {"other_post_before", t_show_mixed_other_post_before},
            {"disabled_pub_enabled_chan", t_show_mixed_disabled_pub_enabled_chan},
            {"scheduled_no_pub", t_show_mixed_scheduled_no_pub},
            {"scheduled_pub_times", t_show_mixed_scheduled_pub_times},
            {"approved_old_due", t_show_mixed_approved_old_due})
