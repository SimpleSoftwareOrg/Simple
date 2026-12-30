#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_sent/posting_sent.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_sent_same_kit.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

typedef struct sent_same_seen {
    uint32_t posts;
    uint32_t finished;
    uint32_t finished_without_event;
    uint32_t finished_ahead;
    uint32_t pubs_finished;
    uint32_t reserved;
    uint32_t post_groups[POSTING_VIEW_GROUPS];
    uint32_t pub_groups[POSTING_VIEW_GROUPS];
} sent_same_seen;

typedef struct sent_same_pins {
    uint32_t seed;
    uint32_t posts;
    uint32_t finished;
    uint32_t finished_without_event;
    uint32_t finished_ahead;
    uint32_t pubs_finished;
    uint32_t post_groups;
    uint32_t pub_groups;
} sent_same_pins;

static sent_same_state sent_same_probe;
static sent_same_seen sent_same_tally;

static void sent_same_set_facts(sent_same_state *state) {
    state->facts = (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
        .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(), .marks = posting_view_bench_marks(),
        .content = posting_view_bench_content(), .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
        .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
        .messages = posting_view_bench_state(), .order = &state->order, .now_utc = SENT_SAME_NOW};
}

static bool sent_same_post_waits_like(const posting_view_facts *facts, uint32_t slot) {
    const posts_entry *entry = &facts->posts->entries[slot];
    const uint8_t whole = posts_valid_state(entry->state) ? posting_view_group_of_post(facts, entry) : POSTING_VIEW_GROUP_NONE;
    sent_same_tally.post_groups[whole] += 1u;
    if (facts->order->post_waits[slot] == whole) return true;
    fprintf(stderr, "post %u: state %u, whole answer %u, short answer %u\n", (unsigned)slot, (unsigned)entry->state, (unsigned)whole,
            (unsigned)facts->order->post_waits[slot]);
    return false;
}

static bool sent_same_pub_waits_like(const posting_view_facts *facts, uint32_t slot) {
    const uint8_t whole = posting_view_group_of_pub(facts, &facts->pubs->records[slot]);
    sent_same_tally.pub_groups[whole] += 1u;
    if (facts->order->pub_waits[slot] == whole) return true;
    fprintf(stderr, "publication %u: state %u, whole answer %u, short answer %u\n", (unsigned)slot, (unsigned)facts->pubs->records[slot].state,
            (unsigned)whole, (unsigned)facts->order->pub_waits[slot]);
    return false;
}

static void sent_same_note_finished(const posting_view_facts *facts, uint32_t slot) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = &facts->posts->entries[slot];
    if (!posting_sent_is_finished(&facts->order->sent, facts->posts, slot)) return;
    sent_same_tally.finished += 1u;
    if (posting_phase_never_starts(entry->event_id)) sent_same_tally.finished_without_event += 1u;
    else if (post_known_is_ahead(&books, entry, facts->now_utc)) sent_same_tally.finished_ahead += 1u;
}

static void sent_same_compare(ctest_t *test, const posting_view_facts *facts) {
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        CHECK(test, sent_same_post_waits_like(facts, slot));
        sent_same_note_finished(facts, slot);
    }
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        CHECK(test, sent_same_pub_waits_like(facts, slot));
        if (posting_sent_pub_is_finished(&facts->order->sent, slot)) sent_same_tally.pubs_finished += 1u;
    }
}

static uint32_t sent_same_kinds(const uint32_t groups[POSTING_VIEW_GROUPS]) {
    uint32_t kinds = 0u;
    for (uint32_t group = 0u; group < POSTING_VIEW_GROUPS; group++) kinds += groups[group] != 0u ? 1u : 0u;
    return kinds;
}

static void sent_same_check_pins(ctest_t *test, const sent_same_pins *pins) {
    fprintf(stderr, "seed %u: posts %u, finished %u (without event %u, event ahead %u), publications finished %u, kinds of groups %u and %u\n",
            (unsigned)pins->seed, (unsigned)sent_same_tally.posts, (unsigned)sent_same_tally.finished,
            (unsigned)sent_same_tally.finished_without_event, (unsigned)sent_same_tally.finished_ahead, (unsigned)sent_same_tally.pubs_finished,
            (unsigned)sent_same_kinds(sent_same_tally.post_groups), (unsigned)sent_same_kinds(sent_same_tally.pub_groups));
    CHECK_EQ_U64(test, sent_same_tally.posts, pins->posts);
    CHECK_EQ_U64(test, sent_same_tally.finished, pins->finished);
    CHECK_EQ_U64(test, sent_same_tally.finished_without_event, pins->finished_without_event);
    CHECK_EQ_U64(test, sent_same_tally.finished_ahead, pins->finished_ahead);
    CHECK_EQ_U64(test, sent_same_tally.pubs_finished, pins->pubs_finished);
    CHECK_EQ_U64(test, sent_same_kinds(sent_same_tally.post_groups), pins->post_groups);
    CHECK_EQ_U64(test, sent_same_kinds(sent_same_tally.pub_groups), pins->pub_groups);
}

