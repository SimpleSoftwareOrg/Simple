#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"

static publications_record case_record(void) {
    publications_record record = {.due_utc = 1800000000, .revision = 3u, .channel = 4u, .mode = EDITORIAL_MODE_API, .state = EDITORIAL_PUB_DUE_STATE};
    memset(record.pub_id, 0x11, sizeof record.pub_id);
    memset(record.post_id, 0x22, sizeof record.post_id);
    return record;
}

static void t_the_state_names_the_next_step(ctest_t *test) {
    posts_entry entry = {.state = EDITORIAL_POST_DRAFT};
    CHECK_EQ_U64(test, resolve_case_next_step(&entry), RESOLVE_WORDS_NEXT_APPROVE);
    entry.state = EDITORIAL_POST_STALE_STATE;
    CHECK_EQ_U64(test, resolve_case_next_step(&entry), RESOLVE_WORDS_NEXT_EDIT);
    entry.state = EDITORIAL_POST_APPROVED_STATE;
    CHECK_EQ_U64(test, resolve_case_next_step(&entry), RESOLVE_WORDS_NEXT_NONE);
}

static void t_a_second_send_is_refused_with_its_reason(ctest_t *test) {
    resolve_words_case words = {.is_edit = 1u, .is_withdrawn = 1u, .is_newer = 1u};
    CHECK_EQ_U64(test, resolve_case_no_second_send(&words, EDITORIAL_MODE_API), RESOLVE_WORDS_NO_EDIT_AGAIN);
    words.is_edit = 0;
    CHECK_EQ_U64(test, resolve_case_no_second_send(&words, EDITORIAL_MODE_DESK), RESOLVE_WORDS_NO_DESK_AGAIN);
    CHECK_EQ_U64(test, resolve_case_no_second_send(&words, EDITORIAL_MODE_API), RESOLVE_WORDS_NO_WITHDRAWN);
    words.is_withdrawn = 0;
    CHECK_EQ_U64(test, resolve_case_no_second_send(&words, EDITORIAL_MODE_API), RESOLVE_WORDS_NO_NEWER);
    words.is_newer = 0;
    CHECK_EQ_U64(test, resolve_case_no_second_send(&words, EDITORIAL_MODE_API), RESOLVE_WORDS_NO_CLEAR);
}

static void t_the_events_name_the_same_send(ctest_t *test) {
    const publications_record record = case_record();
    const editorial_pub_due_wanted again = resolve_case_due_again(&record);
    const editorial_pub_failed_report left = resolve_case_left(&record, 7u);
    CHECK(test, memcmp(again.pub_id, record.pub_id, sizeof again.pub_id) == 0 && memcmp(again.post_id, record.post_id, sizeof again.post_id) == 0);
    CHECK_EQ_I64(test, again.due_utc, record.due_utc);
    CHECK_EQ_U64(test, again.revision, 3u);
    CHECK_EQ_U64(test, again.channel, 4u);
    CHECK_EQ_U64(test, again.mode, EDITORIAL_MODE_API);
    CHECK_EQ_U64(test, again.actor, EDITORIAL_PUB_ACTOR_PERSON);
    CHECK(test, memcmp(left.pub_id, record.pub_id, sizeof left.pub_id) == 0);
    CHECK_EQ_U64(test, left.person, 7u);
    CHECK_EQ_U64(test, left.channel, 4u);
    CHECK(test, left.actor == EDITORIAL_PUB_ACTOR_PERSON && left.sender == EDITORIAL_PUB_ACTOR_PERSON);
}

static void t_a_found_message_names_the_publication(ctest_t *test) {
    const publications_record record = case_record();
    const editorial_pub_live_report online = resolve_case_online(&record, 7u, 1800000500);
    CHECK(test, memcmp(online.pub_id, record.pub_id, sizeof online.pub_id) == 0);
    CHECK_EQ_I64(test, online.live_utc, 1800000500);
    CHECK_EQ_U64(test, online.person, 7u);
    CHECK_EQ_U64(test, online.channel, 4u);
    CHECK_EQ_U64(test, online.actor, EDITORIAL_PUB_ACTOR_PERSON);
    CHECK_EQ_U64(test, online.sender, EDITORIAL_PUB_ACTOR_PERSON);
}

