#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/publications_book/publications_book.h"

enum { PUB_BOOK_TEST_CHANNEL = 1, PUB_BOOK_TEST_OTHER_CHANNEL = 2 };

static const uint8_t PUB_BOOK_TEST_POST[EDITORIAL_ID_BYTES] = {0x10, 1};
static const uint8_t PUB_BOOK_TEST_OTHER_POST[EDITORIAL_ID_BYTES] = {0x10, 2};
static const uint8_t PUB_BOOK_TEST_FIRST_ID[EDITORIAL_ID_BYTES] = {0x20, 1};
static const uint8_t PUB_BOOK_TEST_SECOND_ID[EDITORIAL_ID_BYTES] = {0x20, 2};
static const uint8_t PUB_BOOK_TEST_MISSING_ID[EDITORIAL_ID_BYTES] = {0x20, 99};

static publications_book pub_book_test_book;

static void publications_book_test_reset(void) {
    memset(&pub_book_test_book, 0, sizeof pub_book_test_book);
}

static void publications_book_test_insert_record(uint32_t slot, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                 const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t state) {
    publications_record *record = &pub_book_test_book.records[slot];
    memset(record, 0, sizeof *record);
    memcpy(record->pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(record->post_id, post_id, EDITORIAL_ID_BYTES);
    record->state = state;
    record->channel = PUB_BOOK_TEST_CHANNEL;
    record->revision = slot + 1u;
    record->due_utc = 1000;
    (void)posting_pub_index_insert(pub_book_test_book.index, pub_id, slot);
    if (slot + 1u > pub_book_test_book.count) pub_book_test_book.count = slot + 1u;
}

static void publications_book_test_null_and_bounds(ctest_t *test) {
    publications_book_test_reset();
    CHECK_EQ_U64(test, publications_safe_count(NULL), 0u);
    CHECK_EQ_U64(test, publications_count(NULL), 0u);
    CHECK_EQ_U64(test, publications_free(NULL), 4096u);
    CHECK(test, !publications_slot_valid(NULL, 0u));
    CHECK_EQ_U64(test, publications_find_slot(NULL, PUB_BOOK_TEST_FIRST_ID), 0xFFFFu);
    CHECK_EQ_U64(test, publications_find_slot(&pub_book_test_book, NULL), 0xFFFFu);
    CHECK(test, publications_by_id(NULL, PUB_BOOK_TEST_FIRST_ID) == NULL);
    CHECK(test, publications_at(NULL, 0u) == NULL);
    CHECK(test, publications_channel_of(NULL, 1u) == NULL);
    CHECK_EQ_U64(test, publications_outcome_class(NULL, 1u), 0xFFu);
    pub_book_test_book.count = 4097u;
    CHECK_EQ_U64(test, publications_safe_count(&pub_book_test_book), 4096u);
    CHECK_EQ_U64(test, publications_free(&pub_book_test_book), 0u);
    CHECK(test, publications_at(&pub_book_test_book, 4096u) == NULL);
}

static void publications_book_test_lookup_and_slices(ctest_t *test) {
    core_str_t remote;
    core_str_t addr;
    core_str_t note;
    publications_book_test_reset();
    publications_book_test_insert_record(0u, PUB_BOOK_TEST_FIRST_ID, PUB_BOOK_TEST_POST, EDITORIAL_PUB_FAILED_STATE);
    memcpy(pub_book_test_book.remote_ids[0], "42", 2u);
    pub_book_test_book.records[0].remote_id_bytes = 2u;
    memcpy(pub_book_test_book.urls[0], "https://example.invalid/42", 26u);
    pub_book_test_book.records[0].url_bytes = 26u;
    memcpy(pub_book_test_book.texts[0], "bad", 3u);
    pub_book_test_book.records[0].text_bytes = 3u;
    CHECK_EQ_U64(test, publications_count(&pub_book_test_book), 1u);
    CHECK_EQ_U64(test, publications_free(&pub_book_test_book), 4095u);
    CHECK(test, publications_by_id(&pub_book_test_book, PUB_BOOK_TEST_FIRST_ID) == &pub_book_test_book.records[0]);
    CHECK(test, publications_by_id(&pub_book_test_book, PUB_BOOK_TEST_MISSING_ID) == NULL);
    CHECK(test, publications_at(&pub_book_test_book, 0u) == &pub_book_test_book.records[0]);
    CHECK(test, publications_at(&pub_book_test_book, 1u) == NULL);
    remote = publications_remote_id(&pub_book_test_book, &pub_book_test_book.records[0]);
    addr = publications_url(&pub_book_test_book, &pub_book_test_book.records[0]);
    note = publications_text(&pub_book_test_book, &pub_book_test_book.records[0]);
    CHECK_EQ_MEM(test, remote.ptr, remote.len, "42", 2u);
    CHECK_EQ_MEM(test, addr.ptr, addr.len, "https://example.invalid/42", 26u);
    CHECK_EQ_MEM(test, note.ptr, note.len, "bad", 3u);
    pub_book_test_book.records[0].state = EDITORIAL_PUB_LIVE_STATE;
    CHECK_EQ_U64(test, publications_text(&pub_book_test_book, &pub_book_test_book.records[0]).len, 0u);
    CHECK_EQ_U64(test, publications_remote_id(&pub_book_test_book, NULL).len, 0u);
    CHECK_EQ_U64(test, publications_url(&pub_book_test_book, NULL).len, 0u);
    CHECK_EQ_U64(test, publications_text(&pub_book_test_book, NULL).len, 0u);
}

static void publications_book_test_lists_and_channels(ctest_t *test) {
    publications_channel_view by_post[2];
    const publications_record *waiting[2];
    publications_unknown_view unknown[2];
    publications_book_test_reset();
    publications_book_test_insert_record(0u, PUB_BOOK_TEST_FIRST_ID, PUB_BOOK_TEST_POST,
                                         EDITORIAL_PUB_WAITS_PERSON_STATE);
    publications_book_test_insert_record(1u, PUB_BOOK_TEST_SECOND_ID, PUB_BOOK_TEST_OTHER_POST,
                                         EDITORIAL_PUB_UNKNOWN_STATE);
    pub_book_test_book.records[1].next_check_utc = 500;
    pub_book_test_book.channels[0] = (publications_channel){.channel = 1u, .has_desc = 1u, .outcome_class = 2u};
    CHECK_EQ_U64(test, publications_by_post(NULL, PUB_BOOK_TEST_POST, by_post, 2u), 0u);
    CHECK_EQ_U64(test, publications_by_post(&pub_book_test_book, NULL, by_post, 2u), 0u);
    CHECK_EQ_U64(test, publications_by_post(&pub_book_test_book, PUB_BOOK_TEST_POST, by_post, 2u), 1u);
    CHECK_EQ_U64(test, publications_waiting_person(NULL, waiting, 2u), 0u);
    CHECK_EQ_U64(test, publications_waiting_person(&pub_book_test_book, waiting, 2u), 1u);
    CHECK(test, waiting[0] == &pub_book_test_book.records[0]);
    CHECK_EQ_U64(test, publications_unknown_list(NULL, unknown, 2u), 0u);
    CHECK_EQ_U64(test, publications_unknown_list(&pub_book_test_book, unknown, 2u), 1u);
    CHECK_EQ_I64(test, unknown[0].next_check_utc, 500);
    CHECK(test, publications_channel_of(&pub_book_test_book, 1u) == &pub_book_test_book.channels[0]);
    CHECK(test, publications_channel_of(&pub_book_test_book, 17u) == NULL);
    CHECK_EQ_U64(test, publications_outcome_class(&pub_book_test_book, 1u), 2u);
    CHECK_EQ_U64(test, publications_outcome_class(&pub_book_test_book, 17u), 0xFFu);
}

static void publications_book_test_typed_by(ctest_t *test) {
    core_str_t number = core_str_from_cstr("77");
    core_str_t empty = {NULL, 0u};
    publications_book_test_reset();
    publications_book_test_insert_record(0u, PUB_BOOK_TEST_FIRST_ID, PUB_BOOK_TEST_POST, EDITORIAL_PUB_LIVE_STATE);
    memcpy(pub_book_test_book.remote_ids[0], "77", 2u);
    pub_book_test_book.records[0].remote_id_bytes = 2u;
    CHECK(test, !publications_typed_by(NULL, &pub_book_test_book.records[0], EDITORIAL_PUB_ACTOR_PERSON, number));
    CHECK(test, !publications_typed_by(&pub_book_test_book, NULL, EDITORIAL_PUB_ACTOR_PERSON, number));
    CHECK(test, !publications_typed_by(&pub_book_test_book, &pub_book_test_book.records[0],
                                       EDITORIAL_PUB_ACTOR_PERSON, empty));
    CHECK(test, !publications_typed_by(&pub_book_test_book, &pub_book_test_book.records[0],
                                       EDITORIAL_PUB_ACTOR_PERSON, number));
    pub_book_test_book.records[0].state = EDITORIAL_PUB_DUE_STATE;
    CHECK(test, publications_typed_by(&pub_book_test_book, &pub_book_test_book.records[0],
                                      EDITORIAL_PUB_ACTOR_PERSON, number));
    CHECK(test, !publications_typed_by(&pub_book_test_book, &pub_book_test_book.records[0],
                                       EDITORIAL_PUB_ACTOR_SYSTEM, number));
    pub_book_test_book.records[0].is_number_typed = 1u;
    CHECK(test, publications_typed_by(&pub_book_test_book, &pub_book_test_book.records[0],
                                      EDITORIAL_PUB_ACTOR_SYSTEM, number));
}

CTEST_SUITE("publications_book",
            {"null_and_bounds", publications_book_test_null_and_bounds},
            {"lookup_and_slices", publications_book_test_lookup_and_slices},
            {"lists_and_channels", publications_book_test_lists_and_channels},
            {"typed_by", publications_book_test_typed_by})
