#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/busy_words/busy_words.h"

enum { BUSY_WORDS_ROOM = 896, BUSY_WORDS_MOST = 128 };

typedef struct busy_words_row {
    posting_content_busy busy;
    const char *says;
} busy_words_row;

static char busy_words_room[BUSY_WORDS_ROOM];

static const char BUSY_WORDS_WAITS[] =
    "Refused: nothing was changed. A channel keeps its service while posts of it are under way. 1 waiting for their time."
    " Withdraw them, or wait until the events have begun. The first one: call show with post_id=ab010000000000000000000000000000.\n";
static const char BUSY_WORDS_LEAVES[] =
    "Refused: nothing was changed. A channel keeps its service while posts of it are under way. 2 withdrawn, but not yet deleted there."
    " The deletion must be done first; alerts says if a person has to help."
    " The first one: call show with post_id=ab010000000000000000000000000000.\n";
static const char BUSY_WORDS_ALL[] =
    "Refused: nothing was changed. A channel keeps its service while posts of it are under way. 128 waiting for their time."
    " 128 due, being sent, or with a lost answer. 128 online before the event, or without an event."
    " 128 withdrawn, but not yet deleted there. Withdraw them, or wait until the events have begun."
    " The deletion must be done first; alerts says if a person has to help."
    " The first one: call show with post_id=ab010000000000000000000000000000.\n";

static const busy_words_row BUSY_WORDS_ROWS[] = {
    {{.scheduled = 1, .first_post = {0xAB, 0x01}}, BUSY_WORDS_WAITS},
    {{.leaving = 2, .first_post = {0xAB, 0x01}}, BUSY_WORDS_LEAVES},
    {{.scheduled = BUSY_WORDS_MOST, .under_way = BUSY_WORDS_MOST, .live = BUSY_WORDS_MOST, .leaving = BUSY_WORDS_MOST, .first_post = {0xAB, 0x01}},
     BUSY_WORDS_ALL}
};

static void t_every_count_is_named(ctest_t *test) {
    for (size_t index = 0; index < sizeof BUSY_WORDS_ROWS / sizeof BUSY_WORDS_ROWS[0]; index++) {
        core_buf_t out;
        CHECK(test, core_buf_init(&out, busy_words_room, sizeof busy_words_room));
        CHECK(test, busy_words_refuse(&out, &BUSY_WORDS_ROWS[index].busy, "service"));
        CHECK_EQ_STR(test, core_buf_cstr(&out), BUSY_WORDS_ROWS[index].says);
    }
}

static void t_nothing_under_way_says_nothing(ctest_t *test) {
    const posting_content_busy none = {0};
    core_buf_t out;
    CHECK(test, core_buf_init(&out, busy_words_room, sizeof busy_words_room));
    CHECK(test, !busy_words_refuse(&out, &none, "service"));
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
}

CTEST_SUITE("busy_words",
            {"every_count_is_named", t_every_count_is_named},
            {"nothing_under_way_says_nothing", t_nothing_under_way_says_nothing})
