#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/need_words/need_words.h"

static char need_text[256];

static const char *need_why(const need_words_post *post) {
    posting_view_buf buf = {.data = need_text, .cap = sizeof need_text - 1u};
    memset(need_text, 0, sizeof need_text);
    need_words_put_why(&buf, post);
    return need_text;
}

static void t_need_a_missing_picture_comes_before_the_approval(ctest_t *test) {
    need_words_post post = {.state = EDITORIAL_POST_DRAFT, .pictures_least = 1u};
    CHECK_EQ_U64(test, need_words_of(&post), NEED_WORDS_PICTURE);
    CHECK_EQ_STR(test, need_words_action(NEED_WORDS_PICTURE), "show");
    CHECK_EQ_STR(test, need_why(&post), "a picture is missing: this channel needs one, the post has none");
    CHECK(test, strstr(need_words_do(NEED_WORDS_PICTURE), "in the calendar") != NULL);
    post.pictures = 1u;
    CHECK_EQ_U64(test, need_words_of(&post), NEED_WORDS_APPROVAL);
    CHECK_EQ_STR(test, need_words_action(NEED_WORDS_APPROVAL), "approve");
}

static void t_need_a_post_without_an_event_gets_its_picture_by_edit(ctest_t *test) {
    need_words_post post = {.state = EDITORIAL_POST_DRAFT, .pictures_least = 1u, .no_event = 1u};
    CHECK_EQ_U64(test, need_words_of(&post), NEED_WORDS_PICTURE_BY_EDIT);
    CHECK_EQ_STR(test, need_words_action(NEED_WORDS_PICTURE_BY_EDIT), "edit");
    CHECK(test, strstr(need_why(&post), "a picture is missing") != NULL);
    CHECK(test, strstr(need_words_do(NEED_WORDS_PICTURE_BY_EDIT), "calendar") == NULL);
}

static void t_need_a_refused_picture_says_the_channels_rule(ctest_t *test) {
    need_words_post post = {.state = EDITORIAL_POST_DRAFT, .pictures = 1u, .pictures_least = 1u, .picture_refused = "only .jpg"};
    CHECK_EQ_U64(test, need_words_of(&post), NEED_WORDS_PICTURE_REFUSED);
    CHECK_EQ_STR(test, need_why(&post), "only .jpg");
    CHECK_EQ_STR(test, need_words_action(NEED_WORDS_PICTURE_REFUSED), "show");
    CHECK(test, strstr(need_words_do(NEED_WORDS_PICTURE_REFUSED), "call show, it names the step") != NULL);
    post.pictures = 0u;
    CHECK_EQ_U64(test, need_words_of(&post), NEED_WORDS_PICTURE);
}

static void t_need_only_picture_needs_lack_a_picture(ctest_t *test) {
    for (uint8_t need = 0; need <= NEED_WORDS_MAX; need++) {
        bool wanted = need == NEED_WORDS_PICTURE || need == NEED_WORDS_PICTURE_BY_EDIT || need == NEED_WORDS_PICTURE_REFUSED;
        CHECK(test, need_words_lacks_picture(need) == wanted);
    }
}

static void t_need_a_pack_can_always_be_closed(ctest_t *test) {
    CHECK(test, strstr(need_words_pack(true), "manual_pack shows it") != NULL);
    CHECK(test, strstr(need_words_pack(true), "manual_skip") != NULL);
    CHECK(test, strstr(need_words_pack(false), "over: call manual_posted if it was posted, else manual_skip") != NULL);
}

static const char *need_drafts(const need_words_drafts *drafts) {
    posting_view_buf buf = {.data = need_text, .cap = sizeof need_text - 1u};
    memset(need_text, 0, sizeof need_text);
    need_words_put_drafts(&buf, drafts);
    return need_text;
}

static void t_need_many_drafts_are_one_line(ctest_t *test) {
    need_words_drafts drafts = {.count = 23u, .channel = 3u};
    CHECK_EQ_STR(test, need_drafts(&drafts), "alert kind=drafts_wait channel=3 severity=person count=23 reason=23 drafts wait for"
                                             " approval action=waiting do=look at waiting; the first of them:");
    drafts.can_approve = 21u;
    drafts.no_picture = 2u;
    CHECK(test, strstr(need_drafts(&drafts), " drafts wait for approval, a picture is missing for 2 of them action=waiting"
                                             " do=look at waiting and approve them there; the first of them:") != NULL);
    drafts.can_approve = 20u;
    drafts.refused = 1u;
    CHECK(test, strstr(need_drafts(&drafts), ", approve refuses 1 of them action=waiting do=look at waiting and approve them there;") != NULL);
    drafts.can_approve = 0u;
    CHECK(test, strstr(need_drafts(&drafts), ", approve refuses 1 of them action=waiting do=look at waiting; the first of them:") != NULL);
}

static void t_need_two_of_three_pictures_are_counted(ctest_t *test) {
    need_words_post post = {.state = EDITORIAL_POST_DRAFT, .pictures = 2u, .pictures_least = 3u};
    CHECK_EQ_STR(test, need_why(&post), "a picture is missing: this channel needs at least 3, the post has 2");
}

static void t_need_a_stale_post_needs_a_new_look(ctest_t *test) {
    need_words_post post = {.state = EDITORIAL_POST_STALE_STATE, .pictures_least = 1u};
    CHECK_EQ_U64(test, need_words_of(&post), NEED_WORDS_NEW_LOOK);
    CHECK_EQ_STR(test, need_words_action(NEED_WORDS_NEW_LOOK), "edit");
}

