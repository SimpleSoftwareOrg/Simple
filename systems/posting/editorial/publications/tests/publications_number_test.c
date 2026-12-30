#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/publications/tests/publications_bench.h"

enum { NUMBER_BYTES = 32, NUMBER_STEPS = 6, NUMBER_ANSWER = 1, NUMBER_LOOK = 2, NUMBER_PERSON = 3 };

typedef struct number_step {
    const char *number;
    uint8_t revision;
    uint8_t is_change;
    uint8_t who;
    uint8_t is_typed;
    uint8_t post;
    uint8_t channel;
    uint8_t reserved[2];
} number_step;

typedef struct number_end {
    channels_ended fact;
    char number[NUMBER_BYTES];
} number_end;

static const number_step number_own[][NUMBER_STEPS] = {
    {{"live7", 1, 0, NUMBER_ANSWER, 0, 1, 1, {0}}, {"live7", 2, 1, NUMBER_ANSWER, 0, 1, 1, {0}}, {"live7", 3, 1, NUMBER_LOOK, 0, 1, 1, {0}},
     {"live7", 4, 1, NUMBER_PERSON, 0, 1, 1, {0}}, {"live7", 5, 1, NUMBER_ANSWER, 0, 1, 1, {0}}},
    {{"live7", 1, 0, NUMBER_LOOK, 0, 1, 1, {0}}, {"live7", 2, 1, NUMBER_ANSWER, 0, 1, 1, {0}}, {"live7", 3, 1, NUMBER_ANSWER, 0, 1, 1, {0}}},
    {{"live4", 1, 0, NUMBER_PERSON, 1, 1, 1, {0}}, {"live7", 2, 0, NUMBER_LOOK, 0, 1, 1, {0}}, {"live7", 3, 1, NUMBER_ANSWER, 0, 1, 1, {0}},
     {"live7", 4, 1, NUMBER_PERSON, 0, 1, 1, {0}}},
    {{"live4", 1, 0, NUMBER_PERSON, 1, 1, 1, {0}}, {"live4", 2, 0, NUMBER_ANSWER, 0, 1, 1, {0}}, {"live4", 3, 1, NUMBER_ANSWER, 0, 1, 1, {0}}},
    {{"live4", 1, 0, NUMBER_PERSON, 1, 2, 1, {0}}, {"live4", 1, 0, NUMBER_ANSWER, 0, 1, 1, {0}}, {"live4", 2, 1, NUMBER_ANSWER, 0, 1, 1, {0}}},
};

static const number_step number_typed[][NUMBER_STEPS] = {
    {{"live4", 1, 0, NUMBER_PERSON, 1, 1, 1, {0}}, {"live4", 2, 1, NUMBER_ANSWER, 1, 1, 1, {0}}, {"live4", 3, 1, NUMBER_LOOK, 1, 1, 1, {0}},
     {"live4", 4, 1, NUMBER_PERSON, 1, 1, 1, {0}}, {"place/live4", 5, 1, NUMBER_ANSWER, 1, 1, 1, {0}},
     {"live6", 6, 1, NUMBER_ANSWER, 1, 1, 1, {0}}},
    {{"live7", 1, 0, NUMBER_ANSWER, 0, 1, 1, {0}}, {"live9", 2, 1, NUMBER_PERSON, 1, 1, 1, {0}}, {"live9", 3, 1, NUMBER_ANSWER, 1, 1, 1, {0}},
     {"live8", 4, 0, NUMBER_ANSWER, 0, 1, 1, {0}}, {"live9", 5, 1, NUMBER_ANSWER, 1, 1, 1, {0}}, {"live8", 6, 1, NUMBER_ANSWER, 0, 1, 1, {0}}},
    {{"live4", 1, 0, NUMBER_PERSON, 1, 1, 1, {0}}, {"live4", 2, 0, NUMBER_LOOK, 1, 1, 1, {0}}, {"live4", 3, 1, NUMBER_ANSWER, 1, 1, 1, {0}}},
    {{"live7", 1, 0, NUMBER_ANSWER, 0, 1, 1, {0}}, {"live7", 2, 0, NUMBER_PERSON, 1, 1, 1, {0}}, {"live7", 3, 1, NUMBER_ANSWER, 1, 1, 1, {0}}},
    {{"live7", 1, 0, NUMBER_ANSWER, 0, 2, 1, {0}}, {"live7", 2, 1, NUMBER_PERSON, 1, 1, 1, {0}}, {"live7", 3, 1, NUMBER_ANSWER, 1, 1, 1, {0}}},
    {{"live7", 1, 0, NUMBER_ANSWER, 0, 1, 2, {0}}, {"live7", 2, 1, NUMBER_PERSON, 1, 1, 1, {0}}, {"live7", 3, 1, NUMBER_ANSWER, 1, 1, 1, {0}}},
    {{"live7", 5, 0, NUMBER_ANSWER, 0, 1, 1, {0}}, {"live7", 3, 1, NUMBER_PERSON, 1, 1, 1, {0}}},
};

