#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/channels/chan_picture/chan_picture.h"
#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"
#include "systems/posting/system/tests/posting_composed_kit.h"

enum { SINCE_CHANNEL = 1, SINCE_DUE = POSTING_BENCH_START_UTC + 4000, SINCE_PAUSE_S = 600, SINCE_TURNS = 450, SINCE_STEP_S = 10 };

static const char SINCE_OLD[] = "https://media.example.test/poster.jpg";
static const char SINCE_OTHER[] = "https://media.example.test/poster/Two_2.jpg";
static const char SINCE_WIDE[] = "https://media.example.test/wide.jpg";
static const char SINCE_ONLINE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static bool since_composed;
static uint32_t since_answered;
static uint32_t since_sends;
static uint16_t since_status;
static uint16_t since_rights;
static uint8_t since_driver;

static bool since_holds(const rawfile_record *rec, const char *needle) {
    size_t width = strlen(needle);
    if (rec->head.kind != CHANNELS_OUTCALL_REQUEST && rec->head.kind != CHANNELS_OUTCALL_REQUEST_HEADERS) return false;
    for (size_t offset = 0; offset + width <= rec->head.len; offset++) {
        if (memcmp(rec->payload + offset, needle, width) == 0) return true;
    }
    return false;
}

static uint32_t since_count(const char *needle) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0, found = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        if (since_holds(&rec, needle)) found += 1u;
        offset += rec.size;
    }
    return found;
}

static int64_t since_time_of_last(uint16_t kind) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    int64_t found = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        if (rec.head.kind == kind) found = rec.head.time_us / 1000000;
        offset += rec.size;
    }
    return found;
}

static void since_take_date(const rawfile_record *rec, char out[POSTING_PICTURE_ASK_DATE_BYTES + 1]) {
    for (size_t end = POSTING_PICTURE_ASK_DATE_BYTES; end <= rec->head.len; end++) {
        if (memcmp(rec->payload + end - 4u, " GMT", 4u) == 0) memcpy(out, rec->payload + end - POSTING_PICTURE_ASK_DATE_BYTES, POSTING_PICTURE_ASK_DATE_BYTES);
    }
}

static void since_asked_date(char out[POSTING_PICTURE_ASK_DATE_BYTES + 1]) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    rawfile_record rec;
    memset(out, 0, POSTING_PICTURE_ASK_DATE_BYTES + 1);
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        if (since_holds(&rec, "bytes=0-0")) since_take_date(&rec, out);
        offset += rec.size;
    }
}

static void since_check_date(ctest_t *test, int64_t written_utc) {
    char date[POSTING_PICTURE_ASK_DATE_BYTES + 1] = {0}, asked[POSTING_PICTURE_ASK_DATE_BYTES + 1];
    CHECK(test, posting_picture_ask_date(written_utc - 1, date));
    since_asked_date(asked);
    CHECK_EQ_STR(test, asked, date);
}

static void since_check_asked_from(ctest_t *test, int64_t written_utc) {
    CHECK_EQ_U64(test, since_count("bytes=0-0"), 1);
    since_check_date(test, written_utc);
}

static void since_answer(ctest_t *test) {
    const e2e_answer_spec answer = {.status = since_status, .outcome = since_driver, .exchanged = since_status != 0u ? 1u : 0u};
    if (since_count("bytes=0-0") == since_answered) return;
    since_answered = since_count("bytes=0-0");
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
}

static void since_answer_send(ctest_t *test) {
    const e2e_answer_spec online = {.status = 200u, .exchanged = 1u, .body = SINCE_ONLINE};
    if (since_count("\"photo\":") == since_sends) return;
    since_sends = since_count("\"photo\":");
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &online), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3u);
}

static void since_run(ctest_t *test) {
    for (uint32_t turn = 0; turn < SINCE_TURNS; turn++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, SINCE_STEP_S), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 0u), EVSTEP_DONE);
        since_answer(test);
        since_answer_send(test);
    }
}

static void since_wait(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, SINCE_PAUSE_S), EVSTEP_DONE);
}

static int64_t since_open(ctest_t *test, bool is_composed) {
    since_composed = is_composed;
    since_answered = 0;
    since_sends = 0;
    since_status = 304u;
    since_driver = 0;
    approval_kit_open(test, SINCE_CHANNEL, EDITORIAL_CHAN_ASKS_PICTURE | since_rights);
    if (is_composed) {
        composed_kit_draft(test, SINCE_CHANNEL);
        CHECK_EQ_I64(test, composed_kit_picture(SINCE_OLD), EVSTEP_DONE);
    } else {
        approval_kit_draft(test, SINCE_CHANNEL);
    }
    return since_time_of_last(EDITORIAL_POST_DRAFTED);
}

