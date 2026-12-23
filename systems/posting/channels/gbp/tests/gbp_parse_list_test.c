#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/channels/gbp/tests/gbp_parse_bench.h"

enum {
    LIST_BODY_BYTES = 8192,
    LIST_BAD_ROWS = 8,
    LIST_NOT_READ = 9
};

static const char list_ours[] =
    "{\"name\":\"accounts/100001/locations/200002/localPosts/7000000000000000001\",\"state\":\"LIVE\","
    "\"createTime\":\"2026-01-31T20:05:10Z\",\"event\":{\"title\":\"Winter Show\",\"schedule\":{"
    "\"startDate\":{\"year\":2026,\"month\":2,\"day\":1},\"startTime\":{\"hours\":22}}}}";

static char list_body[LIST_BODY_BYTES];
static char list_long[400];
static outcall_result list_result;

static bool list_last_result(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t count = gbp_pbench_outputs();
    if (count == 0 || !gbp_pbench_output(count - 1u, &head, &payload)) return false;
    if (head.kind != CHANNELS_OUTCALL_RESULT || head.len != sizeof list_result) return false;
    memcpy(&list_result, payload, sizeof list_result);
    return true;
}

static uint8_t list_answer(ctest_t *test, const char *ref, uint16_t status, const char *body) {
    outcall_answered answered = {.status = status, .exchanged = 1u};
    answered.go_seq = gbp_pbench_fold_go_ref(GBP_SERVICE, CHANNELS_OP_CHECK, GBP_PBENCH_CALL, ref);
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr(body)), EVTEST_OK);
    CHECK(test, list_last_result());
    if (list_result.outcome != OUTCALL_OUTCOME_OK) return LIST_NOT_READ;
    return gbp_pbench_done_of(&list_result).check_verdict;
}

static uint8_t list_rows(ctest_t *test, const char *first, const char *second) {
    (void)snprintf(list_body, sizeof list_body, "{\"localPosts\":[%s%s%s]}", first, second[0] != '\0' ? "," : "", second);
    return list_answer(test, "", 200, list_body);
}

static void list_open(ctest_t *test) {
    CHECK(test, gbp_pbench_open());
    gbp_pbench_seed_content("Winter Show", 1u);
    gbp_pbench_seed_start(GBP_PBENCH_START_UTC);
}

static const char *list_row(const char *state, const char *created, const char *schedule) {
    static char row[640];
    (void)snprintf(row, sizeof row,
                   "{\"name\":\"accounts/100001/locations/200002/localPosts/7000000000000000001\",\"state\":\"%s\","
                   "\"createTime\":\"%s\",\"event\":{\"title\":\"Winter Show\",\"schedule\":%s}}", state, created, schedule);
    return row;
}

typedef struct list_state_row {
    const char *state;
    uint8_t after_send;
    uint8_t known;
} list_state_row;

static const list_state_row list_states[7] = {
    {"LIVE", CHANNELS_CHECK_PRESENT, CHANNELS_CHECK_PRESENT},
    {"RECURRING", CHANNELS_CHECK_PRESENT, CHANNELS_CHECK_PRESENT},
    {"PROCESSING", CHANNELS_CHECK_PRESENT, CHANNELS_CHECK_UNSURE},
    {"SCHEDULED", CHANNELS_CHECK_PRESENT, CHANNELS_CHECK_UNSURE},
    {"REJECTED", CHANNELS_CHECK_REJECTED_AFTER, CHANNELS_CHECK_REJECTED_AFTER},
    {"LOCAL_POST_STATE_UNSPECIFIED", CHANNELS_CHECK_UNSURE, CHANNELS_CHECK_UNSURE},
    {"BRAND_NEW", CHANNELS_CHECK_UNSURE, CHANNELS_CHECK_UNSURE}
};

static const char list_start[] = "{\"startDate\":{\"year\":2026,\"month\":2,\"day\":1},\"startTime\":{\"hours\":22,\"minutes\":0}}";

static void t_gbp_list_every_state_is_read(ctest_t *test) {
    list_open(test);
    for (uint32_t index = 0; index < 7u; index++) {
        const list_state_row *state = &list_states[index];
        const char *row = list_row(state->state, "2026-01-31T20:05:10Z", list_start);
        CHECK_EQ_U64(test, list_rows(test, row, ""), state->after_send);
        CHECK_EQ_U64(test, list_rows(test, row, list_ours), state->after_send);
        row = list_row(state->state, "2026-01-31T19:59:59Z", list_start);
        CHECK_EQ_U64(test, list_rows(test, row, ""), CHANNELS_CHECK_ABSENT);
        CHECK_EQ_U64(test, list_rows(test, row, list_ours), CHANNELS_CHECK_PRESENT);
        CHECK_EQ_U64(test, list_rows(test, list_ours, row), CHANNELS_CHECK_PRESENT);
    }
}