static const publications_record *number_record(const number_step *step) {
    const editorial_pub_due due = bench_make_due(step->post, step->revision, step->channel, EDITORIAL_MODE_API);
    return publications_by_id(publications_bench_book(), due.pub_id);
}

static bool number_ends(const number_step *step) {
    const size_t bytes = strlen(step->number);
    number_end end = {.fact = {.call = 7u, .operation = CHANNELS_OP_SEND, .attempt = 1u, .channel = step->channel, .result = CHANNELS_RESULT_LIVE}};
    if (step->who != NUMBER_ANSWER) return true;
    if (step->is_change != 0) end.fact.operation = CHANNELS_OP_EDIT;
    memcpy(end.fact.pub_id, number_record(step)->pub_id, sizeof end.fact.pub_id);
    memcpy(end.number, step->number, bytes);
    end.fact.remote_id_bytes = (uint16_t)bytes;
    return bench_fold_event(CHANNELS_ENDED, &end, (uint32_t)(sizeof end.fact + bytes));
}

static bool number_live(const number_step *step) {
    editorial_pub_live live = {.live_utc = 1797000500, .channel = step->channel, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .confirmed = 1u};
    if (step->who == NUMBER_PERSON) live.actor = EDITORIAL_PUB_ACTOR_PERSON;
    if (step->who == NUMBER_PERSON) live.confirmed = 0;
    live.remote_id_bytes = (uint16_t)strlen(step->number);
    memcpy(live.pub_id, number_record(step)->pub_id, sizeof live.pub_id);
    return bench_fold_live(&live, step->number, NULL);
}

static bool number_told(const number_step *step) {
    editorial_pub_due due = bench_make_due(step->post, step->revision, step->channel, EDITORIAL_MODE_API);
    const uint8_t state = step->who == NUMBER_ANSWER ? EDITORIAL_PUB_IN_FLIGHT_STATE : EDITORIAL_PUB_UNKNOWN_STATE;
    if (step->is_change != 0) due.due_utc = 0;
    return bench_seed_to_state(&due, state, 0u) && number_ends(step) && number_live(step);
}

static void number_story_holds(ctest_t *test, const number_step (*story)[NUMBER_STEPS]) {
    CHECK(test, publications_bench_open());
    for (uint32_t index = 0; index < NUMBER_STEPS && (*story)[index].number != NULL; index++) {
        const number_step *step = &(*story)[index];
        CHECK(test, number_told(step));
        CHECK_EQ_U64(test, number_record(step)->is_number_typed, step->is_typed);
        CHECK_EQ_U64(test, number_record(step)->state, EDITORIAL_PUB_LIVE_STATE);
    }
}

static void t_number_simple_got_stays_its_own(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof number_own / sizeof number_own[0]; index++) number_story_holds(test, &number_own[index]);
}

static void t_number_a_person_gave_stays_typed(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof number_typed / sizeof number_typed[0]; index++) number_story_holds(test, &number_typed[index]);
}

static pub_follow_state number_follow_state;
static publications_book number_book_snapshot;
static unsigned char number_addr_buf[sizeof(channels_address) + EDITORIAL_URL_MAX];
static char number_tail_buf[EDITORIAL_LIVE_TAIL_MAX];

static bool number_tick_emitted_live(editorial_pub_live *out_live, char out_tail[EDITORIAL_LIVE_TAIL_MAX]) {
    clock_tick tick = {.at_s = 10, .missed = 0};
    evtest_event event = {.kind = EDITORIAL_CLOCK_TICK, .len = sizeof tick, .payload = &tick, .time_us = 1797000600000000};
    if (evtest_kit_deliver(publications_bench_kit(), &event) != EVTEST_OK) return false;
    for (uint32_t idx = 0; idx < evtest_output_count(&publications_bench_kit()->bench); idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&publications_bench_kit()->bench, idx, &head, &payload)) continue;
        if (head.kind != EDITORIAL_PUB_LIVE || head.len < EDITORIAL_PUB_LIVE_BYTES || payload == NULL) continue;
        memcpy(out_live, payload, sizeof *out_live);
        if (head.len > EDITORIAL_PUB_LIVE_BYTES && head.len - EDITORIAL_PUB_LIVE_BYTES <= EDITORIAL_LIVE_TAIL_MAX) {
            memcpy(out_tail, payload + EDITORIAL_PUB_LIVE_BYTES, head.len - EDITORIAL_PUB_LIVE_BYTES);
        }
        return true;
    }
    return false;
}

