#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

static void t_alert_words_every_kind_has_its_words(ctest_t *test) {
    for (uint8_t kind = 1u; kind <= POSTING_ALERT_MAX; kind++) {
        posting_alert_action action = posting_alerts_action(kind, 1u, true);
        CHECK(test, strcmp(posting_alerts_kind_name(kind), "unknown") != 0);
        CHECK(test, posting_alerts_reason_text(kind, 1u)[0] != '\0');
        CHECK(test, action.name != NULL && action.name[0] != '\0');
    }
}

static void t_alert_words_a_number_that_is_no_kind_is_unknown(ctest_t *test) {
    CHECK_EQ_STR(test, posting_alerts_kind_name(0u), "unknown");
    CHECK_EQ_STR(test, posting_alerts_kind_name(POSTING_ALERT_MAX + 1u), "unknown");
    CHECK_EQ_STR(test, posting_alerts_reason_text(UINT8_MAX, 1u), "unknown");
    CHECK_EQ_STR(test, posting_alerts_reason_text(POSTING_ALERT_DESK_STOPPED, UINT8_MAX), "unknown");
    CHECK_EQ_STR(test, posting_alerts_action(UINT8_MAX, 0u, true).name, "review");
    CHECK_EQ_STR(test, posting_alerts_stop_action_text(UINT8_MAX), "none");
}

static void t_alert_words_without_a_post_the_step_names_the_publication(ctest_t *test) {
    posting_alert_action with_post = posting_alerts_action(POSTING_ALERT_PUB_ATTENTION, 1u, true);
    posting_alert_action without = posting_alerts_action(POSTING_ALERT_PUB_ATTENTION, 1u, false);
    CHECK_EQ_STR(test, with_post.name, "withdraw");
    CHECK_EQ_U64(test, with_post.arg, POSTING_ALERT_ARG_POST);
    CHECK_EQ_STR(test, without.name, "review");
    CHECK_EQ_U64(test, without.arg, POSTING_ALERT_ARG_PUB);
}

static void t_alert_words_every_kind_says_what_ends_it(ctest_t *test) {
    static const uint8_t ends[POSTING_ALERT_MAX + 1] = {0, 1, 3, 2, 4, 4, 3, 3, 3, 0, 0, 3, 0, 1, 1, 1, 0, 3, 0, 1};
    for (uint8_t kind = 0u; kind <= POSTING_ALERT_MAX; kind++) {
        CHECK_EQ_U64(test, posting_alerts_closes_with(kind, POSTING_ALERT_CLOSES_WITH_POST), ends[kind] & 1u);
        CHECK_EQ_U64(test, posting_alerts_closes_with(kind, POSTING_ALERT_CLOSES_WITH_PUB), (ends[kind] >> 1u) & 1u);
        CHECK_EQ_U64(test, posting_alerts_closes_with(kind, POSTING_ALERT_CLOSES_WITH_CHANNEL), (ends[kind] >> 2u) & 1u);
    }
    CHECK(test, !posting_alerts_closes_with(UINT8_MAX, UINT8_MAX));
}

static void t_alert_words_only_a_desk_job_is_for_information(ctest_t *test) {
    for (uint8_t kind = 1u; kind <= POSTING_ALERT_MAX; kind++) {
        uint8_t wanted = kind == POSTING_ALERT_DESK_JOB ? POSTING_ALERT_SEVERITY_INFO : POSTING_ALERT_SEVERITY_PERSON;
        CHECK_EQ_U64(test, posting_alerts_severity(kind), wanted);
    }
    CHECK_EQ_U64(test, posting_alerts_severity(0u), 0u);
    CHECK_EQ_U64(test, posting_alerts_severity(POSTING_ALERT_MAX + 1u), 0u);
}

static void t_alert_words_a_post_that_is_gone_is_looked_for_first(ctest_t *test) {
    CHECK_EQ_STR(test, posting_alerts_action(POSTING_ALERT_POST_GONE, 0u, true).name, "show");
    CHECK_EQ_STR(test, posting_alerts_action(POSTING_ALERT_REJECTED_AFTER, 0u, true).name, "show");
    CHECK(test, strncmp(posting_alerts_advice(POSTING_ALERT_POST_GONE), "open the channel and look", 25u) == 0);
    CHECK(test, strncmp(posting_alerts_advice(POSTING_ALERT_REJECTED_AFTER), "open the channel and look", 25u) == 0);
}

static void t_alert_words_a_changed_address_asks_for_an_edit(ctest_t *test) {
    posting_alert_action action = posting_alerts_action(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_ADDRESS, true);
    CHECK_EQ_STR(test, action.name, "edit");
    CHECK_EQ_U64(test, action.arg, POSTING_ALERT_ARG_POST);
}

static void t_alert_words_a_changed_event_is_shown_not_deleted(ctest_t *test) {
    posting_alert_action action = posting_alerts_action(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_EVENT, true);
    CHECK_EQ_STR(test, action.name, "show");
    CHECK_EQ_U64(test, action.arg, POSTING_ALERT_ARG_POST);
    CHECK_EQ_STR(test, posting_alerts_reason_text(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_EVENT), "the event of a live post changed");
    CHECK_EQ_STR(test, posting_alerts_reason_text(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_ATTENTION_MAX + 1u), "unknown");
}

