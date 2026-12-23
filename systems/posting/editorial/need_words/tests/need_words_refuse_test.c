#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/need_words/need_words.h"

static const char *need_refusal(const need_words_post *post, const char *name) {
    static char room[400];
    posting_view_buf buf = {.data = room, .cap = sizeof room - 1u};
    posting_when_place place = {.channel_name = {name, name == NULL ? 0u : strlen(name)}, .channel = 3u};
    memset(room, 0, sizeof room);
    need_words_refuse_pictures(&buf, post, &place);
    return room;
}

static void t_need_refuse_a_draft_of_an_event_names_the_page(ctest_t *test) {
    need_words_post post = {.state = EDITORIAL_POST_DRAFT, .pictures = 1u, .pictures_least = 3u};
    CHECK_EQ_STR(test, need_refusal(&post, NULL),
                 "Refused: this post has 1 picture, but channel 3 needs at least 3. To do: put the picture into the event's page in the "
                 "calendar; the draft follows by itself, then approve it.");
}

static void t_need_refuse_a_draft_without_an_event_names_edit(ctest_t *test) {
    need_words_post post = {.state = EDITORIAL_POST_DRAFT, .pictures = 0u, .pictures_least = 1u, .no_event = 1u};
    CHECK_EQ_STR(test, need_refusal(&post, "Page one"),
                 "Refused: this post has 0 pictures, but Page one needs at least 1. Add pictures with edit, then approve it.");
}

static void t_need_refuse_an_approved_post_is_withdrawn_first(ctest_t *test) {
    need_words_post post = {.state = EDITORIAL_POST_APPROVED_STATE, .pictures = 2u, .pictures_least = 4u, .no_event = 1u};
    CHECK_EQ_STR(test, need_refusal(&post, NULL),
                 "Refused: this post has 2 pictures, but channel 3 needs at least 4. Withdraw it, add pictures with edit, then approve it again.");
}

CTEST_SUITE("need_words_refuse",
            {"a_draft_of_an_event_names_the_page", t_need_refuse_a_draft_of_an_event_names_the_page},
            {"a_draft_without_an_event_names_edit", t_need_refuse_a_draft_without_an_event_names_edit},
            {"an_approved_post_is_withdrawn_first", t_need_refuse_an_approved_post_is_withdrawn_first})