static void t_a_new_deletion_names_the_same_change(ctest_t *test) {
    pub_follow_action action = {.revision = 5u, .channel = 4u, .remote_id_bytes = 3u};
    editorial_pub_follow_op event;
    memset(action.pub_id, 0x11, sizeof action.pub_id);
    memset(action.old_pub_id, 0x33, sizeof action.old_pub_id);
    memset(action.post_id, 0x22, sizeof action.post_id);
    event = resolve_case_delete_again(&action);
    CHECK(test, memcmp(event.pub_id, action.pub_id, sizeof event.pub_id) == 0);
    CHECK(test, memcmp(event.old_pub_id, action.old_pub_id, sizeof event.old_pub_id) == 0);
    CHECK(test, memcmp(event.post_id, action.post_id, sizeof event.post_id) == 0);
    CHECK_EQ_U64(test, event.operation, EDITORIAL_FOLLOW_OP_DELETE);
    CHECK_EQ_U64(test, event.revision, 5u);
    CHECK_EQ_U64(test, event.channel, 4u);
    CHECK_EQ_U64(test, event.remote_id_bytes, 3u);
}

static char resolve_case_room[256];
static sent_words_event resolve_case_event;
static resolve_words_case resolve_case_words;
static posting_when_answer resolve_case_answer;

static void t_base_words_and_time_over(ctest_t *test) {
    static publications_record record;
    const posting_when_moment due = {.utc = 1800000000};
    posting_view_buf buf = {.data = resolve_case_room, .cap = sizeof resolve_case_room - 1u};
    uint8_t event_id[EDITORIAL_ID_BYTES] = {1u};
    resolve_case_clock clock = {.event_id = event_id, .missed_limit = 3600u};
    record = case_record();
    resolve_case_answer = (posting_when_answer){.due = due, .now_utc = 1800000500, .start = {.utc = 1800000100}};
    memset(&resolve_case_event, 0, sizeof resolve_case_event);
    resolve_case_init_words(&record, 1800000500, &due, &resolve_case_words);
    resolve_case_words.event = &resolve_case_event;
    CHECK_EQ_U64(test, resolve_case_words.is_edit, 0u);
    CHECK_EQ_U64(test, resolve_case_words.is_withdrawn, 1u);
    CHECK_EQ_U64(test, resolve_case_words.is_newer, 1u);
    CHECK(test, resolve_case_time_over(&buf, &resolve_case_words, &clock, &resolve_case_answer));
    CHECK_EQ_U64(test, resolve_case_answer.outcome, POSTING_WHEN_AFTER_START);
    resolve_case_answer = (posting_when_answer){.due = due, .now_utc = 1800000500, .start = {.utc = 1800005000}};
    buf = (posting_view_buf){.data = resolve_case_room, .cap = sizeof resolve_case_room - 1u};
    CHECK(test, !resolve_case_time_over(&buf, &resolve_case_words, &clock, &resolve_case_answer));
}

static pub_follow_state resolve_case_follow;
static posting_alerts_state resolve_case_alerts;

typedef struct resolve_case_seen_spec {
    uint8_t status;
    uint8_t mark;
    uint8_t reason;
    bool has_alert;
    bool want;
} resolve_case_seen_spec;