static void t_alert_words_a_failed_renewal_counts_as_a_halted_channel(ctest_t *test) {
    CHECK_EQ_U64(test, posting_alerts_stop_kind(POSTING_ALERT_REFRESH_FAILED), POSTING_ALERT_CHANNEL_HALTED);
    CHECK_EQ_U64(test, posting_alerts_stop_kind(POSTING_ALERT_POST_MISSED), POSTING_ALERT_POST_MISSED);
}

static void t_alert_words_a_lost_answer_names_the_step_that_settles_it(ctest_t *test) {
    posting_alert_action sent = posting_alerts_action(POSTING_ALERT_PUB_WAIT, 2u, true);
    posting_alert_action deleted = posting_alerts_action(POSTING_ALERT_UNKNOWN_GAVE_UP, 0u, true);
    CHECK_EQ_STR(test, sent.name, "resolve");
    CHECK_EQ_U64(test, sent.arg, POSTING_ALERT_ARG_PUB);
    CHECK_EQ_STR(test, posting_alerts_reason_text(POSTING_ALERT_PUB_WAIT, 2u),
                 "the channel gave no clear answer; the post may be online");
    CHECK_EQ_STR(test, deleted.name, "resolve");
    CHECK_EQ_U64(test, deleted.arg, POSTING_ALERT_ARG_PUB);
    CHECK_EQ_STR(test, posting_alerts_reason_text(POSTING_ALERT_UNKNOWN_GAVE_UP, 0u),
                 "the channel's answer to a deletion was lost");
    CHECK_EQ_STR(test, posting_alerts_advice(POSTING_ALERT_UNKNOWN_GAVE_UP),
                 "look at the channel: if the old message is still there, delete it by hand; then call resolve with outcome not_online");
}

static void t_alert_words_being_online_answers_a_wait_but_no_change(ctest_t *test) {
    for (uint8_t reason = 1u; reason <= POSTING_ALERT_REASON_ATTENTION_MAX; reason++) {
        bool is_story = reason == POSTING_ALERT_REASON_NO_IMAGE || reason == POSTING_ALERT_REASON_MANY_IMAGES;
        CHECK_EQ_U64(test, posting_alerts_stays_while_online(POSTING_ALERT_PUB_ATTENTION, reason), !is_story);
        CHECK(test, posting_alerts_stays_while_online(POSTING_ALERT_UNKNOWN_GAVE_UP, reason));
        CHECK(test, !posting_alerts_stays_while_online(POSTING_ALERT_PUB_WAIT, reason));
    }
}

static void t_alert_words_a_refusal_says_what_is_still_online(ctest_t *test) {
    CHECK_EQ_STR(test, posting_alerts_reason_text(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_DELETE_REFUSED),
                 "still online, to be deleted there by hand: the channel refused to delete it");
    CHECK_EQ_STR(test, posting_alerts_reason_text(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_CHANGE_REFUSED),
                 "the channel refused to change it: the old text is still online, unless the message is gone");
    CHECK_EQ_STR(test, posting_alerts_reason_text(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_PLACE_MOVED),
                 "still online, to be deleted there by hand: this channel has another destination since it went out");
    CHECK_EQ_STR(test, posting_alerts_reason_text(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_CANNOT_DELETE),
                 "still online: Simple has deleted nothing, delete it there by hand; this channel can no longer delete");
    CHECK_EQ_STR(test, posting_alerts_action(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_DELETE_REFUSED, true).name, "withdraw");
}

static void t_alert_words_shared_lost_and_seen_sentences(ctest_t *test) {
    CHECK_EQ_STR(test, posting_alerts_lost_answer_words(false),
                 "the channel gave no clear answer; the post may be online");
    CHECK_EQ_STR(test, posting_alerts_lost_answer_words(true),
                 "the channel's answer was lost; the old text is online, the new one may be");
    CHECK_EQ_STR(test, posting_alerts_seen_not_found_words(),
                 "the channel does not find this message, but a person saw it: look there");
    CHECK_EQ_STR(test, posting_alerts_reason_text(POSTING_ALERT_PUB_WAIT, 2u),
                 posting_alerts_lost_answer_words(false));
}

static void t_alert_words_every_step_has_a_tool(ctest_t *test) {
    posting_alert_tool none_tool = posting_alerts_step_tool(POSTING_ALERT_STEP_NONE);
    posting_alert_tool over_tool = posting_alerts_step_tool((posting_alert_step)(POSTING_ALERT_STEP_MAX + 1));
    CHECK_EQ_U64(test, POSTING_ALERT_STEP_MAX, 19u);
    CHECK_EQ_U64(test, none_tool.kind, POSTING_ALERT_TOOL_NONE);
    CHECK_EQ_U64(test, over_tool.kind, POSTING_ALERT_TOOL_NONE);
    CHECK_EQ_STR(test, posting_alerts_step_name((posting_alert_step)(POSTING_ALERT_STEP_MAX + 1)), "none");
    for (uint8_t step = 1u; step <= POSTING_ALERT_STEP_MAX; step++) {
        const char *name = posting_alerts_step_name((posting_alert_step)step);
        posting_alert_tool found = posting_alerts_step_tool((posting_alert_step)step);
        CHECK(test, name != NULL && name[0] != '\0');
        CHECK(test, strcmp(name, "none") != 0);
        CHECK(test, found.kind == POSTING_ALERT_TOOL_POSTING || found.kind == POSTING_ALERT_TOOL_OWNER);
    }
}

