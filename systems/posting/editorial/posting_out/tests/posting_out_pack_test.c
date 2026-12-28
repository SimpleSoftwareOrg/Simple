#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum {
    POSTING_OUT_PACK_CHANNEL = 3,
    POSTING_OUT_PACK_OTHER = 4,
    POSTING_OUT_PACK_START = 1800007200,
    POSTING_OUT_PACK_DUE = 1800003600
};

static posting_content_state posting_out_pack_state;
static const uint8_t POSTING_OUT_PACK_POST[EDITORIAL_ID_BYTES] = {9};
static const uint8_t POSTING_OUT_PACK_EVENT[EDITORIAL_ID_BYTES] = {7};

static void posting_out_pack_post(ctest_t *test, uint32_t revision, uint8_t state) {
    const editorial_post_drafted fact = {.post_id = {9}, .event_id = {7}, .event_start_utc = POSTING_OUT_PACK_START,
                                         .revision = revision, .text_bytes = 4, .channel = POSTING_OUT_PACK_CHANNEL,
                                         .brand = 1, .lang = {'e', 'n'}};
    CHECK(test, posting_content_kit_post(&posting_out_pack_state, &fact, "Text"));
    posting_out_pack_state.posts[0].state = state;
}

static void posting_out_pack_open(ctest_t *test, uint32_t revision, uint8_t state) {
    memset(&posting_out_pack_state, 0, sizeof posting_out_pack_state);
    CHECK(test, posting_content_kit_event(&posting_out_pack_state, POSTING_OUT_PACK_EVENT, POSTING_OUT_PACK_START));
    posting_out_pack_post(test, revision, state);
}

static posting_content_pub *posting_out_pack_pub(void) {
    return &posting_out_pack_state.pubs[0];
}

static void posting_out_pack_set_pub(uint32_t revision, uint8_t mode, uint8_t state) {
    *posting_out_pack_pub() = (posting_content_pub){.pub_id = {1}, .post_id = {9}, .revision = revision,
        .channel = POSTING_OUT_PACK_CHANNEL, .used = 1u, .mode = mode, .state = state, .due_utc = POSTING_OUT_PACK_DUE};
}