static void resolve_case_seed_seen_not_found(const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                             const resolve_case_seen_spec *spec) {
    memset(&resolve_case_follow, 0, sizeof resolve_case_follow);
    memset(&resolve_case_alerts, 0, sizeof resolve_case_alerts);
    resolve_case_follow.action_count = 1u;
    memcpy(resolve_case_follow.actions[0].pub_id, pub_id, EDITORIAL_ID_BYTES);
    resolve_case_follow.actions[0].channel = 4u;
    resolve_case_follow.actions[0].operation = EDITORIAL_FOLLOW_OP_DELETE;
    resolve_case_follow.actions[0].status = spec->status;
    resolve_case_follow.actions[0].reason = EDITORIAL_FOLLOW_ALERT_PERSON;
    resolve_case_follow.mark_count = spec->mark != 0u ? 1u : 0u;
    memcpy(resolve_case_follow.marks[0].pub_id, pub_id, EDITORIAL_ID_BYTES);
    resolve_case_follow.marks[0].channel = 4u;
    resolve_case_follow.marks[0].used = spec->mark != 0u ? 1u : 0u;
    resolve_case_follow.marks[0].state = spec->mark;
    if (!spec->has_alert) return;
    resolve_case_alerts.records[0].active = 1u;
    resolve_case_alerts.records[0].kind = POSTING_ALERT_PUB_ATTENTION;
    resolve_case_alerts.records[0].reason = spec->reason;
    resolve_case_alerts.records[0].channel = 4u;
    memcpy(resolve_case_alerts.records[0].subject, pub_id, EDITORIAL_ID_BYTES);
}

static void t_seen_not_found_distinguished_from_refusal_and_lost(ctest_t *test) {
    static const resolve_case_seen_spec cases[6] = {
        {PUB_FOLLOW_STATUS_FAILED, PUB_FOLLOW_MARK_SEEN, EDITORIAL_FOLLOW_ALERT_PERSON, true, true},
        {PUB_FOLLOW_STATUS_FAILED, 0u, POSTING_ALERT_REASON_DELETE_REFUSED, true, false},
        {PUB_FOLLOW_STATUS_FAILED, PUB_FOLLOW_MARK_SEEN, POSTING_ALERT_REASON_DELETE_REFUSED, true, false},
        {PUB_FOLLOW_STATUS_UNKNOWN, PUB_FOLLOW_MARK_SEEN, EDITORIAL_FOLLOW_ALERT_PERSON, true, false},
        {PUB_FOLLOW_STATUS_PENDING, PUB_FOLLOW_MARK_SEEN, EDITORIAL_FOLLOW_ALERT_PERSON, true, false},
        {PUB_FOLLOW_STATUS_FAILED, PUB_FOLLOW_MARK_SEEN, EDITORIAL_FOLLOW_ALERT_PERSON, false, false}};
    const publications_record record = case_record();
    for (size_t index = 0u; index < 6u; index++) {
        posting_view_buf buf = {.data = resolve_case_room, .cap = sizeof resolve_case_room - 1u};
        change_held_facts held = {.follow = &resolve_case_follow, .alerts = &resolve_case_alerts};
        resolve_case_seed_seen_not_found(record.pub_id, &cases[index]);
        CHECK_EQ_U64(test, resolve_case_seen_not_found(&resolve_case_follow, &resolve_case_alerts,
                                                       record.pub_id, record.channel),
                     cases[index].want);
        CHECK_EQ_U64(test, resolve_case_put_not_found(&buf, &held, &record, false), cases[index].want);
        if (cases[index].want) {
            CHECK(test, strstr(resolve_case_room,
                               "the channel does not find this message, but a person saw it: look there") != NULL);
        }
    }
}

CTEST_SUITE("resolve_case",
            {"seen_not_found_distinguished_from_refusal_and_lost", t_seen_not_found_distinguished_from_refusal_and_lost},
            {"base_words_and_time_over", t_base_words_and_time_over},
            {"the_state_names_the_next_step", t_the_state_names_the_next_step},
            {"a_second_send_is_refused_with_its_reason", t_a_second_send_is_refused_with_its_reason},
            {"the_events_name_the_same_send", t_the_events_name_the_same_send},
            {"a_found_message_names_the_publication", t_a_found_message_names_the_publication},
            {"a_new_deletion_names_the_same_change", t_a_new_deletion_names_the_same_change})