static void since_list(ctest_t *test, const char *own, const char *wide) {
    const e2e_image_spec rows[2] = {{"poster", own}, {"wide", wide}};
    pictures_kit_list *list;
    if (!since_composed) {
        CHECK_EQ_I64(test, e2e_seed_event_images(approval_kit_bench(), APPROVAL_KIT_EVENT, rows, wide == NULL ? 1u : 2u),
                     EVSTEP_DONE);
        return;
    }
    CHECK_EQ_I64(test, composed_kit_picture(own), EVSTEP_DONE);
    if (wide == NULL) return;
    list = composed_kit_last();
    pictures_kit_add(list, "wide", wide);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_POST_IMAGES_SET, list->bytes, list->len), EVSTEP_DONE);
}

static void since_story_unused_after_the_yes(ctest_t *test, bool is_composed) {
    const int64_t written = since_open(test, is_composed);
    since_wait(test);
    composed_kit_schedule(test, SINCE_DUE);
    since_wait(test);
    since_wait(test);
    since_list(test, SINCE_OLD, SINCE_WIDE);
    since_run(test);
    since_check_asked_from(test, written);
}

static void since_story_there_and_back(ctest_t *test, bool is_composed) {
    (void)since_open(test, is_composed);
    since_wait(test);
    composed_kit_schedule(test, SINCE_DUE);
    since_wait(test);
    since_list(test, SINCE_OTHER, NULL);
    e2e_drain_editorial(approval_kit_bench(), 1u);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
    since_wait(test);
    since_list(test, SINCE_OLD, NULL);
    since_run(test);
    CHECK_EQ_U64(test, since_count("bytes=0-0"), 0);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void since_approve_what_was_shown(ctest_t *test, const char *shown) {
    char more[96];
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", shown);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_APPROVE, more));
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)SINCE_DUE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
}

static void since_story_shown_then_approved(ctest_t *test, bool is_composed) {
    static const char label[] = "content_hash: ";
    char shown[65] = {0};
    const int64_t written = since_open(test, is_composed);
    const char *found;
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    memcpy(shown, found + sizeof label - 1u, 64u);
    since_wait(test);
    since_wait(test);
    since_list(test, SINCE_OLD, SINCE_WIDE);
    since_wait(test);
    since_approve_what_was_shown(test, shown);
    since_run(test);
    since_check_asked_from(test, written);
}

static void since_story_a_new_yes(ctest_t *test, bool is_composed) {
    int64_t written;
    (void)since_open(test, is_composed);
    CHECK(test, approval_kit_approve(test));
    since_wait(test);
    since_list(test, SINCE_OTHER, NULL);
    since_wait(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\""));
    written = since_time_of_last(EDITORIAL_POST_DRAFTED);
    since_wait(test);
    composed_kit_schedule(test, SINCE_DUE);
    since_run(test);
    since_check_asked_from(test, written);
}

static void since_story_restart(ctest_t *test, bool is_composed) {
    const int64_t written = since_open(test, is_composed);
    since_wait(test);
    composed_kit_schedule(test, SINCE_DUE);
    since_list(test, SINCE_OLD, SINCE_WIDE);
    approval_kit_restart(test);
    since_run(test);
    since_check_asked_from(test, written);
}

static void since_story_correction_asks_nothing(ctest_t *test, bool is_composed) {
    since_rights = EDITORIAL_CHAN_CAN_EDIT;
    (void)since_open(test, is_composed);
    since_rights = 0;
    composed_kit_schedule(test, SINCE_DUE);
    since_run(test);
    since_wait(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\""));
    since_wait(test);
    CHECK(test, approval_kit_approve(test));
    since_run(test);
    CHECK_EQ_U64(test, since_count("bytes=0-0"), 1);
    CHECK(test, since_count("Come and sing") > 0u);
}

static void since_story_too_large(ctest_t *test, bool is_composed) {
    (void)since_open(test, is_composed);
    since_status = 0;
    since_driver = CHAN_PICTURE_DRIVER_TOO_LARGE;
    composed_kit_schedule(test, SINCE_DUE);
    since_run(test);
    CHECK_EQ_U64(test, since_count("bytes=0-0"), CHAN_SYNC_PICTURE_TRIES);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("the picture store gave no answer"));
}

static void since_story_prefix(ctest_t *test, const char *base, const char *stored, const char *asked) {
    (void)since_open(test, false);
    CHECK_EQ_I64(test, e2e_set_image_base(approval_kit_bench(), base), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_image_prefix(approval_kit_bench(), SINCE_CHANNEL, "jpeg/*.jpeg"), EVSTEP_DONE);
    since_list(test, stored, NULL);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\""));
    composed_kit_schedule(test, SINCE_DUE);
    since_run(test);
    CHECK_EQ_U64(test, since_count("bytes=0-0"), 1);
    CHECK(test, since_count(asked) > 0u);
}