static void t_gbp_list_a_live_post_is_seen_only_when_it_is_online(ctest_t *test) {
    list_open(test);
    for (uint32_t index = 0; index < 7u; index++) {
        const list_state_row *state = &list_states[index];
        const char *row = list_row(state->state, "2026-01-31T20:05:10Z", list_start);
        CHECK_EQ_U64(test, list_answer(test, "7000000000000000001", 200, row), state->known);
        gbp_pbench_content()->pubs[0].state = EDITORIAL_PUB_LIVE_STATE;
        CHECK_EQ_U64(test, list_rows(test, row, ""), state->known);
        gbp_pbench_content()->pubs[0].state = EDITORIAL_PUB_UNKNOWN_STATE;
        CHECK_EQ_U64(test, list_rows(test, row, ""), state->after_send);
    }
}

static uint32_t list_refusals(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t found = 0;
    for (uint32_t index = 0; index < gbp_pbench_outputs(); index++) {
        if (gbp_pbench_output(index, &head, &payload) && head.kind == CHANNELS_REFUSAL_TEXT) found += 1u;
    }
    return found;
}

static void t_gbp_list_a_rejected_post_says_why(ctest_t *test) {
    const char *row = list_row("REJECTED", "2026-01-31T20:05:10Z", list_start);
    list_open(test);
    CHECK_EQ_U64(test, list_rows(test, row, ""), CHANNELS_CHECK_REJECTED_AFTER);
    CHECK_EQ_U64(test, list_refusals(), 1);
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, list_refusals(), 0);
    gbp_pbench_content()->pubs[0].state = EDITORIAL_PUB_LIVE_STATE;
    CHECK_EQ_U64(test, list_rows(test, row, ""), CHANNELS_CHECK_REJECTED_AFTER);
    CHECK_EQ_U64(test, list_refusals(), 0);
}

static void t_gbp_list_a_broken_foreign_post_spoils_nothing(ctest_t *test) {
    static const char *const rows[LIST_BAD_ROWS] = {
        "7", "\"text\"", "[{\"name\":1}]", "{\"name\":7,\"state\":{\"a\":[1]}}", "{\"event\":\"text\"}",
        "{\"state\":\"LIVE\",\"state\":\"LIVE\"}", "{\"event\":{\"title\":{},\"schedule\":3}}",
        "{\"event\":{\"schedule\":{\"startDate\":{\"year\":\"2026\"},\"startTime\":[]}}}"
    };
    list_open(test);
    for (uint32_t index = 0; index < LIST_BAD_ROWS; index++) {
        CHECK_EQ_U64(test, list_rows(test, rows[index], list_ours), CHANNELS_CHECK_PRESENT);
        CHECK_EQ_U64(test, list_rows(test, list_ours, rows[index]), CHANNELS_CHECK_PRESENT);
        CHECK_EQ_U64(test, list_rows(test, rows[index], ""), LIST_NOT_READ);
        CHECK_EQ_U64(test, list_result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    }
}

static void t_gbp_list_a_long_foreign_post_spoils_nothing(ctest_t *test) {
    static const char *const keys[3] = {"name", "searchUrl", "createTime"};
    static char row[1024];
    list_open(test);
    memset(list_long, 'x', sizeof list_long - 1u);
    for (uint32_t index = 0; index < 3u; index++) {
        (void)snprintf(row, sizeof row, "{\"%s\":\"%s%s\"}", keys[index], list_long, index == 1u ? list_long : "");
        CHECK_EQ_U64(test, list_rows(test, row, list_ours), CHANNELS_CHECK_PRESENT);
        CHECK_EQ_U64(test, list_rows(test, row, ""), LIST_NOT_READ);
    }
    (void)snprintf(row, sizeof row, "{\"createTime\":\"2026-01-31T20:05:10Z\",\"event\":{\"title\":\"%s\"}}", list_long);
    CHECK_EQ_U64(test, list_rows(test, row, list_ours), CHANNELS_CHECK_PRESENT);
}

static void t_gbp_list_the_same_title_on_another_day_or_hour_is_another_post(ctest_t *test) {
    static const char *const others[4] = {
        "{\"startDate\":{\"year\":2026,\"month\":2,\"day\":8},\"startTime\":{\"hours\":22}}",
        "{\"startDate\":{\"year\":2027,\"month\":2,\"day\":1},\"startTime\":{\"hours\":22}}",
        "{\"startDate\":{\"year\":2026,\"month\":2,\"day\":1},\"startTime\":{\"hours\":21}}",
        "{\"startDate\":{\"year\":2026,\"month\":2,\"day\":1},\"startTime\":{\"hours\":22,\"minutes\":30}}"
    };
    list_open(test);
    for (uint32_t index = 0; index < 4u; index++) {
        const char *row = list_row("LIVE", "2026-01-31T20:05:10Z", others[index]);
        CHECK_EQ_U64(test, list_rows(test, row, ""), CHANNELS_CHECK_ABSENT);
        CHECK_EQ_U64(test, list_rows(test, row, list_ours), CHANNELS_CHECK_PRESENT);
    }
    CHECK_EQ_U64(test, list_rows(test, list_row("LIVE", "2026-01-31T20:05:10Z", "{}"), ""), CHANNELS_CHECK_UNSURE);
}

static void t_gbp_list_a_post_of_another_publication_is_not_taken(ctest_t *test) {
    static const char known[] = "7000000000000000001";
    posting_content_pub *other = NULL;
    list_open(test);
    other = &gbp_pbench_content()->pubs[5];
    other->used = 1u;
    other->pub_id[0] = 0x48u;
    other->remote_id_bytes = sizeof known - 1u;
    memcpy(other->remote_id, known, sizeof known - 1u);
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_ABSENT);
    other->used = 0u;
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_PRESENT);
}

