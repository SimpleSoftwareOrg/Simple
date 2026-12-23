#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_whose/chan_whose.h"

static posting_content_state whose_content;

static void whose_id(uint8_t pub_id[EDITORIAL_ID_BYTES], uint32_t number) {
    memset(pub_id, 0x51, EDITORIAL_ID_BYTES);
    memcpy(pub_id, &number, sizeof number);
}

static void whose_know(uint32_t slot, uint32_t number, const char *remote_id) {
    posting_content_pub *pub = &whose_content.pubs[slot];
    size_t length = strlen(remote_id);
    whose_id(pub->pub_id, number);
    memcpy(pub->remote_id, remote_id, length);
    memcpy(&pub->remote_id_bytes, &length, sizeof pub->remote_id_bytes);
    pub->used = 1u;
}

static uint32_t whose_asked(uint32_t number, const char *remote_id) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    chan_whose_look look = {.content = &whose_content, .pub_id = pub_id};
    whose_id(pub_id, number);
    return (uint32_t)chan_whose_of(&look, core_str_from_cstr(remote_id));
}

static void t_whose_a_known_name_belongs_to_one_publication(ctest_t *test) {
    memset(&whose_content, 0, sizeof whose_content);
    whose_know(4u, 1u, "post-1");
    whose_know(9u, 2u, "post-2");
    CHECK_EQ_U64(test, whose_asked(1u, "post-1"), CHAN_WHOSE_OWN);
    CHECK_EQ_U64(test, whose_asked(1u, "post-2"), CHAN_WHOSE_OTHER);
    CHECK_EQ_U64(test, whose_asked(1u, "post-3"), CHAN_WHOSE_OTHER);
    CHECK_EQ_U64(test, whose_asked(3u, "post-1"), CHAN_WHOSE_OTHER);
    CHECK_EQ_U64(test, whose_asked(3u, "post-3"), CHAN_WHOSE_OPEN);
    whose_content.pubs[4].used = 0u;
    CHECK_EQ_U64(test, whose_asked(3u, "post-1"), CHAN_WHOSE_OPEN);
}

static void t_whose_a_possible_match_of_another_is_in_doubt_until_it_is_refused(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const chan_whose_look look = {.content = &whose_content, .pub_id = pub_id};
    memset(&whose_content, 0, sizeof whose_content);
    whose_know(4u, 1u, "post-1");
    whose_content.pubs[4].is_match = 1u;
    CHECK_EQ_U64(test, whose_asked(3u, "post-1"), CHAN_WHOSE_MAYBE);
    CHECK_EQ_U64(test, whose_asked(1u, "post-1"), CHAN_WHOSE_OWN);
    whose_know(9u, 2u, "post-1");
    CHECK_EQ_U64(test, whose_asked(3u, "post-1"), CHAN_WHOSE_OTHER);
    whose_content.pubs[9].used = 0u;
    whose_id(pub_id, 1u);
    CHECK(test, !chan_whose_is_closed(&look));
    whose_content.pubs[4].is_closed = 1u;
    CHECK(test, chan_whose_is_closed(&look));
    CHECK_EQ_U64(test, whose_asked(3u, "post-1"), CHAN_WHOSE_OTHER);
    whose_content.pubs[4].is_refused = 1u;
    CHECK_EQ_U64(test, whose_asked(3u, "post-1"), CHAN_WHOSE_OPEN);
    CHECK_EQ_U64(test, whose_asked(1u, "post-1"), CHAN_WHOSE_OWN);
    whose_id(pub_id, 8u);
    CHECK(test, !chan_whose_is_closed(&look));
    CHECK(test, !chan_whose_is_closed(&(chan_whose_look){.pub_id = pub_id}));
}

static void t_whose_a_refused_message_is_never_this_post_again(ctest_t *test) {
    memset(&whose_content, 0, sizeof whose_content);
    whose_know(4u, 1u, "post-1");
    whose_content.pubs[4].is_closed = 1u;
    whose_content.pubs[4].is_refused = 1u;
    whose_know(9u, 2u, "");
    CHECK_EQ_U64(test, whose_asked(2u, "post-1"), CHAN_WHOSE_OTHER);
    whose_content.pubs[9].post_id[0] = 7u;
    CHECK_EQ_U64(test, whose_asked(2u, "post-1"), CHAN_WHOSE_OPEN);
}

static void t_whose_without_content_nothing_is_known(ctest_t *test) {
    chan_whose_look look = {.content = NULL, .pub_id = NULL};
    CHECK_EQ_U64(test, (uint32_t)chan_whose_of(&look, core_str_from_cstr("post-1")), CHAN_WHOSE_OPEN);
}

static void t_whose_the_start_of_the_event_is_found(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    chan_whose_look look = {.content = &whose_content, .pub_id = pub_id};
    memset(&whose_content, 0, sizeof whose_content);
    whose_know(4u, 1u, "post-1");
    whose_id(pub_id, 1u);
    CHECK_EQ_I64(test, chan_whose_event_start(&look), 0);
    whose_id(whose_content.pubs[4].post_id, 7u);
    whose_id(whose_content.posts[5].post_id, 7u);
    whose_id(whose_content.posts[5].event_id, 9u);
    whose_id(whose_content.events[6].event_id, 9u);
    whose_content.posts[5].used = 1u;
    whose_content.events[6].start_utc = 1769889600;
    whose_content.events[6].used = 1u;
    CHECK_EQ_I64(test, chan_whose_event_start(&look), 0);
    whose_content.events[6].has_core = 1u;
    CHECK_EQ_I64(test, chan_whose_event_start(&look), 1769889600);
    whose_id(pub_id, 2u);
    CHECK_EQ_I64(test, chan_whose_event_start(&look), 0);
    look.content = NULL;
    CHECK_EQ_I64(test, chan_whose_event_start(&look), 0);
}

CTEST_SUITE("chan_whose",
            {"the_start_of_the_event_is_found", t_whose_the_start_of_the_event_is_found},
            {"a_known_name_belongs_to_one_publication", t_whose_a_known_name_belongs_to_one_publication},
            {"a_refused_message_is_never_this_post_again", t_whose_a_refused_message_is_never_this_post_again},
            {"a_possible_match_of_another_is_in_doubt_until_it_is_refused",
             t_whose_a_possible_match_of_another_is_in_doubt_until_it_is_refused},
            {"without_content_nothing_is_known", t_whose_without_content_nothing_is_known})
