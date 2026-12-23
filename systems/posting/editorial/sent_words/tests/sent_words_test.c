#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/sent_words/sent_words.h"

enum { SENT_START = 1800014400, SENT_LATER = SENT_START + 86400, SENT_ROOM = 256 };

static const char SENT_TITLE[] = "Winter Show";
static const uint8_t SENT_PUB[EDITORIAL_ID_BYTES] = {0x30};
static posting_content_state sent_state;
static char sent_room[SENT_ROOM];

static void sent_name(const char *title) {
    posting_content_event *event = &sent_state.events[0];
    size_t bytes = strlen(title);
    memcpy(event->name, title, bytes);
    memcpy(&event->name_len, &bytes, sizeof event->name_len);
    event->has_name = 1u;
}

static void sent_open(ctest_t *test) {
    memset(&sent_state, 0, sizeof sent_state);
    sent_state.events[0].used = 1u;
    sent_state.events[0].has_core = 1u;
    sent_state.events[0].start_utc = SENT_START;
    sent_state.events[0].event_id[0] = 0x20u;
    sent_state.posts[0].used = 1u;
    sent_state.posts[0].post_id[0] = 0x10u;
    sent_state.posts[0].event_id[0] = 0x20u;
    sent_state.pubs[0].used = 1u;
    sent_state.pubs[0].post_id[0] = 0x10u;
    memcpy(sent_state.pubs[0].pub_id, SENT_PUB, sizeof SENT_PUB);
    sent_state.pubs[0].sent.start_utc = SENT_START;
    sent_state.pubs[0].sent.known = POSTING_BOOK_SENT_START | POSTING_BOOK_SENT_TITLE;
    CHECK(test, sha256_of(SENT_TITLE, strlen(SENT_TITLE), sent_state.pubs[0].sent.title_hash));
    sent_name(SENT_TITLE);
}

static const char *sent_says(void) {
    posting_view_buf buf = {.data = sent_room, .cap = sizeof sent_room};
    sent_words_event event;
    sent_words_read(&sent_state, SENT_PUB, &event);
    sent_words_put_event(&buf, &event, ", for ");
    sent_words_put_old(&buf, &event);
    sent_room[buf.used < sizeof sent_room ? buf.used : sizeof sent_room - 1u] = '\0';
    return sent_room;
}

static void t_sent_an_event_as_it_was_sent_has_no_old_values(ctest_t *test) {
    sent_open(test);
    CHECK_EQ_STR(test, sent_says(), ", for \"Winter Show\" that starts on due_utc 1800014400");
}

static void t_sent_a_moved_event_names_the_start_that_was_sent(ctest_t *test) {
    sent_open(test);
    sent_state.events[0].start_utc = SENT_LATER;
    CHECK_EQ_STR(test, sent_says(), ", for \"Winter Show\" that starts on due_utc 1800100800; the post still names due_utc 1800014400 as its start");
    sent_state.events[0].has_core = 0;
    CHECK_EQ_STR(test, sent_says(), "; the post still names due_utc 1800014400 as its start");
}

static void t_sent_a_renamed_event_is_told(ctest_t *test) {
    sent_open(test);
    sent_name("Summer Show");
    CHECK_EQ_STR(test, sent_says(), ", for \"Summer Show\" that starts on due_utc 1800014400; the post still names the earlier title of the event, and"
                                    " due_utc 1800014400 as its start");
    sent_state.pubs[0].sent.known = POSTING_BOOK_SENT_START;
    CHECK_EQ_STR(test, sent_says(), ", for \"Summer Show\" that starts on due_utc 1800014400");
}

static void t_sent_what_is_not_known_is_not_told(ctest_t *test) {
    sent_words_event event;
    sent_open(test);
    sent_state.events[0].start_utc = SENT_LATER;
    sent_state.events[0].has_name = 0;
    sent_state.pubs[0].sent.known = 0;
    CHECK_EQ_STR(test, sent_says(), ", for the event that starts on due_utc 1800100800");
    sent_state.pubs[0].used = 0;
    CHECK_EQ_STR(test, sent_says(), "");
    sent_words_read(NULL, SENT_PUB, &event);
    CHECK(test, event.now.utc == 0 && event.sent.utc == 0 && !sent_words_differ(&event));
}

CTEST_SUITE("sent_words",
            {"an_event_as_it_was_sent_has_no_old_values", t_sent_an_event_as_it_was_sent_has_no_old_values},
            {"a_moved_event_names_the_start_that_was_sent", t_sent_a_moved_event_names_the_start_that_was_sent},
            {"a_renamed_event_is_told", t_sent_a_renamed_event_is_told},
            {"what_is_not_known_is_not_told", t_sent_what_is_not_known_is_not_told})