static bool alert_words_has_step_name(const char *wanted) {
    for (uint8_t step = 0u; step <= POSTING_ALERT_STEP_MAX; step++) {
        if (strcmp(posting_alerts_step_name((posting_alert_step)step), wanted) == 0) return true;
    }
    return false;
}

static void t_alert_words_every_listed_action_is_in_step_table(ctest_t *test) {
    size_t count = posting_lines_action_count();
    CHECK_EQ_U64(test, count, 20u);
    for (size_t idx = 0u; idx < count; idx++) {
        CHECK(test, alert_words_has_step_name(posting_lines_action_at(idx)));
    }
}

static void t_alert_words_step_tools_match_rights(ctest_t *test) {
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_APPROVE).tool, POSTING_TOOL_APPROVE);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_CLEAR).tool, POSTING_TOOL_CLEAR);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_RESOLVE).tool, POSTING_TOOL_RESOLVE);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_EDIT).tool, POSTING_TOOL_EDIT);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_REJECT).tool, POSTING_TOOL_REJECT);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_SCHEDULE).tool, POSTING_TOOL_SCHEDULE);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_WITHDRAW).tool, POSTING_TOOL_WITHDRAW);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_SHOW).tool, POSTING_TOOL_EDIT);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_REVIEW).tool, POSTING_TOOL_EDIT);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_CHANNEL_SET).kind, POSTING_ALERT_TOOL_OWNER);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_REFRESH_AUTH).kind, POSTING_ALERT_TOOL_OWNER);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_ROUTE_IDS_SET).kind, POSTING_ALERT_TOOL_OWNER);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_RULE_SET).kind, POSTING_ALERT_TOOL_OWNER);
    CHECK_EQ_U64(test, posting_alerts_step_tool(POSTING_ALERT_STEP_SWITCH_SET).kind, POSTING_ALERT_TOOL_OWNER);
}

static void t_alert_words_advice_is_marked_where_it_ends_in_sending(ctest_t *test) {
    static const uint8_t sending[] = {POSTING_ALERT_POST_GONE, POSTING_ALERT_REJECTED_AFTER, POSTING_ALERT_POST_MISSED,
                                      POSTING_ALERT_LOOK_FAILED, POSTING_ALERT_WEEK_CHANGED};
    size_t next = 0u;
    for (uint8_t kind = 0u; kind <= POSTING_ALERT_MAX; kind++) {
        const bool is_sending = next < sizeof sending && sending[next] == kind;
        if (is_sending) next++;
        CHECK_EQ_U64(test, posting_alerts_advice_sends(kind), is_sending ? (uint8_t)POSTING_SENDS : (uint8_t)0u);
    }
    CHECK_EQ_U64(test, next, sizeof sending);
}

CTEST_SUITE("alert_words",
            {"advice_is_marked_where_it_ends_in_sending", t_alert_words_advice_is_marked_where_it_ends_in_sending},
            {"every_step_has_a_tool", t_alert_words_every_step_has_a_tool},
            {"every_listed_action_is_in_step_table", t_alert_words_every_listed_action_is_in_step_table},
            {"step_tools_match_rights", t_alert_words_step_tools_match_rights},
            {"shared_lost_and_seen_sentences", t_alert_words_shared_lost_and_seen_sentences},
            {"a_post_that_is_gone_is_looked_for_first", t_alert_words_a_post_that_is_gone_is_looked_for_first},
            {"being_online_answers_a_wait_but_no_change", t_alert_words_being_online_answers_a_wait_but_no_change},
            {"a_lost_answer_names_the_step_that_settles_it", t_alert_words_a_lost_answer_names_the_step_that_settles_it},
            {"every_kind_has_its_words", t_alert_words_every_kind_has_its_words},
            {"a_number_that_is_no_kind_is_unknown", t_alert_words_a_number_that_is_no_kind_is_unknown},
            {"without_a_post_the_step_names_the_publication", t_alert_words_without_a_post_the_step_names_the_publication},
            {"every_kind_says_what_ends_it", t_alert_words_every_kind_says_what_ends_it},
            {"only_a_desk_job_is_for_information", t_alert_words_only_a_desk_job_is_for_information},
            {"a_changed_event_is_shown_not_deleted", t_alert_words_a_changed_event_is_shown_not_deleted},
            {"a_changed_address_asks_for_an_edit", t_alert_words_a_changed_address_asks_for_an_edit},
            {"a_failed_renewal_counts_as_a_halted_channel", t_alert_words_a_failed_renewal_counts_as_a_halted_channel},
            {"a_refusal_says_what_is_still_online", t_alert_words_a_refusal_says_what_is_still_online})
