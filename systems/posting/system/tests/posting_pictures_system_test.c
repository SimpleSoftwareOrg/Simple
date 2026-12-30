#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"
#include "systems/posting/system/tests/posting_composed_kit.h"

enum { PICTURES_TELEGRAM = 1, PICTURES_VIBER = 2, PICTURES_DUE = POSTING_BENCH_START_UTC + 1000, PICTURES_SPARE_BYTE = 27 };

static const char PICTURES_OLD[] = "https://media.example.test/poster/One_1.jpg?size=2&v=3";
static const char PICTURES_NEW[] = "https://media.example.test/poster/Two_2.jpg?size=2&v=3";
static const char PICTURES_OUTSIDE[] = "https://media.example.test.other.invalid/one.jpg";
static const char PICTURES_NEW_TEXT[] = ",\"text\":\"Come and dance\"";
static const char PICTURES_LIVE_BODY[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static posting_pictures_book pictures_sys_book;
static posts_entry pictures_sys_entry;

static bool pictures_sys_holds(const rawfile_record *rec, const char *needle) {
    size_t width = strlen(needle);
    if (rec->head.kind != CHANNELS_OUTCALL_REQUEST && rec->head.kind != CHANNELS_OUTCALL_REQUEST_HEADERS) return false;
    for (size_t offset = 0; offset + width <= rec->head.len; offset++) {
        if (memcmp(rec->payload + offset, needle, width) == 0) return true;
    }
    return false;
}

static uint32_t pictures_sys_sent(const char *needle) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    uint32_t found = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        if (pictures_sys_holds(&rec, needle)) found += 1u;
        offset += rec.size;
    }
    return found;
}

static void pictures_sys_open(ctest_t *test, uint8_t channel, const char *address) {
    approval_kit_open(test, channel, 0);
    composed_kit_draft(test, channel);
    CHECK_EQ_I64(test, composed_kit_picture(address), EVSTEP_DONE);
}

static void pictures_sys_ready(ctest_t *test, uint8_t channel) {
    pictures_sys_open(test, channel, PICTURES_OLD);
    composed_kit_schedule(test, PICTURES_DUE);
}

static void pictures_sys_shows(ctest_t *test, const char *line) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(line));
}

static void pictures_sys_one_request(ctest_t *test, uint8_t channel) {
    pictures_sys_ready(test, channel);
    pictures_sys_shows(test, "image: poster https://media.example.test/poster/One_1.jpg?size=2&v=3\n");
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK_EQ_U64(test, pictures_sys_sent("\"https://media.example.test/poster/One_1.jpg?size=2&v=3\""), 1);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_pictures_system_telegram_sends_the_stored_address(ctest_t *test) {
    pictures_sys_one_request(test, PICTURES_TELEGRAM);
    CHECK_EQ_U64(test, pictures_sys_sent("\"photo\":"), 1);
}

static void t_pictures_system_viber_sends_the_stored_address(ctest_t *test) {
    pictures_sys_one_request(test, PICTURES_VIBER);
    CHECK_EQ_U64(test, pictures_sys_sent("\"picture\""), 1);
}

static void pictures_sys_nothing_goes(ctest_t *test) {
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void pictures_sys_approve_again(ctest_t *test, const char *address) {
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, PICTURES_NEW_TEXT));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"due_utc\":1800900000"));
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 900000), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK_EQ_U64(test, pictures_sys_sent(address), 1);
}

static void t_pictures_system_replaced_picture_needs_a_new_approval(ctest_t *test) {
    for (uint8_t channel = PICTURES_TELEGRAM; channel <= PICTURES_VIBER; channel++) {
        pictures_sys_ready(test, channel);
        CHECK_EQ_I64(test, composed_kit_picture(PICTURES_NEW), EVSTEP_DONE);
        CHECK_EQ_U64(test, posting_bench_count_kind(approval_kit_bench(), EDITORIAL_POST_STALE), 1);
        pictures_sys_nothing_goes(test);
        pictures_sys_approve_again(test, PICTURES_NEW);
        CHECK_EQ_U64(test, 0, pictures_sys_sent(PICTURES_OLD));
        CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_STALE), 1);
    }
}

static void t_pictures_system_put_back_still_needs_a_new_approval(ctest_t *test) {
    pictures_sys_ready(test, PICTURES_TELEGRAM);
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_NEW), EVSTEP_DONE);
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_OLD), EVSTEP_DONE);
    pictures_sys_nothing_goes(test);
}

static void t_pictures_system_same_after_a_restart(ctest_t *test) {
    pictures_sys_ready(test, PICTURES_TELEGRAM);
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_NEW), EVSTEP_DONE);
    approval_kit_restart(test);
    pictures_sys_nothing_goes(test);
    approval_kit_restart(test);
    pictures_sys_approve_again(test, PICTURES_NEW);
}