static void list_move_event(int64_t by_s) {
    posting_content_event *event = &gbp_pbench_content()->events[0];
    event->start_utc += by_s;
    event->end_utc += by_s;
}

static void t_gbp_list_ours_is_found_by_the_time_that_was_sent(ctest_t *test) {
    static const char later[] = "{\"startDate\":{\"year\":2026,\"month\":2,\"day\":1},\"startTime\":{\"hours\":23}}";
    const char *row = list_row("LIVE", "2026-01-31T20:05:10Z", later);
    list_open(test);
    list_move_event(3600);
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, list_rows(test, row, list_ours), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, list_rows(test, row, ""), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, list_answer(test, "", 200, "{\"localPosts\":[]}"), CHANNELS_CHECK_UNSURE);
    gbp_pbench_content()->posts[0].state = EDITORIAL_POST_STALE_STATE;
    gbp_pbench_content()->posts[0].has_approval = 0;
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_PRESENT);
    gbp_pbench_content()->posts[0].revision = 2u;
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_UNSURE);
}

static void t_gbp_list_a_new_title_is_never_absent(ctest_t *test) {
    list_open(test);
    CHECK(test, gbp_pbench_seed_service());
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_PRESENT);
    gbp_pbench_content()->events[0].name[0] = 'M';
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_UNSURE);
    list_move_event(3600);
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_UNSURE);
}

static void t_gbp_list_a_second_event_at_the_old_time_keeps_its_post(ctest_t *test) {
    static const char known[] = "7000000000000000001";
    static char mine[512];
    posting_content_state *content = NULL;
    const char *early = list_row("LIVE", "2026-01-31T19:59:59Z",
                                 "{\"startDate\":{\"year\":2026,\"month\":2,\"day\":1},\"startTime\":{\"hours\":22}}");
    list_open(test);
    content = gbp_pbench_content();
    content->events[1] = content->events[0];
    content->events[1].event_id[0] = 0x53u;
    content->pubs[5] = (posting_content_pub){.pub_id = {0x48u}, .used = 1u, .remote_id_bytes = sizeof known - 1u};
    memcpy(content->pubs[5].remote_id, known, sizeof known - 1u);
    list_move_event(3600);
    memcpy(mine, list_ours, sizeof list_ours);
    mine[sizeof "{\"name\":\"accounts/100001/locations/200002/localPosts/7" - 2u] = '8';
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, list_rows(test, list_ours, mine), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, gbp_pbench_done_of(&list_result).remote_id[0], '8');
    content->pubs[5].remote_id_bytes = 0;
    CHECK_EQ_U64(test, list_rows(test, list_ours, mine), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, list_rows(test, early, ""), CHANNELS_CHECK_UNSURE);
}

static void t_gbp_list_two_that_fit_are_unsure(ctest_t *test) {
    static const char known[] = "7000000000000000001";
    static char second[512];
    posting_content_pub *other = NULL;
    const char *refused = list_row("REJECTED", "2026-01-31T20:05:10Z", list_start);
    list_open(test);
    memcpy(second, list_ours, sizeof list_ours);
    second[sizeof "{\"name\":\"accounts/100001/locations/200002/localPosts/7" - 2u] = '8';
    CHECK_EQ_U64(test, list_rows(test, list_ours, second), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, list_rows(test, second, list_ours), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, gbp_pbench_done_of(&list_result).remote_id_bytes, 0);
    CHECK_EQ_U64(test, list_rows(test, refused, "7"), CHANNELS_CHECK_UNSURE);
    other = &gbp_pbench_content()->pubs[5];
    *other = (posting_content_pub){.pub_id = {0x48u}, .used = 1u, .remote_id_bytes = sizeof known - 1u, .is_match = 1u};
    memcpy(other->remote_id, known, sizeof known - 1u);
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, list_rows(test, list_ours, second), CHANNELS_CHECK_UNSURE);
    other->is_closed = 1u;
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, list_rows(test, list_ours, second), CHANNELS_CHECK_PRESENT);
}

