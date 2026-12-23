#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

enum { QUICK_NUMBER_BYTES = 7, QUICK_REVISIONS = 5 };

static const char QUICK_OWN[] = "home:77";
static const char QUICK_OTHER[] = "home:42";

typedef struct quick_landing {
    const char *number;
    uint8_t revision;
    uint8_t actor;
} quick_landing;

static void quick_pub(uint8_t revision, uint8_t dest[EDITORIAL_ID_BYTES]) { pub_follow_bench_id(dest, 0x30u, revision); }

static void quick_open(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    pub_follow_bench_id(post_id, 0x10u, 1u);
    pub_follow_bench_seed_post(post_id, post_id, QUICK_REVISIONS, EDITORIAL_POST_APPROVED_STATE);
}

static void quick_ask(ctest_t *test, uint8_t revision, uint8_t old_revision, uint8_t operation) {
    editorial_pub_follow_op event = {.revision = revision, .operation = operation, .channel = 1u, .remote_id_bytes = QUICK_NUMBER_BYTES};
    unsigned char bytes[sizeof event + QUICK_NUMBER_BYTES];
    quick_pub(revision, event.pub_id);
    quick_pub(old_revision, event.old_pub_id);
    pub_follow_bench_id(event.post_id, 0x10u, 1u);
    memcpy(bytes, &event, sizeof event);
    memcpy(bytes + sizeof event, QUICK_OWN, QUICK_NUMBER_BYTES);
    CHECK_EQ_U64(test, pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_OP, bytes, sizeof bytes), EVTEST_OK);
}

static void quick_land(ctest_t *test, quick_landing landing) {
    editorial_pub_live event = {.live_utc = 1800000000, .channel = 1u, .actor = landing.actor, .confirmed = 1u, .remote_id_bytes = QUICK_NUMBER_BYTES};
    unsigned char bytes[sizeof event + QUICK_NUMBER_BYTES];
    quick_pub(landing.revision, event.pub_id);
    memcpy(bytes, &event, sizeof event);
    memcpy(bytes + sizeof event, landing.number, QUICK_NUMBER_BYTES);
    CHECK_EQ_U64(test, pub_follow_bench_step(EDITORIAL_PUB_LIVE, bytes, sizeof bytes), EVTEST_OK);
}

static uint8_t quick_mark(uint8_t revision) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const pub_follow_mark *mark;
    quick_pub(revision, pub_id);
    mark = pub_follow_mark_for(pub_follow_bench_follow(), pub_id, 1u);
    return mark == NULL ? 0u : mark->state;
}

static bool quick_changes(uint8_t revision, uint8_t old_revision) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t old_id[EDITORIAL_ID_BYTES];
    const pub_follow_action *action;
    quick_pub(revision, pub_id);
    quick_pub(old_revision, old_id);
    action = pub_follow_action_for(pub_follow_bench_follow(), pub_id, 1u);
    return action != NULL && memcmp(action->old_pub_id, old_id, EDITORIAL_ID_BYTES) == 0;
}

static uint32_t quick_closed(uint8_t revision) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint32_t count = 0;
    quick_pub(revision, pub_id);
    for (uint32_t index = 0; index < pub_follow_bench_outputs(); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        editorial_pub_follow_closed event;
        if (!pub_follow_bench_output(index, &head, &payload) || head.kind != EDITORIAL_PUB_FOLLOW_CLOSED) continue;
        memcpy(&event, payload, sizeof event);
        if (event.reason == EDITORIAL_FOLLOW_CLOSED_SUPERSEDED && memcmp(event.pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) count += 1u;
    }
    return count;
}

static void t_quick_waiting_changes_follow_the_one_that_landed(ctest_t *test) {
    quick_open(test);
    quick_ask(test, 2u, 1u, EDITORIAL_FOLLOW_OP_EDIT);
    quick_ask(test, 3u, 1u, EDITORIAL_FOLLOW_OP_EDIT);
    quick_ask(test, 4u, 1u, EDITORIAL_FOLLOW_OP_EDIT);
    quick_land(test, (quick_landing){QUICK_OWN, 2u, EDITORIAL_PUB_ACTOR_SYSTEM});
    CHECK_EQ_U64(test, quick_closed(1u), 1u);
    CHECK(test, quick_changes(3u, 2u) && quick_changes(4u, 2u));
    quick_land(test, (quick_landing){QUICK_OWN, 3u, EDITORIAL_PUB_ACTOR_SYSTEM});
    CHECK_EQ_U64(test, quick_closed(2u), 1u);
    CHECK(test, quick_changes(3u, 2u) && quick_changes(4u, 3u));
    CHECK(test, quick_mark(1u) == PUB_FOLLOW_MARK_SUPERSEDED && quick_mark(2u) == PUB_FOLLOW_MARK_SUPERSEDED);
    CHECK(test, quick_mark(3u) == 0u && quick_mark(4u) == 0u);
}

static void t_quick_a_change_found_late_is_closed_itself(ctest_t *test) {
    quick_open(test);
    quick_ask(test, 2u, 1u, EDITORIAL_FOLLOW_OP_EDIT);
    quick_ask(test, 3u, 1u, EDITORIAL_FOLLOW_OP_EDIT);
    quick_land(test, (quick_landing){QUICK_OWN, 3u, EDITORIAL_PUB_ACTOR_SYSTEM});
    CHECK(test, quick_closed(1u) == 1u && quick_changes(2u, 1u));
    quick_land(test, (quick_landing){QUICK_OWN, 2u, EDITORIAL_PUB_ACTOR_SYSTEM});
    CHECK(test, quick_closed(2u) == 1u && quick_closed(1u) == 0u && quick_closed(3u) == 0u);
}

static void t_quick_a_change_found_while_the_newest_is_deleted(ctest_t *test) {
    quick_open(test);
    quick_ask(test, 2u, 1u, EDITORIAL_FOLLOW_OP_EDIT);
    quick_ask(test, 3u, 3u, EDITORIAL_FOLLOW_OP_DELETE);
    quick_land(test, (quick_landing){QUICK_OWN, 2u, EDITORIAL_PUB_ACTOR_SYSTEM});
    CHECK(test, quick_closed(2u) == 1u && quick_closed(3u) == 0u);
}

static void t_quick_another_message_stays_apart(ctest_t *test) {
    quick_open(test);
    quick_ask(test, 2u, 1u, EDITORIAL_FOLLOW_OP_EDIT);
    quick_ask(test, 3u, 1u, EDITORIAL_FOLLOW_OP_EDIT);
    quick_land(test, (quick_landing){QUICK_OTHER, 2u, EDITORIAL_PUB_ACTOR_SYSTEM});
    CHECK(test, quick_changes(3u, 1u));
    quick_land(test, (quick_landing){QUICK_OWN, 3u, EDITORIAL_PUB_ACTOR_SYSTEM});
    CHECK(test, quick_closed(2u) == 0u && quick_mark(2u) == 0u);
    quick_land(test, (quick_landing){QUICK_OTHER, 2u, EDITORIAL_PUB_ACTOR_SYSTEM});
    CHECK(test, quick_closed(2u) == 0u);
}

CTEST_SUITE("pub_follow_quick",
            {"waiting_changes_follow_the_one_that_landed", t_quick_waiting_changes_follow_the_one_that_landed},
            {"a_change_found_late_is_closed_itself", t_quick_a_change_found_late_is_closed_itself},
            {"a_change_found_while_the_newest_is_deleted", t_quick_a_change_found_while_the_newest_is_deleted},
            {"another_message_stays_apart", t_quick_another_message_stays_apart})