static void t_since_prefix_base_without_path(ctest_t *test) {
    since_story_prefix(test, "https://media.example.test/", "https://media.example.test/poster.png", "/jpeg/poster.png.jpeg");
}

static void t_since_prefix_base_with_path(ctest_t *test) {
    since_story_prefix(test, "https://media.example.test/club", "https://media.example.test/club/poster.png",
                       "/club/jpeg/poster.png.jpeg");
}

static const char *since_next_body(uint32_t call) {
    static const char *const bodies[6] = {"{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}",
                                          "{\"id\":\"item_1\"}", "{\"id\":\"item_2\"}", "{\"id\":\"item_3\"}",
                                          "{\"id\":\"ctr_car\"}", "{\"id\":\"med_car\"}"};
    return bodies[call < 6u ? call : 5u];
}

static void since_answer_call(ctest_t *test, uint64_t *last_go, uint32_t *calls) {
    const uint64_t go = e2e_latest_go_seq(approval_kit_bench(), 0);
    e2e_answer_spec answer = {.status = 200u, .exchanged = 1u};
    if (go == *last_go) return;
    *last_go = go;
    if (since_count("bytes=0-0") != since_answered) {
        since_answer(test);
        return;
    }
    answer.body = since_next_body(*calls);
    *calls += 1u;
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
}

static void t_since_three_pictures_go_once(ctest_t *test) {
    uint64_t last_go = 0;
    uint32_t calls = 0;
    since_answered = 0;
    since_status = 304u;
    since_driver = 0;
    approval_kit_open(test, 5u, 1u | 2u | 8u | 32u | EDITORIAL_CHAN_ASKS_PICTURE);
    approval_kit_draft_pictures(test, 5u, 3u);
    composed_kit_schedule(test, SINCE_DUE);
    for (uint32_t turn = 0; turn < SINCE_TURNS; turn++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, SINCE_STEP_S), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 0u), EVSTEP_DONE);
        since_answer_call(test, &last_go, &calls);
        e2e_drain_editorial(approval_kit_bench(), 1u);
    }
    CHECK_EQ_U64(test, since_count("bytes=0-0"), 3);
    CHECK_EQ_U64(test, calls, 6);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void t_since_unused_after_calendar(ctest_t *test) {
    since_story_unused_after_the_yes(test, false);
}

static void t_since_unused_after_composed(ctest_t *test) {
    since_story_unused_after_the_yes(test, true);
}

static void t_since_back_calendar(ctest_t *test) {
    since_story_there_and_back(test, false);
}

static void t_since_back_composed(ctest_t *test) {
    since_story_there_and_back(test, true);
}

static void t_since_shown_calendar(ctest_t *test) {
    since_story_shown_then_approved(test, false);
}

static void t_since_shown_composed(ctest_t *test) {
    since_story_shown_then_approved(test, true);
}

static void t_since_new_yes_calendar(ctest_t *test) {
    since_story_a_new_yes(test, false);
}

static void t_since_new_yes_composed(ctest_t *test) {
    since_story_a_new_yes(test, true);
}

static void t_since_restart_calendar(ctest_t *test) {
    since_story_restart(test, false);
}

static void t_since_restart_composed(ctest_t *test) {
    since_story_restart(test, true);
}

static void t_since_correction_calendar(ctest_t *test) {
    since_story_correction_asks_nothing(test, false);
}

static void t_since_correction_composed(ctest_t *test) {
    since_story_correction_asks_nothing(test, true);
}

static void t_since_too_large_five_times(ctest_t *test) {
    since_story_too_large(test, false);
}

CTEST_SUITE("posting_picture_since_system",
            {"unused_after_calendar", t_since_unused_after_calendar},
            {"unused_after_composed", t_since_unused_after_composed},
            {"back_calendar", t_since_back_calendar},
            {"back_composed", t_since_back_composed},
            {"shown_calendar", t_since_shown_calendar},
            {"shown_composed", t_since_shown_composed},
            {"new_yes_calendar", t_since_new_yes_calendar},
            {"new_yes_composed", t_since_new_yes_composed},
            {"restart_calendar", t_since_restart_calendar},
            {"restart_composed", t_since_restart_composed},
            {"correction_calendar", t_since_correction_calendar},
            {"correction_composed", t_since_correction_composed},
            {"too_large_five_times", t_since_too_large_five_times},
            {"three_pictures_go_once", t_since_three_pictures_go_once},
            {"prefix_base_without_path", t_since_prefix_base_without_path},
            {"prefix_base_with_path", t_since_prefix_base_with_path})