static void sent_same_run_case(ctest_t *test, const sent_same_pins *pins) {
    sent_same_tally = (sent_same_seen){0};
    CHECK(test, sent_same_open(&sent_same_probe, pins->seed));
    for (uint32_t turn = 0u; turn < SENT_SAME_STATES; turn++) {
        sent_same_reset(&sent_same_probe);
        sent_same_seed_state(&sent_same_probe);
        sent_same_set_facts(&sent_same_probe);
        posting_view_note_waiting(&sent_same_probe.facts);
        sent_same_compare(test, &sent_same_probe.facts);
        sent_same_tally.posts += sent_same_probe.posts;
    }
    sent_same_check_pins(test, pins);
}

static void sent_same_random_states_one(ctest_t *test) {
    const sent_same_pins pins = {.seed = 2654435761u, .posts = 479u, .finished = 62u, .finished_without_event = 8u, .finished_ahead = 19u,
                                 .pubs_finished = 315u, .post_groups = 9u, .pub_groups = 8u};
    sent_same_run_case(test, &pins);
}

static void sent_same_random_states_two(ctest_t *test) {
    const sent_same_pins pins = {.seed = 2246822519u, .posts = 414u, .finished = 61u, .finished_without_event = 6u, .finished_ahead = 18u,
                                 .pubs_finished = 265u, .post_groups = 10u, .pub_groups = 7u};
    sent_same_run_case(test, &pins);
}

static void sent_same_random_states_three(ctest_t *test) {
    const sent_same_pins pins = {.seed = 3266489917u, .posts = 525u, .finished = 83u, .finished_without_event = 9u, .finished_ahead = 26u,
                                 .pubs_finished = 359u, .post_groups = 11u, .pub_groups = 9u};
    sent_same_run_case(test, &pins);
}

static uint32_t sent_same_finished_with(const post_known_books *books) {
    posting_sent_room *room = &sent_same_probe.order.sent;
    uint32_t finished = 0u;
    posting_sent_fill(room, books);
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        finished += posting_sent_is_finished(room, sent_same_probe.facts.posts, slot) || posting_sent_pub_is_finished(room, slot) ? 1u : 0u;
    }
    return finished;
}

static void sent_same_one_finished_post(ctest_t *test) {
    const sent_same_post_spec post = {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .channel = 1u, .event_mode = SENT_SAME_EVENT_NONE, .revision = 1u};
    const sent_same_pub_spec pub = {.post_number = 1u, .revision = 1u, .channel = 1u, .pub_state = EDITORIAL_PUB_LIVE_STATE};
    CHECK(test, sent_same_open(&sent_same_probe, 99u));
    CHECK_EQ_U64(test, sent_same_add_post(&sent_same_probe, &post), 0u);
    CHECK_EQ_U64(test, sent_same_add_pub(&sent_same_probe, &pub), 0u);
    sent_same_finish_content(&sent_same_probe);
    sent_same_set_facts(&sent_same_probe);
}

static void sent_same_missing_book_finishes_nothing(ctest_t *test) {
    post_known_books books;
    sent_same_one_finished_post(test);
    books = posting_facts_books(&sent_same_probe.facts);
    CHECK_EQ_U64(test, sent_same_finished_with(&books), 1u);
    CHECK_EQ_U64(test, sent_same_finished_with(NULL), 0u);
    for (uint32_t which = 0u; which < 5u; which++) {
        books = posting_facts_books(&sent_same_probe.facts);
        if (which == 0u) books.posts = NULL;
        if (which == 1u) books.pubs = NULL;
        if (which == 2u) books.content = NULL;
        if (which == 3u) books.alerts = NULL;
        if (which == 4u) books.follow = NULL;
        CHECK_EQ_U64(test, sent_same_finished_with(&books), 0u);
    }
}

static void sent_same_open_plan_is_not_finished(ctest_t *test) {
    posting_sent_room *room = &sent_same_probe.order.sent;
    sent_same_one_finished_post(test);
    posting_view_note_waiting(&sent_same_probe.facts);
    CHECK(test, posting_sent_is_finished(room, sent_same_probe.facts.posts, 0u));
    sent_same_add_plan(1u, 1u, 1u, SCHEDULE_NOT_FIRED);
    posting_view_note_waiting(&sent_same_probe.facts);
    CHECK(test, !posting_sent_is_finished(room, sent_same_probe.facts.posts, 0u));
}

CTEST_SUITE("posting_view_sent_same",
            {"random_states_one", sent_same_random_states_one},
            {"random_states_two", sent_same_random_states_two},
            {"random_states_three", sent_same_random_states_three},
            {"missing_book_finishes_nothing", sent_same_missing_book_finishes_nothing},
            {"open_plan_is_not_finished", sent_same_open_plan_is_not_finished})
