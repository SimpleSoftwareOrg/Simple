#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { CSENT_START = 1800007200, CSENT_DUE = 1800003600, CSENT_CHANNEL = 3, CSENT_ALL = 15, CSENT_WORDS = 7, CSENT_OPENING = 64 };

static posting_content_state csent_state;
static _Alignas(8) unsigned char csent_room[1024];
static const uint8_t csent_post[EDITORIAL_ID_BYTES] = {9};
static const uint8_t csent_event[CALENDAR_ID_BYTES] = {7};

static void csent_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&csent_state, &head, payload);
    }
}

static void csent_name(const char *name) {
    posting_content_event *event = &csent_state.events[0];
    event->has_name = name[0] != '\0' ? 1u : 0u;
    event->name_len = (uint8_t)strlen(name);
    memcpy(event->name, name, strlen(name));
}

static void csent_route(char mark) {
    posting_route_ids ids = {.present = 1, .count = 1, .channel = CSENT_CHANNEL};
    ids.items[0] = (posting_route_id){.kind = 1, .len = 2, .value = {'@', mark}};
    (void)posting_route_take_ids(&csent_state.places, &ids);
}

static void csent_draft(ctest_t *test, uint32_t revision, const char *text) {
    editorial_post_drafted fact = {.post_id = {9}, .event_id = {7}, .event_start_utc = csent_state.events[0].start_utc,
                                   .revision = revision, .channel = CSENT_CHANNEL, .brand = 1, .lang = {'e', 'n'}};
    fact.text_bytes = (uint16_t)strlen(text);
    CHECK(test, posting_content_kit_post(&csent_state, &fact, text));
}

static void csent_open(ctest_t *test, const char *text) {
    memset(&csent_state, 0, sizeof csent_state);
    csent_state.channels[CSENT_CHANNEL - 1] =
        (posting_content_channel){.has_desc = 1, .desc = {.service = 1, .flags = EDITORIAL_CHAN_CAN_EDIT, .image_max = 1}};
    CHECK(test, posting_content_kit_event(&csent_state, csent_event, CSENT_START));
    csent_name("Winter Show");
    csent_route('a');
    csent_draft(test, 1, text);
}

static void csent_due(uint8_t number, uint32_t revision, int64_t due_utc) {
    editorial_pub_due due = {.pub_id = {number}, .post_id = {9}, .due_utc = due_utc, .revision = revision,
                             .channel = CSENT_CHANNEL, .mode = 1};
    csent_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
}

