#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

static bool seen_fold(uint16_t kind, const void *payload, uint32_t len) {
    return pub_follow_bench_fold(kind, payload, len) == EVTEST_OK;
}

static const pub_follow_action *seen_deletion_answered(ctest_t *test, uint8_t actor, uint16_t http_status) {
    const pub_follow_state *state = pub_follow_bench_follow();
    editorial_pub_follow_op remove = {.revision = 2u, .channel = 1u, .operation = EDITORIAL_FOLLOW_OP_DELETE};
    editorial_pub_live live = {.person = 7u, .channel = 1u, .actor = actor};
    channels_ended ended = {.operation = CHANNELS_OP_DELETE, .channel = 1u, .result = CHANNELS_RESULT_LIVE, .http_status = http_status};
    CHECK(test, pub_follow_bench_open());
    pub_follow_bench_id(remove.pub_id, 0x30u, 23u);
    pub_follow_bench_id(remove.old_pub_id, 0x30u, 23u);
    pub_follow_bench_id(remove.post_id, 0x10u, 23u);
    memcpy(live.pub_id, remove.pub_id, EDITORIAL_ID_BYTES);
    memcpy(ended.pub_id, remove.pub_id, EDITORIAL_ID_BYTES);
    CHECK(test, seen_fold(EDITORIAL_PUB_LIVE, &live, sizeof live));
    CHECK(test, pub_follow_mark_for(state, remove.pub_id, 1u) == NULL);
    CHECK(test, pub_follow_seen_by_person(state, remove.pub_id, 1u) == (actor == EDITORIAL_PUB_ACTOR_PERSON));
    CHECK(test, seen_fold(EDITORIAL_PUB_FOLLOW_OP, &remove, sizeof remove));
    CHECK(test, pub_follow_deletion_waits(state, remove.pub_id, 1u));
    CHECK(test, seen_fold(CHANNELS_ENDED, &ended, sizeof ended));
    CHECK(test, !pub_follow_deletion_waits(state, remove.pub_id, 1u));
    return pub_follow_action_for(state, remove.pub_id, 1u);
}

static void t_seen_not_found_is_not_gone_when_a_person_saw_it(ctest_t *test) {
    const pub_follow_state *state = pub_follow_bench_follow();
    const pub_follow_action *action = seen_deletion_answered(test, EDITORIAL_PUB_ACTOR_PERSON, 404u);
    CHECK_EQ_U64(test, action->status, PUB_FOLLOW_STATUS_FAILED);
    CHECK_EQ_U64(test, action->reason, EDITORIAL_FOLLOW_ALERT_PERSON);
    CHECK(test, pub_follow_mark_for(state, action->pub_id, 1u) == NULL);
    CHECK(test, pub_follow_waits_for_a_person(state, action->pub_id, 1u));
    CHECK(test, !pub_follow_may_ask_again(state, action->pub_id, 1u));
    action = seen_deletion_answered(test, EDITORIAL_PUB_ACTOR_PERSON, 400u);
    CHECK_EQ_U64(test, action->status, PUB_FOLLOW_STATUS_FAILED);
    action = seen_deletion_answered(test, EDITORIAL_PUB_ACTOR_PERSON, 200u);
    CHECK_EQ_U64(test, action->status, PUB_FOLLOW_STATUS_WITHDRAWN);
    CHECK_EQ_U64(test, pub_follow_mark_for(state, action->pub_id, 1u)->state, PUB_FOLLOW_MARK_WITHDRAWN);
    action = seen_deletion_answered(test, EDITORIAL_PUB_ACTOR_SYSTEM, 404u);
    CHECK_EQ_U64(test, action->status, PUB_FOLLOW_STATUS_WITHDRAWN);
}

CTEST_SUITE("pub_follow_seen", {"not_found_is_not_gone_when_a_person_saw_it", t_seen_not_found_is_not_gone_when_a_person_saw_it})