static void t_pictures_system_replay_gives_the_same_state(ctest_t *test) {
    const posting_bench *bench = approval_kit_bench();
    pictures_sys_ready(test, PICTURES_TELEGRAM);
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_NEW), EVSTEP_DONE);
    pictures_sys_book = posting_bench_posts(bench)->pictures;
    pictures_sys_entry = *approval_kit_post();
    CHECK_EQ_I64(test, memcmp(&pictures_sys_book, &posting_bench_content(bench)->pictures, sizeof pictures_sys_book), 0);
    approval_kit_restart(test);
    CHECK_EQ_I64(test, memcmp(&pictures_sys_book, &posting_bench_posts(bench)->pictures, sizeof pictures_sys_book), 0);
    CHECK_EQ_I64(test, memcmp(&pictures_sys_book, &posting_bench_content(bench)->pictures, sizeof pictures_sys_book), 0);
    CHECK_EQ_I64(test, memcmp(&pictures_sys_entry, approval_kit_post(), sizeof pictures_sys_entry), 0);
}

static void t_pictures_system_replaced_between_due_and_call(ctest_t *test) {
    pictures_sys_ready(test, PICTURES_TELEGRAM);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1000), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 1);
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_NEW), EVSTEP_DONE);
    pictures_sys_nothing_goes(test);
}

static void t_pictures_system_draft_shows_a_new_hash(ctest_t *test) {
    pictures_sys_open(test, PICTURES_TELEGRAM, PICTURES_OLD);
    pictures_sys_entry = *approval_kit_post();
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_NEW), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_DRAFT);
    CHECK(test, memcmp(pictures_sys_entry.content_hash, approval_kit_post()->content_hash, 32) != 0);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_STALE), 0);
}

static void t_pictures_system_old_hash_cannot_approve_the_new_picture(ctest_t *test) {
    char more[128];
    char hash[65] = {0};
    const char *found;
    pictures_sys_open(test, PICTURES_TELEGRAM, PICTURES_OLD);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), "content_hash: ");
    CHECK(test, found != NULL);
    if (found == NULL) return;
    memcpy(hash, found + 14, 64);
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_NEW), EVSTEP_DONE);
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%s\"", hash);
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_APPROVE, more));
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_DRAFT);
}

static void t_pictures_system_approved_turns_stale_and_the_same_picture_does_not(ctest_t *test) {
    pictures_sys_open(test, PICTURES_TELEGRAM, PICTURES_OLD);
    CHECK(test, approval_kit_approve(test));
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_OLD), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_APPROVED_STATE);
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_NEW), EVSTEP_DONE);
    pictures_sys_nothing_goes(test);
    pictures_sys_shows(test, "image: poster https://media.example.test/poster/Two_2.jpg?size=2&v=3\n");
    CHECK(test, approval_kit_says("not sent: a picture, the event's title or its end is no longer the approved one."));
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_OLD), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_STALE), 1);
}

static void t_pictures_system_removed_picture_stops_the_post(ctest_t *test) {
    pictures_sys_ready(test, PICTURES_TELEGRAM);
    CHECK_EQ_I64(test, composed_kit_picture(NULL), EVSTEP_DONE);
    pictures_sys_shows(test, "image: poster (will not be sent: no picture of this name is stored)\n");
    pictures_sys_nothing_goes(test);
}

static void pictures_sys_closed(ctest_t *test, uint16_t tool, uint8_t state) {
    pictures_sys_open(test, PICTURES_TELEGRAM, PICTURES_OLD);
    CHECK(test, approval_kit_post_tool(test, tool, ""));
    CHECK_EQ_U64(test, approval_kit_post()->state, state);
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_NEW), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_post()->state, state);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_STALE), 0);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void t_pictures_system_rejected_and_withdrawn_stay(ctest_t *test) {
    pictures_sys_closed(test, POSTING_TOOL_REJECT, EDITORIAL_POST_REJECTED_STATE);
    pictures_sys_closed(test, POSTING_TOOL_WITHDRAW, EDITORIAL_POST_WITHDRAWN_STATE);
}

static void t_pictures_system_live_post_is_left_alone(ctest_t *test) {
    pictures_sys_ready(test, PICTURES_TELEGRAM);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, PICTURES_LIVE_BODY);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
    CHECK_EQ_U64(test, approval_kit_post()->is_live, 1);
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_NEW), EVSTEP_DONE);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_STALE), 0);
}

static void t_pictures_system_in_the_air_goes_once_with_the_approved_address(ctest_t *test) {
    pictures_sys_ready(test, PICTURES_TELEGRAM);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK_EQ_I64(test, composed_kit_picture(PICTURES_NEW), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
    approval_kit_answer(test, PICTURES_LIVE_BODY);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
    CHECK_EQ_U64(test, 0, pictures_sys_sent(PICTURES_NEW));
}

static void t_pictures_system_outside_the_base_is_never_sent(ctest_t *test) {
    for (uint8_t channel = PICTURES_TELEGRAM; channel <= PICTURES_VIBER; channel++) {
        pictures_sys_open(test, channel, PICTURES_OUTSIDE);
        CHECK_EQ_U64(test, posting_bench_posts(approval_kit_bench())->pictures.rows[0].count, 1);
        pictures_sys_shows(test, "image: poster (will not be sent: its address is outside the picture folder)\n");
        CHECK(test, !approval_kit_approve(test));
        CHECK(test, approval_kit_says("Not approved: a picture has no address under the picture base"));
        CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"due_utc\":1800000500"));
        for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
    }
}