static void t_gbp_list_ours_is_found_by_the_title_that_was_sent(ctest_t *test) {
    posting_book_sent *sent = NULL;
    list_open(test);
    sent = &gbp_pbench_content()->pubs[0].sent;
    CHECK(test, sha256_of("Winter Show", 11u, sent->title_hash));
    sent->known = POSTING_BOOK_SENT_TITLE;
    gbp_pbench_content()->events[0].name[0] = 'M';
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, list_answer(test, "", 200, "{\"localPosts\":[]}"), CHANNELS_CHECK_UNSURE);
    sent->title_hash[0] ^= 1u;
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_UNSURE);
}

static void t_gbp_list_not_read_to_the_end_is_not_absent(ctest_t *test) {
    list_open(test);
    CHECK_EQ_U64(test, list_answer(test, "", 200, "{\"localPosts\":[]}"), CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, list_answer(test, "", 200, "{\"localPosts\":[],\"nextPageToken\":\"\"}"), CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, list_answer(test, "", 200, "{\"localPosts\":[],\"nextPageToken\":\"more\"}"), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, list_answer(test, "", 200, "{\"nextPageToken\":7}"), CHANNELS_CHECK_UNSURE);
}

static void t_gbp_list_without_the_start_of_the_send_nothing_is_absent(ctest_t *test) {
    list_open(test);
    gbp_pbench_seed_start(0);
    CHECK_EQ_U64(test, list_answer(test, "", 200, "{\"localPosts\":[]}"), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, list_rows(test, list_ours, ""), CHANNELS_CHECK_UNSURE);
}

static void t_gbp_list_a_known_post_is_looked_at_by_name(ctest_t *test) {
    static const char name[] = "7000000000000000001";
    channels_done_arg done;
    list_open(test);
    gbp_pbench_seed_start(0);
    CHECK_EQ_U64(test, list_answer(test, name, 200, list_ours), CHANNELS_CHECK_PRESENT);
    done = gbp_pbench_done_of(&list_result);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes, name, sizeof name - 1u);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, list_answer(test, name, 404, "{\"error\":{\"code\":404,\"status\":\"NOT_FOUND\"}}"), CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, list_answer(test, name, 200, "{\"localPosts\":[]}"), LIST_NOT_READ);
    CHECK_EQ_U64(test, list_answer(test, name, 503, ""), LIST_NOT_READ);
    CHECK_EQ_U64(test, list_answer(test, name, 403, ""), LIST_NOT_READ);
    CHECK_EQ_U64(test, list_answer(test, "", 404, ""), LIST_NOT_READ);
}

CTEST_SUITE("gbp_parse_list",
            {"every_state_is_read", t_gbp_list_every_state_is_read},
            {"a_live_post_is_seen_only_when_it_is_online", t_gbp_list_a_live_post_is_seen_only_when_it_is_online},
            {"a_rejected_post_says_why", t_gbp_list_a_rejected_post_says_why},
            {"a_broken_foreign_post_spoils_nothing", t_gbp_list_a_broken_foreign_post_spoils_nothing},
            {"a_long_foreign_post_spoils_nothing", t_gbp_list_a_long_foreign_post_spoils_nothing},
            {"the_same_title_on_another_day_or_hour_is_another_post",
             t_gbp_list_the_same_title_on_another_day_or_hour_is_another_post},
            {"a_post_of_another_publication_is_not_taken", t_gbp_list_a_post_of_another_publication_is_not_taken},
            {"ours_is_found_by_the_time_that_was_sent", t_gbp_list_ours_is_found_by_the_time_that_was_sent},
            {"a_new_title_is_never_absent", t_gbp_list_a_new_title_is_never_absent},
            {"a_second_event_at_the_old_time_keeps_its_post", t_gbp_list_a_second_event_at_the_old_time_keeps_its_post},
            {"two_that_fit_are_unsure", t_gbp_list_two_that_fit_are_unsure},
            {"ours_is_found_by_the_title_that_was_sent", t_gbp_list_ours_is_found_by_the_title_that_was_sent},
            {"not_read_to_the_end_is_not_absent", t_gbp_list_not_read_to_the_end_is_not_absent},
            {"without_the_start_of_the_send_nothing_is_absent", t_gbp_list_without_the_start_of_the_send_nothing_is_absent},
            {"a_known_post_is_looked_at_by_name", t_gbp_list_a_known_post_is_looked_at_by_name})
