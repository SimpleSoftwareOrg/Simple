#include <stdio.h>
#include <string.h>

#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"
#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/tests/posting_since_kit.h"

static const char SINCE_ONLINE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static bool since_composed;
static uint32_t since_answered;
static uint32_t since_sends;
static uint16_t since_status;
static uint16_t since_rights;
static uint8_t since_driver;

void since_reset(void) {
    since_answered = 0;
    since_sends = 0;
    since_status = 304u;
    since_driver = 0;
}

static bool since_holds(const rawfile_record *rec, const char *needle) {
    size_t width = strlen(needle);
    if (rec->head.kind != CHANNELS_OUTCALL_REQUEST && rec->head.kind != CHANNELS_OUTCALL_REQUEST_HEADERS) return false;
    for (size_t offset = 0; offset + width <= rec->head.len; offset++) {
        if (memcmp(rec->payload + offset, needle, width) == 0) return true;
    }
    return false;
}

uint32_t since_count(const char *needle) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0, found = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        if (since_holds(&rec, needle)) found += 1u;
        offset += rec.size;
    }
    return found;
}

int64_t since_time_of_last(uint16_t kind) {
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

void since_check_asked_from(ctest_t *test, int64_t written_utc) {
    char date[POSTING_PICTURE_ASK_DATE_BYTES + 1] = {0}, asked[POSTING_PICTURE_ASK_DATE_BYTES + 1];
    posting_kit_u64(test, since_count("bytes=0-0"), 1, __LINE__);
    posting_kit_u64(test, since_count(SINCE_PHOTO), 1, __LINE__);
    posting_kit_true(test, posting_picture_ask_date(written_utc - 1, date), __LINE__);
    since_asked_date(asked);
    posting_kit_text(test, asked, date, __LINE__);
}

void since_wait(ctest_t *test) {
    posting_kit_i64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, SINCE_PAUSE_S), EVSTEP_DONE, __LINE__);
}

static void since_answer(ctest_t *test) {
    const e2e_answer_spec answer = {.status = since_status, .outcome = since_driver, .exchanged = since_status != 0u ? 1u : 0u};
    if (since_count("bytes=0-0") == since_answered) return;
    since_answered = since_count("bytes=0-0");
    posting_kit_i64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE, __LINE__);
}

static void since_answer_send(ctest_t *test) {
    const e2e_answer_spec online = {.status = 200u, .exchanged = 1u, .body = SINCE_ONLINE};
    if (since_count(SINCE_PHOTO) == since_sends) return;
    since_sends = since_count(SINCE_PHOTO);
    posting_kit_i64(test, e2e_answer_latest_go(approval_kit_bench(), &online), EVSTEP_DONE, __LINE__);
    e2e_drain_editorial(approval_kit_bench(), 3u);
}

static void since_turn(ctest_t *test, uint32_t advance_s) {
    posting_kit_i64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, advance_s), EVSTEP_DONE, __LINE__);
    posting_kit_i64(test, e2e_tick_channels(approval_kit_bench(), 0u), EVSTEP_DONE, __LINE__);
    since_answer(test);
    since_answer_send(test);
}

static void since_approach(ctest_t *test) {
    const uint32_t near = SINCE_DUE_AT - SINCE_NEAR_S;
    while (approval_kit_bench()->tick_at_s < near) {
        const uint32_t left = near - approval_kit_bench()->tick_at_s;
        since_turn(test, left < SINCE_PAUSE_S ? left : SINCE_PAUSE_S);
    }
}

void since_run(ctest_t *test, uint32_t asks, const char *sent) {
    uint32_t quiet = 0;
    since_approach(test);
    for (uint32_t turn = 0; turn < SINCE_TURNS && quiet < SINCE_QUIET; turn++) {
        since_turn(test, SINCE_STEP_S);
        const bool is_done = approval_kit_bench()->tick_at_s > SINCE_DUE_AT && since_count("bytes=0-0") >= asks &&
                             (sent == NULL || since_count(sent) > 0u);
        quiet = is_done ? quiet + 1u : 0u;
    }
}

int64_t since_open(ctest_t *test, bool is_composed) {
    since_composed = is_composed;
    since_reset();
    approval_kit_open(test, SINCE_CHANNEL, EDITORIAL_CHAN_ASKS_PICTURE | since_rights);
    if (is_composed) {
        composed_kit_draft(test, SINCE_CHANNEL);
        posting_kit_i64(test, composed_kit_picture(SINCE_OLD), EVSTEP_DONE, __LINE__);
    } else {
        approval_kit_draft(test, SINCE_CHANNEL);
    }
    return since_time_of_last(EDITORIAL_POST_DRAFTED);
}

