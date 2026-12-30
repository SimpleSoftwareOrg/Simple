#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_sheets/posting_sheets.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/publications_book/publications_book.h"
#include "systems/posting/editorial/posting_left/posting_left.h"
#include "systems/posting/shared/posting_book/posting_book.h"

enum {
    LEFT_MATCH_SINGLE_CASES = 576,
    LEFT_MATCH_PAIR_KINDS = 9,
    LEFT_MATCH_PAIR_CASES = 1944,
    LEFT_MATCH_HELD_CASES = 3,
    LEFT_MATCH_OWN_CHANNEL = 1,
    LEFT_MATCH_OTHER_CHANNEL = 2,
    LEFT_MATCH_DUE_TIME = 1000
};

typedef struct left_match_spec {
    uint8_t post_state;
    uint8_t pub_state;
    uint8_t deletion;
    uint8_t flags;
} left_match_spec;

typedef struct left_match_pair_spec {
    uint8_t first_kind;
    uint8_t second_kind;
    uint8_t channel_pair;
    uint8_t higher_first;
    uint8_t post_state;
} left_match_pair_spec;

static posting_content_state left_match_content;
static publications_book left_match_pubs;
static posting_alerts_state left_match_alerts;
static unsigned char left_match_work[POSTING_LEFT_WORK_BYTES];
static uint32_t left_match_pub_count;

static const uint8_t LEFT_MATCH_POST_STATES[3] = {
    EDITORIAL_POST_WITHDRAWN_STATE,
    EDITORIAL_POST_REJECTED_STATE,
    EDITORIAL_POST_APPROVED_STATE
};

static const uint8_t LEFT_MATCH_DELETIONS[6] = {
    POSTING_BOOK_DELETION_NONE,
    POSTING_BOOK_DELETION_RUNS,
    POSTING_BOOK_DELETION_LOST,
    POSTING_BOOK_DELETION_REFUSED,
    POSTING_BOOK_DELETION_NOT_POSSIBLE,
    POSTING_BOOK_DELETION_KEPT
};

