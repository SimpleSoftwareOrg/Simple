#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_write.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

enum { ONLINE_CHANNEL = 1, ONLINE_SINCE_US = 77 };

static const uint8_t ONLINE_PUB[EDITORIAL_ID_BYTES] = {0x30, 1};
static const uint8_t ONLINE_POST[EDITORIAL_ID_BYTES] = {0x10, 1};

static publications_book online_pubs;
static pub_follow_state online_follow;
static pub_marks_state online_marks;
static posting_content_state online_content;
static const posting_view_facts ONLINE_FACTS = {
    .pubs = &online_pubs, .follow = &online_follow, .marks = &online_marks, .content = &online_content};

static void online_message_is_wanted_again(ctest_t *test) {
    pub_follow_action *action;
    memset(&online_pubs, 0, sizeof online_pubs);
    memset(&online_follow, 0, sizeof online_follow);
    memset(&online_marks, 0, sizeof online_marks);
    memset(&online_content, 0, sizeof online_content);
    online_pubs.records[0] = (publications_record){.revision = 1, .state = EDITORIAL_PUB_LIVE_STATE, .channel = ONLINE_CHANNEL};
    memcpy(online_pubs.records[0].pub_id, ONLINE_PUB, EDITORIAL_ID_BYTES);
    memcpy(online_pubs.records[0].post_id, ONLINE_POST, EDITORIAL_ID_BYTES);
    online_pubs.count = 1;
    CHECK(test, posting_pub_index_insert(online_pubs.index, ONLINE_PUB, 0));
    online_content.pubs[0] = (posting_content_pub){.revision = 1, .state = EDITORIAL_PUB_LIVE_STATE, .channel = ONLINE_CHANNEL, .used = 1};
    memcpy(online_content.pubs[0].pub_id, ONLINE_PUB, EDITORIAL_ID_BYTES);
    memcpy(online_content.pubs[0].post_id, ONLINE_POST, EDITORIAL_ID_BYTES);
    action = pub_follow_alloc_action(&online_follow, ONLINE_PUB, ONLINE_CHANNEL);
    action->status = PUB_FOLLOW_STATUS_MANUAL;
    action->reason = EDITORIAL_FOLLOW_ALERT_PERSON;
    action->withdrawn_for = EDITORIAL_FOLLOW_ALERT_PERSON;
    action->wanted_again = 1;
    action->changed_us = ONLINE_SINCE_US;
}

static void online_message_is_gone(void) {
    _Alignas(8) channels_gone gone = {.channel = ONLINE_CHANNEL, .absent_count = 1};
    const ev_selector *marks = &pub_marks_module.selectors[0];
    ev_head head = {.kind = CHANNELS_GONE, .len = sizeof gone, .time_us = 1800000000000000LL};
    memcpy(gone.pub_id, ONLINE_PUB, EDITORIAL_ID_BYTES);
    marks->folds[0].fold(&online_marks, &head, (const unsigned char *)&gone);
}

static bool online_alert_is_moot(uint8_t reason) {
    posting_alert_record alert = {.kind = POSTING_ALERT_PUB_ATTENTION, .channel = ONLINE_CHANNEL, .reason = reason};
    memcpy(alert.subject, ONLINE_PUB, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, ONLINE_POST, EDITORIAL_ID_BYTES);
    return posting_facts_text_is_moot(&ONLINE_FACTS, &alert);
}

static void t_a_post_that_is_wanted_again_hides_only_its_withdrawal(ctest_t *test) {
    online_message_is_wanted_again(test);
    CHECK(test, online_alert_is_moot(EDITORIAL_FOLLOW_ALERT_PERSON));
    CHECK(test, online_alert_is_moot(POSTING_ALERT_REASON_CANNOT_DELETE));
    CHECK(test, !online_alert_is_moot(POSTING_ALERT_REASON_CHANGE_REFUSED));
    CHECK(test, !online_alert_is_moot(POSTING_ALERT_REASON_EVENT));
}

static void t_only_a_message_that_is_online_is_wanted_again(ctest_t *test) {
    online_message_is_wanted_again(test);
    CHECK_EQ_I64(test, posting_facts_wanted_since_us(&ONLINE_FACTS, ONLINE_POST), ONLINE_SINCE_US);
    online_message_is_gone();
    CHECK(test, posting_facts_is_gone(&ONLINE_FACTS, ONLINE_POST));
    CHECK_EQ_I64(test, posting_facts_wanted_since_us(&ONLINE_FACTS, ONLINE_POST), 0);
}

CTEST_SUITE("posting_facts_online",
            {"a_post_that_is_wanted_again_hides_only_its_withdrawal", t_a_post_that_is_wanted_again_hides_only_its_withdrawal},
            {"only_a_message_that_is_online_is_wanted_again", t_only_a_message_that_is_online_is_wanted_again})