static void t_an_open_pack_of_an_older_text_is_handed(ctest_t *test) {
    posting_out_pack_open(test, 2u, EDITORIAL_POST_SCHEDULED_STATE);
    posting_out_pack_set_pub(1u, EDITORIAL_MODE_MANUAL, POSTING_BOOK_PUB_DUE);
    CHECK(test, posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    CHECK(test, posting_out_has_open_pack(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    posting_out_pack_pub()->state = POSTING_BOOK_PUB_WAITS;
    posting_out_pack_pub()->wait_reason = POSTING_BOOK_WAIT_MANUAL;
    CHECK(test, posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    CHECK(test, posting_out_has_open_pack(&posting_out_pack_state, POSTING_OUT_PACK_POST));
}

static void t_a_pack_of_the_same_or_other_text_is_not_older(ctest_t *test) {
    posting_out_pack_open(test, 2u, EDITORIAL_POST_SCHEDULED_STATE);
    posting_out_pack_set_pub(2u, EDITORIAL_MODE_API, POSTING_BOOK_PUB_DUE);
    CHECK(test, !posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    posting_out_pack_set_pub(3u, EDITORIAL_MODE_MANUAL, POSTING_BOOK_PUB_DUE);
    CHECK(test, !posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    posting_out_pack_set_pub(1u, EDITORIAL_MODE_MANUAL, POSTING_BOOK_PUB_DUE);
    posting_out_pack_pub()->channel = POSTING_OUT_PACK_OTHER;
    CHECK(test, !posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    posting_out_pack_pub()->channel = POSTING_OUT_PACK_CHANNEL;
    posting_out_pack_pub()->post_id[0] = 8u;
    CHECK(test, !posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
}

static void t_a_closed_or_settled_pack_is_not_open(ctest_t *test) {
    posting_out_pack_open(test, 2u, EDITORIAL_POST_SCHEDULED_STATE);
    posting_out_pack_set_pub(1u, EDITORIAL_MODE_MANUAL, POSTING_BOOK_PUB_DUE);
    posting_out_pack_pub()->is_closed = 1u;
    CHECK(test, !posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    CHECK(test, !posting_out_has_open_pack(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    posting_out_pack_pub()->is_closed = 0u;
    posting_out_pack_pub()->state = POSTING_BOOK_PUB_LIVE;
    CHECK(test, !posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    posting_out_pack_pub()->state = POSTING_BOOK_PUB_FAILED;
    CHECK(test, !posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    posting_out_pack_pub()->state = POSTING_BOOK_PUB_WAITS;
    posting_out_pack_pub()->wait_reason = POSTING_BOOK_WAIT_DESK_CONTENT;
    CHECK(test, !posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
}

static void t_a_handed_pack_of_an_api_channel_is_found(ctest_t *test) {
    posting_out_pack_open(test, 2u, EDITORIAL_POST_SCHEDULED_STATE);
    posting_out_pack_set_pub(1u, EDITORIAL_MODE_API, POSTING_BOOK_PUB_DUE);
    CHECK(test, !posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    posting_out_pack_pub()->is_handed = 1u;
    CHECK(test, posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    posting_out_pack_pub()->mode = EDITORIAL_MODE_DESK;
    CHECK(test, posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
}

static void t_a_change_of_an_online_post_is_no_pack(ctest_t *test) {
    posting_out_pack_open(test, 2u, EDITORIAL_POST_APPROVED_STATE);
    posting_out_pack_set_pub(1u, EDITORIAL_MODE_API, POSTING_BOOK_PUB_DUE);
    posting_out_pack_pub()->is_handed = 1u;
    CHECK(test, posting_out_has_open_pack(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    posting_out_pack_pub()->due_utc = 0;
    CHECK(test, !posting_out_has_open_pack(&posting_out_pack_state, POSTING_OUT_PACK_POST));
}

static void t_a_draft_or_withdrawn_post_has_no_handed_pack(ctest_t *test) {
    posting_out_pack_open(test, 2u, EDITORIAL_POST_DRAFT);
    posting_out_pack_set_pub(1u, EDITORIAL_MODE_MANUAL, POSTING_BOOK_PUB_DUE);
    CHECK(test, !posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    posting_out_pack_state.posts[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    CHECK(test, !posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    posting_out_pack_state.posts[0].state = EDITORIAL_POST_APPROVED_STATE;
    CHECK(test, posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
    CHECK(test, !posting_out_is_handed(NULL, POSTING_OUT_PACK_POST));
    CHECK(test, !posting_out_is_handed(&posting_out_pack_state, NULL));
}

static void t_a_pack_in_the_last_row_is_found(ctest_t *test) {
    posting_out_pack_open(test, 2u, EDITORIAL_POST_SCHEDULED_STATE);
    posting_out_pack_state.pubs[POSTING_CONTENT_PUBS_CAP - 1u] = (posting_content_pub){.pub_id = {9}, .post_id = {9},
        .revision = 1u, .channel = POSTING_OUT_PACK_CHANNEL, .used = 1u, .mode = EDITORIAL_MODE_MANUAL,
        .state = POSTING_BOOK_PUB_DUE, .due_utc = POSTING_OUT_PACK_DUE};
    CHECK(test, posting_out_is_handed(&posting_out_pack_state, POSTING_OUT_PACK_POST));
}

CTEST_SUITE("posting_out_pack",
            {"an_open_pack_of_an_older_text_is_handed", t_an_open_pack_of_an_older_text_is_handed},
            {"a_pack_of_the_same_or_other_text_is_not_older", t_a_pack_of_the_same_or_other_text_is_not_older},
            {"a_closed_or_settled_pack_is_not_open", t_a_closed_or_settled_pack_is_not_open},
            {"a_handed_pack_of_an_api_channel_is_found", t_a_handed_pack_of_an_api_channel_is_found},
            {"a_change_of_an_online_post_is_no_pack", t_a_change_of_an_online_post_is_no_pack},
            {"a_draft_or_withdrawn_post_has_no_handed_pack", t_a_draft_or_withdrawn_post_has_no_handed_pack},
            {"a_pack_in_the_last_row_is_found", t_a_pack_in_the_last_row_is_found})
