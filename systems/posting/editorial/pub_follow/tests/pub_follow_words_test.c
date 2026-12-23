#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

static void t_words_name_every_stage_of_a_follow(ctest_t *test) {
    static const char *const edits[9] = {NULL, "follow=edit_pending", "follow=edit_in_flight", "follow=edit_applied",
                                         "follow=edit_failed", "follow=edit_unknown", "follow=manual_remove",
                                         "follow=edit_withdrawn", "follow=unknown"};
    static pub_follow_state follow;
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {0x30u, 1u};
    memset(&follow, 0, sizeof follow);
    CHECK(test, pub_follow_word(&follow, pub_id, 1u) == NULL);
    memcpy(follow.actions[0].pub_id, pub_id, EDITORIAL_ID_BYTES);
    follow.actions[0].channel = 1u;
    follow.actions[0].operation = CHANNELS_OP_EDIT;
    follow.action_count = 1u;
    for (uint8_t status = 1u; status < 9u; status++) {
        follow.actions[0].status = status;
        CHECK_EQ_STR(test, pub_follow_word(&follow, pub_id, 1u), edits[status]);
    }
    follow.actions[0].operation = CHANNELS_OP_DELETE;
    follow.actions[0].status = 7u;
    CHECK_EQ_STR(test, pub_follow_word(&follow, pub_id, 1u), "follow=withdrawn");
    CHECK(test, pub_follow_word(&follow, pub_id, 2u) == NULL);
}

CTEST_SUITE("pub_follow_words", {"name_every_stage_of_a_follow", t_words_name_every_stage_of_a_follow})
