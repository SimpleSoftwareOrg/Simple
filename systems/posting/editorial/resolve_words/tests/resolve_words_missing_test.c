#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

static const uint8_t RESOLVE_MISSING_PUB[EDITORIAL_ID_BYTES] = {0x30u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1u};
static char resolve_missing_room[1024];

static resolve_words_case resolve_missing_case(uint8_t next, uint8_t is_begun) {
    return (resolve_words_case){
        .pub_id = RESOLVE_MISSING_PUB,
        .place = {.channel = 2u},
        .text = core_str_from_cstr("Blue Party tonight"),
        .due = {.utc = 1800000000},
        .next = next,
        .person = 7u,
        .is_begun = is_begun,
        .is_moved = 0u
    };
}

static const char *resolve_missing_run(void (*writer)(posting_view_buf *, const resolve_words_case *),
                                       const resolve_words_case *item) {
    posting_view_buf buf = {.data = resolve_missing_room, .cap = sizeof resolve_missing_room - 1u};
    memset(resolve_missing_room, 0, sizeof resolve_missing_room);
    writer(&buf, item);
    resolve_missing_room[buf.used] = '\0';
    return resolve_missing_room;
}

static void t_resolve_missing_online_variants(ctest_t *test) {
    resolve_words_case item = resolve_missing_case(RESOLVE_WORDS_NEXT_NONE, 0u);
    CHECK_EQ_STR(test, resolve_missing_run(resolve_words_missing_online, &item),
                 "Noted, on the word of person 7: the message is online. Simple has changed nothing on the channel. "
                 "If a later look does not find the message either, the alert comes back.");
    item.next = RESOLVE_WORDS_NEXT_APPROVE;
    CHECK_EQ_STR(test, resolve_missing_run(resolve_words_missing_online, &item),
                 "Noted, on the word of person 7: the message is online. Simple has changed nothing on the channel. "
                 "If a later look does not find the message either, the alert comes back. "
                 "The new text can be approved again.");
    item.next = RESOLVE_WORDS_NEXT_EDIT;
    CHECK_EQ_STR(test, resolve_missing_run(resolve_words_missing_online, &item),
                 "Noted, on the word of person 7: the message is online. Simple has changed nothing on the channel. "
                 "If a later look does not find the message either, the alert comes back. "
                 "The new text needs edit and approve.");
}

static void t_resolve_missing_look_and_refuse(ctest_t *test) {
    resolve_words_case item = resolve_missing_case(RESOLVE_WORDS_NEXT_NONE, 0u);
    const char *look_ahead = resolve_missing_run(resolve_words_missing_look, &item);
    CHECK(test, strstr(look_ahead, "How to check: open channel 2") != NULL);
    CHECK(test, strstr(look_ahead, "If it is there, call resolve with outcome \"online\". "
                                   "If it is really gone, call withdraw, then edit, approve and schedule: "
                                   "it goes out as a new post.") != NULL);
    CHECK_EQ_STR(test, resolve_missing_run(resolve_words_missing_refuse, &item),
                 "Nothing changed: Simple already takes this message for gone. "
                 "If it is really gone, call withdraw, then edit, approve and schedule: it goes out as a new post.");
    item.is_begun = 1u;
    CHECK(test, strstr(resolve_missing_run(resolve_words_missing_look, &item),
                       "If it is there, call resolve with outcome \"online\". "
                       "If it is really gone, call withdraw.") != NULL);
    CHECK_EQ_STR(test, resolve_missing_run(resolve_words_missing_refuse, &item),
                 "Nothing changed: Simple already takes this message for gone. "
                 "If it is really gone, call withdraw.");
}

static void t_resolve_missing_closed_and_say(ctest_t *test) {
    resolve_words_case item = resolve_missing_case(RESOLVE_WORDS_NEXT_NONE, 0u);
    posting_view_buf buf = {.data = resolve_missing_room, .cap = sizeof resolve_missing_room - 1u};
    memset(resolve_missing_room, 0, sizeof resolve_missing_room);
    resolve_words_missing_closed(&buf);
    resolve_missing_room[buf.used] = '\0';
    CHECK_EQ_STR(test, resolve_missing_room,
                 "Nothing changed: the service itself says that it has no such post, and Simple has closed it. "
                 "If you see the message on the channel all the same, delete it there by hand before a new post "
                 "goes out.");
    buf = (posting_view_buf){.data = resolve_missing_room, .cap = sizeof resolve_missing_room - 1u};
    CHECK(test, !resolve_words_missing_say(&buf, &item, true, true));
    buf = (posting_view_buf){.data = resolve_missing_room, .cap = sizeof resolve_missing_room - 1u};
    CHECK(test, resolve_words_missing_say(&buf, &item, false, true));
    buf = (posting_view_buf){.data = resolve_missing_room, .cap = sizeof resolve_missing_room - 1u};
    CHECK(test, !resolve_words_missing_say(&buf, &item, false, false));
}

typedef struct resolve_missing_stay_case {
    resolve_words_stay why;
    uint8_t is_beside;
    uint8_t reserved[3];
    const char *expected;
} resolve_missing_stay_case;

static const resolve_missing_stay_case RESOLVE_MISSING_STAY_CASES[4] = {
    {RESOLVE_WORDS_STAY_LEFT, 0u, {0},
     "Simple has not deleted this message. Look at the channel: if the message is still there, delete it there by hand,"
     " then call resolve with pub_id=30000000000000000000000000000001 and outcome \"not_online\". Until then the message"
     " counts as online."},
    {RESOLVE_WORDS_STAY_LOST, 0u, {0},
     "The channel's answer to the deletion of this message was lost. Look at the channel: if the message is still there,"
     " delete it there by hand, then call resolve with pub_id=30000000000000000000000000000001 and outcome"
     " \"not_online\". Until then the message counts as online."},
    {RESOLVE_WORDS_STAY_REFUSED, 0u, {0},
     "The channel refused to delete this message. Look at the channel: if the message is still there, delete it there by"
     " hand, then call resolve with pub_id=30000000000000000000000000000001 and outcome \"not_online\". Until then the"
     " message counts as online."},
    {RESOLVE_WORDS_STAY_NOT_FOUND, 1u, {0},
     "the channel does not find this message, but a person saw it: look there; if the message is still there, delete it"
     " there by hand, then call resolve with pub_id=30000000000000000000000000000001 and outcome \"not_online\". Until"
     " then the message counts as online. Do not call withdraw, it takes down the new text."}};

static void t_resolve_words_stay_table_keeps_other_reasons_and_replaces_not_found(ctest_t *test) {
    for (size_t index = 0u; index < 4u; index++) {
        posting_view_buf buf = {.data = resolve_missing_room, .cap = sizeof resolve_missing_room - 1u};
        const resolve_missing_stay_case *item = &RESOLVE_MISSING_STAY_CASES[index];
        memset(resolve_missing_room, 0, sizeof resolve_missing_room);
        resolve_words_stays(&buf, &(resolve_words_old){
                                      .pub_id = RESOLVE_MISSING_PUB,
                                      .why = item->why,
                                      .is_beside = item->is_beside});
        resolve_missing_room[buf.used] = '\0';
        CHECK_EQ_STR(test, resolve_missing_room, item->expected);
    }
}

CTEST_SUITE("resolve_words_missing",
            {"stay_table_keeps_other_reasons_and_replaces_not_found", t_resolve_words_stay_table_keeps_other_reasons_and_replaces_not_found},
            {"online_variants", t_resolve_missing_online_variants},
            {"look_and_refuse", t_resolve_missing_look_and_refuse},
            {"closed_and_say", t_resolve_missing_closed_and_say})