static bool number_preset_follow_edit(const editorial_pub_due *first, const editorial_pub_due *second, const char *req_number) {
    memset(&number_follow_state, 0, sizeof number_follow_state);
    number_follow_state.action_count = 1u;
    number_follow_state.actions[0] = (pub_follow_action){.revision = 2u, .channel = 1u, .operation = EDITORIAL_FOLLOW_OP_EDIT,
                                                         .remote_id_bytes = (uint16_t)strlen(req_number)};
    memcpy(number_follow_state.actions[0].pub_id, second->pub_id, sizeof second->pub_id);
    memcpy(number_follow_state.actions[0].old_pub_id, first->pub_id, sizeof first->pub_id);
    memcpy(number_follow_state.actions[0].post_id, second->post_id, sizeof second->post_id);
    memcpy(number_follow_state.actions[0].remote_id, req_number, strlen(req_number));
    return evtest_kit_preset(publications_bench_kit(), "editorial.pub_follow", &number_follow_state, sizeof number_follow_state) == EVTEST_OK;
}

static bool number_fold_first_live(const editorial_pub_due *first, uint8_t start_state, uint8_t actor, const char *number) {
    editorial_pub_live first_live = {.live_utc = 1797000300, .channel = 1u, .actor = actor,
                                     .remote_id_bytes = number == NULL ? 0u : (uint16_t)strlen(number)};
    if (!bench_seed_to_state(first, start_state, 0u)) return false;
    memcpy(first_live.pub_id, first->pub_id, sizeof first->pub_id);
    return bench_fold_live(&first_live, number, NULL);
}

static bool number_fold_address(const uint8_t pub_id[EDITORIAL_ID_BYTES], const char *url) {
    channels_address addr = {.channel = 1u, .url_bytes = (uint16_t)strlen(url)};
    memcpy(addr.pub_id, pub_id, sizeof addr.pub_id);
    memcpy(number_addr_buf, &addr, sizeof addr);
    memcpy(number_addr_buf + sizeof addr, url, addr.url_bytes);
    return bench_fold_event(CHANNELS_ADDRESS, number_addr_buf, (uint32_t)(sizeof addr + addr.url_bytes));
}

static bool number_setup_edit_fallback(const char *old_number, const char *req_number, const char *url, bool keep_old) {
    editorial_pub_due first = bench_make_due(1u, 1u, 1u, EDITORIAL_MODE_API);
    editorial_pub_due second = bench_make_due(1u, 2u, 1u, EDITORIAL_MODE_API);
    channels_ended ended = {.call = 9u, .operation = CHANNELS_OP_EDIT, .attempt = 1u, .channel = 1u, .result = CHANNELS_RESULT_LIVE};
    second.due_utc = 0;
    if (!publications_bench_open()) return false;
    if (keep_old && !number_fold_first_live(&first, EDITORIAL_PUB_IN_FLIGHT_STATE, EDITORIAL_PUB_ACTOR_SYSTEM, old_number)) return false;
    if (!bench_seed_to_state(&second, EDITORIAL_PUB_IN_FLIGHT_STATE, 0u)) return false;
    if (url != NULL && !number_fold_address(second.pub_id, url)) return false;
    if (!number_preset_follow_edit(&first, &second, req_number)) return false;
    memcpy(ended.pub_id, second.pub_id, sizeof ended.pub_id);
    return bench_fold_event(CHANNELS_ENDED, &ended, sizeof ended);
}

static void t_number_step_fills_from_old_and_keeps_url(ctest_t *test) {
    static const char old_num[] = "100000000000001_100000000000000042";
    static const char url[] = "https://example.invalid/post/42";
    editorial_pub_live live = {0};
    memset(number_tail_buf, 0, sizeof number_tail_buf);
    CHECK(test, number_setup_edit_fallback(old_num, "100000000000001_wrong", url, true));
    CHECK(test, number_tick_emitted_live(&live, number_tail_buf));
    CHECK_EQ_U64(test, live.remote_id_bytes, strlen(old_num));
    CHECK_EQ_U64(test, live.url_bytes, strlen(url));
    CHECK(test, memcmp(number_tail_buf, old_num, strlen(old_num)) == 0 && memcmp(number_tail_buf + strlen(old_num), url, strlen(url)) == 0);
}

