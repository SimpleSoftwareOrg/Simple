#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"

typedef struct number_row {
    const char *remote_id;
    uint32_t revision;
    uint8_t post;
    uint8_t channel;
    uint8_t state;
} number_row;

static publications_book number_book;
static pub_follow_state number_follow;

static const publications_record *number_put(const number_row *row) {
    publications_record *record = &number_book.records[number_book.count];
    number_book.count += 1u;
    memset(record, 0, sizeof *record);
    record->pub_id[0] = (uint8_t)number_book.count;
    record->post_id[0] = row->post;
    record->revision = row->revision;
    record->channel = row->channel;
    record->state = row->state;
    record->remote_id_bytes = (uint16_t)strlen(row->remote_id);
    memcpy(number_book.remote_ids[number_book.count - 1u], row->remote_id, record->remote_id_bytes);
    return record;
}

static const publications_record *number_owner(const publications_record *record, const char *text) {
    return pub_follow_number_owner(&number_follow, &number_book, record, (core_str_t){text, strlen(text)});
}

static void check_before(ctest_t *test, const publications_record *record, const char *text) {
    core_str_t found = pub_follow_number_before(&number_book, record);
    CHECK_EQ_U64(test, found.len, strlen(text));
    CHECK(test, found.len == 0 || memcmp(found.ptr, text, found.len) == 0);
}

static void t_number_of_a_live_post_has_an_owner(ctest_t *test) {
    const publications_record *own;
    const publications_record *first;
    const publications_record *far;
    memset(&number_book, 0, sizeof number_book);
    own = number_put(&(number_row){"", 1u, 1u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE});
    first = number_put(&(number_row){"41", 1u, 2u, 1u, EDITORIAL_PUB_LIVE_STATE});
    (void)number_put(&(number_row){"42", 1u, 3u, 2u, EDITORIAL_PUB_LIVE_STATE});
    (void)number_put(&(number_row){"43", 1u, 4u, 1u, EDITORIAL_PUB_FAILED_STATE});
    far = number_put(&(number_row){"-1009998887776:44", 1u, 5u, 2u, EDITORIAL_PUB_LIVE_STATE});
    CHECK(test, number_owner(own, "41") == first);
    CHECK(test, number_owner(own, "42") == NULL);
    CHECK(test, number_owner(own, "43") == NULL);
    CHECK(test, number_owner(own, "-1009998887776:44") == far);
    CHECK(test, number_owner(own, "45") == NULL);
    CHECK(test, number_owner(own, "") == NULL);
}

static void t_number_before_is_the_newest_older_live_one(ctest_t *test) {
    const publications_record *own;
    memset(&number_book, 0, sizeof number_book);
    own = number_put(&(number_row){"9", 5u, 1u, 1u, EDITORIAL_PUB_LIVE_STATE});
    check_before(test, own, "");
    (void)number_put(&(number_row){"11", 2u, 1u, 1u, EDITORIAL_PUB_LIVE_STATE});
    (void)number_put(&(number_row){"13", 3u, 1u, 1u, EDITORIAL_PUB_LIVE_STATE});
    (void)number_put(&(number_row){"10", 1u, 1u, 1u, EDITORIAL_PUB_LIVE_STATE});
    (void)number_put(&(number_row){"14", 4u, 2u, 1u, EDITORIAL_PUB_LIVE_STATE});
    (void)number_put(&(number_row){"15", 4u, 1u, 2u, EDITORIAL_PUB_LIVE_STATE});
    (void)number_put(&(number_row){"16", 4u, 1u, 1u, EDITORIAL_PUB_FAILED_STATE});
    (void)number_put(&(number_row){"17", 6u, 1u, 1u, EDITORIAL_PUB_LIVE_STATE});
    check_before(test, own, "13");
}

static void t_number_of_a_replaced_post_is_free(ctest_t *test) {
    const publications_record *own;
    const publications_record *old;
    pub_follow_mark *mark = &number_follow.marks[0];
    memset(&number_book, 0, sizeof number_book);
    memset(&number_follow, 0, sizeof number_follow);
    own = number_put(&(number_row){"", 1u, 1u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE});
    old = number_put(&(number_row){"41", 1u, 2u, 1u, EDITORIAL_PUB_LIVE_STATE});
    memcpy(mark->pub_id, old->pub_id, EDITORIAL_ID_BYTES);
    number_follow.mark_count = 1u;
    mark->used = 1u;
    mark->channel = 1u;
    mark->state = PUB_FOLLOW_MARK_WITHDRAWN;
    CHECK(test, number_owner(own, "41") == old);
    mark->state = PUB_FOLLOW_MARK_SUPERSEDED;
    CHECK(test, number_owner(own, "41") == NULL);
}

CTEST_SUITE("pub_follow_number", {"of_a_live_post_has_an_owner", t_number_of_a_live_post_has_an_owner},
            {"of_a_replaced_post_is_free", t_number_of_a_replaced_post_is_free},
            {"before_is_the_newest_older_live_one", t_number_before_is_the_newest_older_live_one})