static void pictures_sys_refused(ctest_t *test, size_t offset, uint8_t value) {
    posting_bench *bench = approval_kit_bench();
    uint32_t used = bench->area.used;
    composed_kit_last()->bytes[offset] ^= value;
    CHECK(test, posting_bench_step(bench, EDITORIAL_POST_IMAGES_SET, composed_kit_last()->bytes, composed_kit_last()->len) !=
                    EVSTEP_DONE);
    CHECK(test, posting_bench_routed(bench, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, composed_kit_last()->bytes,
                                     composed_kit_last()->len) != EVSTEP_DONE);
    CHECK_EQ_U64(test, bench->area.used, used);
    composed_kit_last()->bytes[offset] ^= value;
}

static void t_pictures_system_spare_bytes_never_reach_the_log(ctest_t *test) {
    pictures_sys_open(test, PICTURES_TELEGRAM, PICTURES_OLD);
    for (uint32_t bit = 0; bit < 8; bit++) pictures_sys_refused(test, PICTURES_SPARE_BYTE, (uint8_t)(1u << bit));
    pictures_sys_refused(test, PICTURES_SPARE_BYTE + 3, 1);
    pictures_sys_refused(test, PICTURES_SPARE_BYTE + 4, 1);
    pictures_sys_refused(test, 18, 1);
    pictures_sys_refused(test, 23, 1);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_POST_IMAGES_SET, composed_kit_last()->bytes,
                                          composed_kit_last()->len), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                            composed_kit_last()->bytes, composed_kit_last()->len), EVSTEP_DONE);
}

static void t_pictures_system_five_rows_never_reach_the_log(ctest_t *test) {
    posting_bench *bench = approval_kit_bench();
    uint32_t used;
    pictures_sys_open(test, PICTURES_TELEGRAM, PICTURES_OLD);
    for (uint32_t row = 1; row < 4; row++) pictures_kit_add(composed_kit_last(), "wide", PICTURES_NEW);
    CHECK_EQ_I64(test, posting_bench_step(bench, EDITORIAL_POST_IMAGES_SET, composed_kit_last()->bytes, composed_kit_last()->len),
                 EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_posts(bench)->pictures.rows[0].count, 4);
    pictures_kit_add(composed_kit_last(), "wide", PICTURES_NEW);
    used = bench->area.used;
    CHECK(test, posting_bench_step(bench, EDITORIAL_POST_IMAGES_SET, composed_kit_last()->bytes, composed_kit_last()->len) !=
                    EVSTEP_DONE);
    CHECK_EQ_U64(test, bench->area.used, used);
}

CTEST_SUITE("posting_pictures_system",
            {"telegram_sends_the_stored_address", t_pictures_system_telegram_sends_the_stored_address},
            {"viber_sends_the_stored_address", t_pictures_system_viber_sends_the_stored_address},
            {"replaced_picture_needs_a_new_approval", t_pictures_system_replaced_picture_needs_a_new_approval},
            {"put_back_still_needs_a_new_approval", t_pictures_system_put_back_still_needs_a_new_approval},
            {"same_after_a_restart", t_pictures_system_same_after_a_restart},
            {"replay_gives_the_same_state", t_pictures_system_replay_gives_the_same_state},
            {"replaced_between_due_and_call", t_pictures_system_replaced_between_due_and_call},
            {"draft_shows_a_new_hash", t_pictures_system_draft_shows_a_new_hash},
            {"old_hash_cannot_approve_the_new_picture", t_pictures_system_old_hash_cannot_approve_the_new_picture},
            {"approved_turns_stale_and_the_same_picture_does_not",
             t_pictures_system_approved_turns_stale_and_the_same_picture_does_not},
            {"removed_picture_stops_the_post", t_pictures_system_removed_picture_stops_the_post},
            {"rejected_and_withdrawn_stay", t_pictures_system_rejected_and_withdrawn_stay},
            {"live_post_is_left_alone", t_pictures_system_live_post_is_left_alone},
            {"in_the_air_goes_once_with_the_approved_address",
             t_pictures_system_in_the_air_goes_once_with_the_approved_address},
            {"outside_the_base_is_never_sent", t_pictures_system_outside_the_base_is_never_sent},
            {"spare_bytes_never_reach_the_log", t_pictures_system_spare_bytes_never_reach_the_log},
            {"five_rows_never_reach_the_log", t_pictures_system_five_rows_never_reach_the_log})