static void left_match_make_id(uint8_t target[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t number) {
    memset(target, 0, EDITORIAL_ID_BYTES);
    target[0] = tag;
    target[12] = (uint8_t)((number >> 24u) & 0xFFu);
    target[13] = (uint8_t)((number >> 16u) & 0xFFu);
    target[14] = (uint8_t)((number >> 8u) & 0xFFu);
    target[15] = (uint8_t)(number & 0xFFu);
}

static void left_match_reset(void) {
    memset(&left_match_content, 0, sizeof left_match_content);
    memset(&left_match_pubs, 0, sizeof left_match_pubs);
    memset(&left_match_alerts, 0, sizeof left_match_alerts);
    left_match_pub_count = 0u;
    left_match_pubs.channels[0].channel = LEFT_MATCH_OWN_CHANNEL;
    left_match_pubs.channels[0].enabled = 1u;
    left_match_pubs.channels[1].channel = LEFT_MATCH_OTHER_CHANNEL;
    left_match_pubs.channels[1].enabled = 1u;
    posting_alerts_note_switch(&left_match_alerts, LEFT_MATCH_OWN_CHANNEL, true);
    posting_alerts_note_switch(&left_match_alerts, LEFT_MATCH_OTHER_CHANNEL, true);
}

static posting_sheets_viewer left_match_viewer(void) {
    return (posting_sheets_viewer){
        .goes = {.content = &left_match_content,
                 .held = {.alerts = &left_match_alerts, .channels = left_match_pubs.channels, .now_utc = LEFT_MATCH_DUE_TIME}}
    };
}

static void left_match_add_post(uint32_t slot, uint8_t channel, uint8_t state) {
    posting_content_post *post = &left_match_content.posts[slot];
    *post = (posting_content_post){.used = 1u, .channel = channel, .state = state, .revision = 1u};
    left_match_make_id(post->post_id, 0x10u, slot + 1u);
}

static uint8_t left_match_check_post(ctest_t *test, uint32_t slot, const posting_left_index *left) {
    const posting_content_post *post = &left_match_content.posts[slot];
    const posting_sheets_source source = {.viewer = left->viewer, .content = &left_match_content, .post_state = post->state, .channel = post->channel};
    posting_columns_item item = {.has_post_id = 1u, .state = POSTING_COLUMNS_STATE_NEEDS_YES};
    posting_order_key key = {0};
    const bool is_left = posting_sheets_is_left_post(post->post_id, left->viewer);
    memcpy(item.post_id, post->post_id, EDITORIAL_ID_BYTES);
    (void)posting_sheets_note_state(&item, &source);
    CHECK_EQ_U64(test, posting_left_word(left, post->post_id, POSTING_COLUMNS_STATE_NEEDS_YES), item.state);
    CHECK_EQ_U64(test, posting_left_skip(left, post->post_id) ? 1u : 0u, is_left ? 1u : 0u);
    CHECK_EQ_U64(test, posting_left_key(left, slot, &key) ? 1u : 0u, is_left ? 1u : 0u);
    if (is_left) CHECK_EQ_I64(test, key.rank, item.state == POSTING_COLUMNS_STATE_NOT_SURE ? -POSTING_ORDER_ENDED : 0);
    return item.state;
}

static void left_match_verify(ctest_t *test, uint32_t count, const posting_sheets_viewer *viewer) {
    posting_left_index left;
    uint32_t left_count = 0u;
    posting_left_init(viewer, left_match_work, &left);
    for (uint32_t slot = 0u; slot < count; slot++) {
        (void)left_match_check_post(test, slot, &left);
        left_count += posting_sheets_is_left_post(left_match_content.posts[slot].post_id, viewer) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, left.count, left_count);
}

static left_match_spec left_match_decode_single(uint32_t combo, uint8_t pub_state) {
    const uint32_t flags = combo & 31u;
    const uint32_t rest = combo >> 5u;
    return (left_match_spec){
        .post_state = LEFT_MATCH_POST_STATES[rest / 6u],
        .pub_state = pub_state,
        .deletion = LEFT_MATCH_DELETIONS[rest % 6u],
        .flags = (uint8_t)(flags & 0xFFu)
    };
}

static void left_match_put_single_pub(uint32_t post_slot, const left_match_spec *spec) {
    posting_content_pub *pub = &left_match_content.pubs[left_match_pub_count];
    *pub = (posting_content_pub){
        .used = 1u,
        .channel = (spec->flags & 16u) != 0u ? LEFT_MATCH_OTHER_CHANNEL : LEFT_MATCH_OWN_CHANNEL,
        .state = spec->pub_state,
        .deletion = spec->deletion,
        .is_closed = (spec->flags & 1u) != 0u ? 1u : 0u,
        .is_replaced = (spec->flags & 2u) != 0u ? 1u : 0u,
        .is_call_out = (spec->flags & 4u) != 0u ? 1u : 0u,
        .is_lost = (spec->flags & 8u) != 0u ? 1u : 0u,
        .sent = {.is_under_way = (spec->flags & 4u) != 0u ? 1u : 0u},
        .wait_reason = (spec->flags & 1u) != 0u ? EDITORIAL_WAIT_UNKNOWN : EDITORIAL_WAIT_MANUAL,
        .due_utc = spec->deletion == POSTING_BOOK_DELETION_LOST ? 0 : LEFT_MATCH_DUE_TIME,
        .revision = 1u
    };
    left_match_make_id(pub->post_id, 0x10u, post_slot + 1u);
    left_match_make_id(pub->pub_id, 0x30u, left_match_pub_count + 1u);
    left_match_pub_count += 1u;
}

static void left_match_check_pub_state(ctest_t *test, uint8_t pub_state) {
    const posting_sheets_viewer viewer = left_match_viewer();
    uint32_t cases = 0u;
    left_match_reset();
    for (uint32_t combo = 0u; combo < LEFT_MATCH_SINGLE_CASES; combo++) {
        const left_match_spec spec = left_match_decode_single(combo, pub_state);
        left_match_add_post(cases, LEFT_MATCH_OWN_CHANNEL, spec.post_state);
        left_match_put_single_pub(cases, &spec);
        cases += 1u;
    }
    CHECK_EQ_U64(test, cases, 576u);
    left_match_verify(test, cases, &viewer);
}

static void left_match_single_due(ctest_t *test) {
    left_match_check_pub_state(test, EDITORIAL_PUB_DUE_STATE);
}

static void left_match_single_in_flight(ctest_t *test) {
    left_match_check_pub_state(test, EDITORIAL_PUB_IN_FLIGHT_STATE);
}

static void left_match_single_live(ctest_t *test) {
    left_match_check_pub_state(test, EDITORIAL_PUB_LIVE_STATE);
}

static void left_match_single_failed(ctest_t *test) {
    left_match_check_pub_state(test, EDITORIAL_PUB_FAILED_STATE);
}

static void left_match_single_unknown(ctest_t *test) {
    left_match_check_pub_state(test, EDITORIAL_PUB_UNKNOWN_STATE);
}

static void left_match_single_waits(ctest_t *test) {
    left_match_check_pub_state(test, EDITORIAL_PUB_WAITS_PERSON_STATE);
}

static void left_match_put_kind_pub(uint32_t post_slot, uint8_t kind, uint8_t channel, uint32_t revision) {
    posting_content_pub *pub = &left_match_content.pubs[left_match_pub_count];
    if (kind >= 6u) {
        *pub = (posting_content_pub){.used = 1u, .channel = channel, .revision = revision,
                                     .state = kind == 8u ? EDITORIAL_PUB_DUE_STATE : EDITORIAL_PUB_UNKNOWN_STATE,
                                     .sent = {.is_under_way = kind == 8u ? 1u : 0u}, .due_utc = kind == 7u ? 0 : LEFT_MATCH_DUE_TIME};
    } else {
        *pub = (posting_content_pub){.used = 1u, .channel = channel, .state = EDITORIAL_PUB_LIVE_STATE,
                                     .deletion = LEFT_MATCH_DELETIONS[kind], .revision = revision};
    }
    left_match_make_id(pub->post_id, 0x10u, post_slot + 1u);
    left_match_make_id(pub->pub_id, 0x30u, left_match_pub_count + 1u);
    left_match_pub_count += 1u;
}

static left_match_pair_spec left_match_decode_pair(uint32_t combo) {
    const uint32_t post_idx = combo % 3u;
    const uint32_t rev_idx = (combo / 3u) % 2u;
    const uint32_t chan_idx = (combo / 6u) % 4u;
    const uint32_t pair_idx = combo / 24u;
    return (left_match_pair_spec){
        .first_kind = (uint8_t)((pair_idx / LEFT_MATCH_PAIR_KINDS) & 0xFFu),
        .second_kind = (uint8_t)((pair_idx % LEFT_MATCH_PAIR_KINDS) & 0xFFu),
        .channel_pair = (uint8_t)(chan_idx & 0xFFu),
        .higher_first = (uint8_t)(rev_idx & 0xFFu),
        .post_state = LEFT_MATCH_POST_STATES[post_idx]
    };
}

static void left_match_pairs_weighing(ctest_t *test) {
    const posting_sheets_viewer viewer = left_match_viewer();
    uint32_t cases = 0u;
    left_match_reset();
    for (uint32_t combo = 0u; combo < LEFT_MATCH_PAIR_CASES; combo++) {
        const left_match_pair_spec spec = left_match_decode_pair(combo);
        const uint8_t first_channel = (spec.channel_pair & 2u) != 0u ? LEFT_MATCH_OTHER_CHANNEL : LEFT_MATCH_OWN_CHANNEL;
        const uint8_t second_channel = (spec.channel_pair & 1u) != 0u ? LEFT_MATCH_OTHER_CHANNEL : LEFT_MATCH_OWN_CHANNEL;
        const uint32_t first_rev = spec.higher_first != 0u ? 2u : 1u;
        const uint32_t second_rev = spec.higher_first != 0u ? 1u : 2u;
        left_match_add_post(cases, LEFT_MATCH_OWN_CHANNEL, spec.post_state);
        left_match_put_kind_pub(cases, spec.first_kind, first_channel, first_rev);
        left_match_put_kind_pub(cases, spec.second_kind, second_channel, second_rev);
        cases += 1u;
    }
    CHECK_EQ_U64(test, cases, 1944u);
    left_match_verify(test, cases, &viewer);
}

static void left_match_deletion_runs_held(ctest_t *test) {
    const posting_sheets_viewer viewer = left_match_viewer();
    posting_left_index left;
    left_match_reset();
    posting_alerts_note_switch(&left_match_alerts, LEFT_MATCH_OWN_CHANNEL, false);
    left_match_add_post(0u, LEFT_MATCH_OWN_CHANNEL, EDITORIAL_POST_WITHDRAWN_STATE);
    left_match_put_kind_pub(0u, 1u, LEFT_MATCH_OWN_CHANNEL, 1u);
    left_match_add_post(1u, LEFT_MATCH_OTHER_CHANNEL, EDITORIAL_POST_WITHDRAWN_STATE);
    left_match_put_kind_pub(1u, 1u, LEFT_MATCH_OTHER_CHANNEL, 1u);
    left_match_add_post(2u, LEFT_MATCH_OWN_CHANNEL, EDITORIAL_POST_WITHDRAWN_STATE);
    left_match_put_kind_pub(2u, 1u, LEFT_MATCH_OTHER_CHANNEL, 1u);
    left_match_verify(test, LEFT_MATCH_HELD_CASES, &viewer);
    posting_left_init(&viewer, left_match_work, &left);
    CHECK_EQ_U64(test, left_match_check_post(test, 0u, &left), POSTING_COLUMNS_STATE_STILL_ONLINE);
    CHECK_EQ_U64(test, left_match_check_post(test, 1u, &left), POSTING_COLUMNS_STATE_TAKEN_BACK);
    CHECK_EQ_U64(test, left_match_check_post(test, 2u, &left), POSTING_COLUMNS_STATE_NEEDS_YES);
}

CTEST_SUITE("posting_left_match",
            {"left_match_single_due", left_match_single_due},
            {"left_match_single_in_flight", left_match_single_in_flight},
            {"left_match_single_live", left_match_single_live},
            {"left_match_single_failed", left_match_single_failed},
            {"left_match_single_unknown", left_match_single_unknown},
            {"left_match_single_waits", left_match_single_waits},
            {"left_match_pairs_weighing", left_match_pairs_weighing},
            {"left_match_deletion_runs_held", left_match_deletion_runs_held})