static void csent_live(uint8_t number) {
    editorial_pub_live live = {.pub_id = {number}, .remote_id_bytes = 1, .confirmed = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    memcpy(csent_room, &live, sizeof live);
    csent_room[sizeof live] = '4';
    csent_fold(EDITORIAL_PUB_LIVE, csent_room, (uint32_t)sizeof live + 1u);
}

static void csent_unknown(uint8_t number) {
    editorial_pub_unknown unknown = {.pub_id = {number}, .channel = CSENT_CHANNEL};
    csent_fold(EDITORIAL_PUB_UNKNOWN, &unknown, sizeof unknown);
}

static void csent_failed(uint8_t number) {
    editorial_pub_failed failed = {.pub_id = {number}, .channel = CSENT_CHANNEL};
    csent_fold(EDITORIAL_PUB_FAILED, &failed, sizeof failed);
}

static const posting_book_sent *csent_row(uint8_t number) {
    static const posting_book_sent none = {0};
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {number};
    uint32_t slot = posting_book_find_pub(csent_state.pubs, pub_id);
    return slot < POSTING_BOOK_PUBS ? &csent_state.pubs[slot].sent : &none;
}

static const posting_book_sent *csent_online(void) {
    static const posting_book_sent none = {0};
    const posting_book_sent *sent = posting_book_sent_online(csent_state.pubs, csent_post);
    return sent == NULL ? &none : sent;
}

static bool csent_is(const uint8_t hash[POSTING_BOOK_HASH_BYTES], const char *text, size_t length) {
    uint8_t wanted[SHA256_BYTES];
    return sha256_of(text, length, wanted) && memcmp(hash, wanted, sizeof wanted) == 0;
}

static bool csent_at(const posting_book_sent *sent, char mark) {
    return (sent->known & POSTING_BOOK_SENT_PLACE) != 0 && sent->place.count == 1 && sent->place.items[0].value[1] == mark;
}

static void csent_check_first(ctest_t *test, const posting_book_sent *sent) {
    CHECK_EQ_U64(test, sent->known, CSENT_ALL);
    CHECK_EQ_I64(test, sent->start_utc, CSENT_START);
    CHECK(test, csent_is(sent->title_hash, "Winter Show", 11));
    CHECK(test, csent_is(sent->text_hash, "First text", 10));
    CHECK(test, csent_at(sent, 'a'));
}

static void csent_change_all(ctest_t *test) {
    csent_name("Summer Show");
    csent_state.events[0].start_utc = CSENT_START + 3600;
    csent_route('b');
    csent_draft(test, 2, "Second text");
}

static void t_csent_a_live_post_keeps_what_was_sent(ctest_t *test) {
    csent_open(test, "First text");
    csent_due(1, 1, CSENT_DUE);
    csent_live(1);
    csent_check_first(test, csent_online());
    csent_change_all(test);
    csent_check_first(test, csent_online());
}

static void t_csent_only_a_confirmed_correction_counts(ctest_t *test) {
    csent_open(test, "First text");
    csent_due(1, 1, CSENT_DUE);
    csent_live(1);
    csent_change_all(test);
    csent_due(2, 2, 0);
    csent_check_first(test, csent_online());
    csent_unknown(2);
    csent_check_first(test, csent_online());
    csent_live(2);
    CHECK_EQ_I64(test, csent_online()->start_utc, CSENT_START + 3600);
    CHECK(test, csent_is(csent_online()->title_hash, "Summer Show", 11));
    CHECK(test, csent_is(csent_online()->text_hash, "Second text", 11));
}

static void t_csent_a_text_that_moved_on_is_not_known(ctest_t *test) {
    csent_open(test, "First text");
    csent_draft(test, 2, "Second text");
    csent_due(1, 1, CSENT_DUE);
    csent_live(1);
    CHECK_EQ_U64(test, csent_online()->known & CSENT_WORDS, 0);
    CHECK(test, !csent_is(csent_online()->text_hash, "Second text", 11));
    csent_due(2, 2, CSENT_DUE);
    CHECK_EQ_U64(test, csent_row(2)->known & CSENT_WORDS, CSENT_WORDS);
}

static void t_csent_a_missing_event_or_name_is_not_known(ctest_t *test) {
    csent_open(test, "First text");
    csent_name("");
    csent_due(1, 1, CSENT_DUE);
    CHECK_EQ_U64(test, csent_row(1)->known & CSENT_WORDS, POSTING_BOOK_SENT_START | POSTING_BOOK_SENT_TEXT);
    csent_open(test, "First text");
    csent_state.events[0].used = 0;
    csent_due(1, 1, CSENT_DUE);
    CHECK_EQ_U64(test, csent_row(1)->known & CSENT_WORDS, POSTING_BOOK_SENT_START | POSTING_BOOK_SENT_TEXT);
}

static void t_csent_a_second_try_keeps_the_first_text(ctest_t *test) {
    csent_open(test, "First text");
    csent_due(1, 1, CSENT_DUE);
    csent_unknown(1);
    csent_change_all(test);
    csent_due(1, 1, CSENT_DUE);
    csent_live(1);
    csent_check_first(test, csent_online());
}

static void t_csent_a_try_after_a_clear_failure_takes_todays_place(ctest_t *test) {
    csent_open(test, "First text");
    csent_due(1, 1, CSENT_DUE);
    csent_failed(1);
    csent_route('b');
    csent_due(1, 1, CSENT_DUE);
    CHECK(test, csent_at(csent_row(1), 'b'));
}

static void t_csent_a_correction_goes_where_the_message_is(ctest_t *test) {
    csent_open(test, "First text");
    csent_due(1, 1, CSENT_DUE);
    csent_live(1);
    csent_change_all(test);
    csent_due(2, 2, 0);
    CHECK(test, csent_at(csent_row(2), 'a'));
    csent_unknown(2);
    csent_state.pubs[posting_book_find_pub(csent_state.pubs, (const uint8_t[EDITORIAL_ID_BYTES]){1})].used = 0;
    csent_due(2, 2, 0);
    CHECK(test, csent_at(csent_row(2), 'a'));
}

static void t_csent_a_correction_without_its_message_has_no_place(ctest_t *test) {
    csent_open(test, "First text");
    csent_due(2, 1, 0);
    CHECK_EQ_U64(test, csent_row(2)->known, CSENT_WORDS);
    CHECK_EQ_U64(test, csent_row(2)->place.count, 0);
}

static void t_csent_a_correction_asked_again_takes_no_new_words(ctest_t *test) {
    csent_open(test, "First text");
    csent_name("");
    csent_due(2, 1, 0);
    csent_unknown(2);
    csent_name("Summer Show");
    csent_due(2, 1, 0);
    CHECK_EQ_U64(test, csent_row(2)->known, POSTING_BOOK_SENT_START | POSTING_BOOK_SENT_TEXT);
}

static void t_csent_the_opening_ends_at_64_bytes(ctest_t *test) {
    static const char longer[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdefMORE";
    csent_open(test, longer);
    csent_due(1, 1, CSENT_DUE);
    CHECK_EQ_U64(test, csent_row(1)->opening_bytes, CSENT_OPENING);
    CHECK(test, csent_is(csent_row(1)->opening_hash, longer, CSENT_OPENING));
    CHECK(test, csent_is(csent_row(1)->text_hash, longer, sizeof longer - 1u));
    csent_open(test, "First text");
    csent_due(1, 1, CSENT_DUE);
    CHECK_EQ_U64(test, csent_row(1)->opening_bytes, 10);
    CHECK(test, csent_is(csent_row(1)->opening_hash, "First text", 10));
}

CTEST_SUITE("posting_content_sent",
            {"a_live_post_keeps_what_was_sent", t_csent_a_live_post_keeps_what_was_sent},
            {"only_a_confirmed_correction_counts", t_csent_only_a_confirmed_correction_counts},
            {"a_text_that_moved_on_is_not_known", t_csent_a_text_that_moved_on_is_not_known},
            {"a_missing_event_or_name_is_not_known", t_csent_a_missing_event_or_name_is_not_known},
            {"a_second_try_keeps_the_first_text", t_csent_a_second_try_keeps_the_first_text},
            {"a_try_after_a_clear_failure_takes_todays_place", t_csent_a_try_after_a_clear_failure_takes_todays_place},
            {"a_correction_goes_where_the_message_is", t_csent_a_correction_goes_where_the_message_is},
            {"a_correction_without_its_message_has_no_place", t_csent_a_correction_without_its_message_has_no_place},
            {"a_correction_asked_again_takes_no_new_words", t_csent_a_correction_asked_again_takes_no_new_words},
            {"the_opening_ends_at_64_bytes", t_csent_the_opening_ends_at_64_bytes})