void since_list(ctest_t *test, const char *own, const char *wide) {
    const e2e_image_spec rows[2] = {{"poster", own}, {"wide", wide}};
    pictures_kit_list *list;
    if (!since_composed) {
        posting_kit_i64(test, e2e_seed_event_images(approval_kit_bench(), APPROVAL_KIT_EVENT, rows, wide == NULL ? 1u : 2u),
                     EVSTEP_DONE, __LINE__);
        return;
    }
    posting_kit_i64(test, composed_kit_picture(own), EVSTEP_DONE, __LINE__);
    if (wide == NULL) return;
    list = composed_kit_last();
    pictures_kit_add(list, "wide", wide);
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_POST_IMAGES_SET, list->bytes, list->len), EVSTEP_DONE, __LINE__);
}

void since_approve_what_was_shown(ctest_t *test, const char *shown) {
    char more[96];
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", shown);
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_APPROVE, more), __LINE__);
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)SINCE_DUE);
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more), __LINE__);
}

void since_show(ctest_t *test, char shown[65]) {
    static const char label[] = "content_hash: ";
    const char *found;
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""), __LINE__);
    found = strstr(approval_kit_reply(), label);
    posting_kit_true(test, found != NULL, __LINE__);
    if (found != NULL) memcpy(shown, found + sizeof label - 1u, 64u);
}

void since_step_list(ctest_t *test, const char *own) {
    since_wait(test);
    since_list(test, own, NULL);
}

void since_finish_shown(ctest_t *test, const char *shown, int64_t from_utc) {
    since_wait(test);
    since_approve_what_was_shown(test, shown);
    since_run(test, 1, SINCE_PHOTO);
    since_check_asked_from(test, from_utc);
}

void since_empty_the_list(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    static pictures_kit_list list;
    since_wait(test);
    posting_bench_id(event_id, 0x20u, APPROVAL_KIT_EVENT);
    pictures_kit_start(&list, event_id);
    posting_kit_i64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, list.bytes, list.len),
                 EVSTEP_DONE, __LINE__);
}

static const char *since_next_body(uint32_t call) {
    static const char *const bodies[6] = {"{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}",
                                          "{\"id\":\"item_1\"}", "{\"id\":\"item_2\"}", "{\"id\":\"item_3\"}",
                                          "{\"id\":\"ctr_car\"}", "{\"id\":\"med_car\"}"};
    return bodies[call < 6u ? call : 5u];
}

static void since_answer_call(ctest_t *test, uint64_t *last_go, uint32_t *calls) {
    const uint64_t latest = e2e_latest_go_seq(approval_kit_bench(), 0);
    e2e_answer_spec answer = {.status = 200u, .exchanged = 1u};
    if (latest == *last_go) return;
    *last_go = latest;
    if (since_count("bytes=0-0") != since_answered) {
        since_answer(test);
        return;
    }
    answer.body = since_next_body(*calls);
    *calls += 1u;
    posting_kit_i64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE, __LINE__);
}

void since_run_calls(ctest_t *test, uint64_t *last_go, uint32_t *calls) {
    uint32_t quiet = 0;
    for (uint32_t turn = 0; turn < SINCE_TURNS && quiet < SINCE_QUIET; turn++) {
        const uint32_t left = SINCE_DUE_AT - SINCE_NEAR_S - approval_kit_bench()->tick_at_s;
        const bool is_far = approval_kit_bench()->tick_at_s + SINCE_NEAR_S < SINCE_DUE_AT;
        const uint32_t advance = is_far ? (left < SINCE_PAUSE_S ? left : SINCE_PAUSE_S) : SINCE_STEP_S;
        posting_kit_i64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, advance), EVSTEP_DONE, __LINE__);
        posting_kit_i64(test, e2e_tick_channels(approval_kit_bench(), 0u), EVSTEP_DONE, __LINE__);
        since_answer_call(test, last_go, calls);
        e2e_drain_editorial(approval_kit_bench(), 1u);
        quiet = *calls >= 6u && approval_kit_count(EDITORIAL_PUB_LIVE) > 0u ? quiet + 1u : 0u;
    }
}

void since_give_rights(uint16_t rights) {
    since_rights = rights;
}

void since_fail_answers(uint8_t driver) {
    since_status = 0;
    since_driver = driver;
}