static void t_need_a_gone_post_is_looked_for_before_it_is_withdrawn(ctest_t *test) {
    need_words_post post = {.state = EDITORIAL_POST_SCHEDULED_STATE, .message = NEED_WORDS_MESSAGE_GONE};
    const char *step = need_words_do(NEED_WORDS_GONE);
    CHECK_EQ_U64(test, need_words_of(&post), NEED_WORDS_GONE);
    CHECK_EQ_STR(test, need_words_action(NEED_WORDS_GONE), "show");
    CHECK(test, strncmp(step, "open the channel and look", 25u) == 0);
    CHECK(test, strstr(step, "withdraw it, call edit, approve it and schedule it again") != NULL);
}

static void t_need_a_rejected_post_names_the_way_back(ctest_t *test) {
    need_words_post post = {.state = EDITORIAL_POST_SCHEDULED_STATE, .message = NEED_WORDS_MESSAGE_REJECTED};
    CHECK_EQ_U64(test, need_words_of(&post), NEED_WORDS_REJECTED);
    CHECK(test, strncmp(need_words_do(NEED_WORDS_REJECTED), "open the channel and look", 25u) == 0);
    CHECK(test, strstr(need_words_do(NEED_WORDS_REJECTED), "; then withdraw it, call edit, approve it") != NULL);
    CHECK(test, strstr(need_why(&post), "does not say whether an older version is online") != NULL);
}

static void t_need_after_the_start_nothing_is_sent_again(ctest_t *test) {
    static const uint8_t messages[2] = {NEED_WORDS_MESSAGE_GONE, NEED_WORDS_MESSAGE_REJECTED};
    for (uint32_t index = 0; index < 2u; index++) {
        need_words_post post = {.state = EDITORIAL_POST_SCHEDULED_STATE, .message = messages[index]};
        uint8_t before = need_words_of(&post);
        char words[256];
        post.has_begun = 1u;
        (void)snprintf(words, sizeof words, "%s", need_why(&post));
        post.has_begun = 0u;
        CHECK_EQ_STR(test, need_why(&post), words);
        post.has_begun = 1u;
        CHECK_EQ_U64(test, need_words_of(&post), index == 0u ? NEED_WORDS_GONE_BEGUN : NEED_WORDS_REJECTED_BEGUN);
        CHECK(test, need_words_of(&post) != before && need_words_is_after_live(before) && need_words_is_after_live(need_words_of(&post)));
        CHECK(test, strstr(need_words_do(need_words_of(&post)), "withdraw it; the event has begun, so it is not sent a second time") != NULL);
        CHECK_EQ_STR(test, need_words_action(need_words_of(&post)), "show");
    }
}

static void t_need_gone_step_begins_with_the_shared_core(ctest_t *test) {
    const char *rest = "; if it is there, call resolve with the pub_id of this publication and outcome online";
    const char *core = need_words_gone_core(false);
    const char *step = need_words_do(NEED_WORDS_GONE);
    size_t core_len = strlen(core);
    CHECK(test, strncmp(step, core, core_len) == 0);
    CHECK_EQ_STR(test, step + core_len, rest);
    core = need_words_gone_core(true);
    step = need_words_do(NEED_WORDS_GONE_BEGUN);
    core_len = strlen(core);
    CHECK(test, strncmp(step, core, core_len) == 0);
    CHECK_EQ_STR(test, step + core_len, rest);
}

static void t_need_a_finished_post_needs_nothing(ctest_t *test) {
    need_words_post post = {.state = EDITORIAL_POST_WITHDRAWN_STATE, .message = NEED_WORDS_MESSAGE_GONE};
    CHECK_EQ_U64(test, need_words_of(&post), NEED_WORDS_NOTHING);
    post = (need_words_post){.state = EDITORIAL_POST_SCHEDULED_STATE, .pictures_least = 1u};
    CHECK_EQ_U64(test, need_words_of(&post), NEED_WORDS_NOTHING);
    CHECK_EQ_STR(test, need_why(&post), "");
    CHECK_EQ_STR(test, need_words_action(UINT8_MAX), "none");
    CHECK_EQ_STR(test, need_words_do(UINT8_MAX), "");
}

CTEST_SUITE("need_words",
            {"a_missing_picture_comes_before_the_approval", t_need_a_missing_picture_comes_before_the_approval},
            {"a_post_without_an_event_gets_its_picture_by_edit", t_need_a_post_without_an_event_gets_its_picture_by_edit},
            {"a_refused_picture_says_the_channels_rule", t_need_a_refused_picture_says_the_channels_rule},
            {"only_picture_needs_lack_a_picture", t_need_only_picture_needs_lack_a_picture},
            {"a_pack_can_always_be_closed", t_need_a_pack_can_always_be_closed},
            {"many_drafts_are_one_line", t_need_many_drafts_are_one_line},
            {"two_of_three_pictures_are_counted", t_need_two_of_three_pictures_are_counted},
            {"a_stale_post_needs_a_new_look", t_need_a_stale_post_needs_a_new_look},
            {"a_gone_post_is_looked_for_before_it_is_withdrawn", t_need_a_gone_post_is_looked_for_before_it_is_withdrawn},
            {"gone_step_begins_with_the_shared_core", t_need_gone_step_begins_with_the_shared_core},
            {"a_rejected_post_names_the_way_back", t_need_a_rejected_post_names_the_way_back},
            {"after_the_start_nothing_is_sent_again", t_need_after_the_start_nothing_is_sent_again},
            {"a_finished_post_needs_nothing", t_need_a_finished_post_needs_nothing})