static void t_number_step_falls_back_to_edit_request(ctest_t *test) {
    static const char req_num[] = "100000000000001_100000000000000042";
    editorial_pub_live live = {0};
    memset(number_tail_buf, 0, sizeof number_tail_buf);
    CHECK(test, number_setup_edit_fallback(NULL, req_num, NULL, true));
    CHECK(test, number_tick_emitted_live(&live, number_tail_buf));
    CHECK_EQ_U64(test, live.remote_id_bytes, strlen(req_num));
    CHECK(test, memcmp(number_tail_buf, req_num, strlen(req_num)) == 0);
    memset(number_tail_buf, 0, sizeof number_tail_buf);
    CHECK(test, number_setup_edit_fallback(NULL, req_num, NULL, false));
    CHECK(test, number_tick_emitted_live(&live, number_tail_buf));
    CHECK_EQ_U64(test, live.remote_id_bytes, strlen(req_num));
    CHECK(test, memcmp(number_tail_buf, req_num, strlen(req_num)) == 0);
}

static void t_number_step_typed_keeps_number_and_mark(ctest_t *test) {
    static const char typed_num[] = "100000000000001_100000000000000042";
    editorial_pub_due first = bench_make_due(1u, 1u, 1u, EDITORIAL_MODE_API);
    editorial_pub_due second = bench_make_due(1u, 2u, 1u, EDITORIAL_MODE_API);
    channels_ended ended = {.call = 9u, .operation = CHANNELS_OP_EDIT, .attempt = 1u, .channel = 1u, .result = CHANNELS_RESULT_LIVE};
    editorial_pub_live live = {0};
    const publications_record *edited;
    second.due_utc = 0;
    CHECK(test, publications_bench_open() && number_fold_first_live(&first, EDITORIAL_PUB_UNKNOWN_STATE, EDITORIAL_PUB_ACTOR_PERSON, typed_num));
    CHECK_EQ_U64(test, publications_by_id(publications_bench_book(), first.pub_id)->is_number_typed, 1u);
    CHECK(test, bench_seed_to_state(&second, EDITORIAL_PUB_IN_FLIGHT_STATE, 0u));
    CHECK(test, number_preset_follow_edit(&first, &second, typed_num));
    memcpy(ended.pub_id, second.pub_id, sizeof ended.pub_id);
    CHECK(test, bench_fold_event(CHANNELS_ENDED, &ended, sizeof ended));
    memset(number_tail_buf, 0, sizeof number_tail_buf);
    CHECK(test, number_tick_emitted_live(&live, number_tail_buf));
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(publications_bench_kit()), EVTEST_OK);
    edited = publications_by_id(publications_bench_book(), second.pub_id);
    CHECK(test, edited != NULL);
    if (edited == NULL) return;
    CHECK_EQ_U64(test, edited->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, edited->remote_id_bytes, strlen(typed_num));
    CHECK_EQ_U64(test, edited->is_number_typed, 1u);
}

static void t_number_step_keeps_number_when_tail_would_overflow(ctest_t *test) {
    char long_num[EDITORIAL_REMOTE_ID_MAX + 1];
    editorial_pub_live live = {0};
    memset(long_num, '9', EDITORIAL_REMOTE_ID_MAX);
    long_num[EDITORIAL_REMOTE_ID_MAX] = '\0';
    CHECK(test, number_setup_edit_fallback(long_num, long_num, NULL, true));
    memcpy(&number_book_snapshot, publications_bench_book(), sizeof number_book_snapshot);
    number_book_snapshot.pending[0].tail_len = EDITORIAL_URL_MAX + 1u;
    number_book_snapshot.pending[0].url_bytes = EDITORIAL_URL_MAX + 1u;
    CHECK_EQ_I64(test, evtest_kit_preset(publications_bench_kit(), "editorial.publications", &number_book_snapshot, sizeof number_book_snapshot), EVTEST_OK);
    memset(number_tail_buf, 0, sizeof number_tail_buf);
    CHECK(test, number_tick_emitted_live(&live, number_tail_buf));
    CHECK_EQ_U64(test, live.remote_id_bytes, EDITORIAL_REMOTE_ID_MAX);
    CHECK_EQ_U64(test, live.url_bytes, 0u);
    CHECK(test, memcmp(number_tail_buf, long_num, EDITORIAL_REMOTE_ID_MAX) == 0);
}

CTEST_SUITE("publications_number",
            {"simple_got_stays_its_own", t_number_simple_got_stays_its_own},
            {"a_person_gave_stays_typed", t_number_a_person_gave_stays_typed},
            {"step_fills_from_old_and_keeps_url", t_number_step_fills_from_old_and_keeps_url},
            {"step_falls_back_to_edit_request", t_number_step_falls_back_to_edit_request},
            {"step_typed_keeps_number_and_mark", t_number_step_typed_keeps_number_and_mark},
            {"step_keeps_number_when_tail_would_overflow", t_number_step_keeps_number_when_tail_would_overflow})
