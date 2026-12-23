#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_event_texts/posting_event_texts.h"

enum { TEXTS_KIT_ROOM = 8 };

static char texts_kit_rooms[POSTING_EVENT_TEXTS_COUNT][TEXTS_KIT_ROOM];
static const unsigned char TEXTS_KIT_TAIL[] = "abcdefgh";

static void texts_kit_open(posting_event_texts_room rooms[POSTING_EVENT_TEXTS_COUNT]) {
    memset(texts_kit_rooms, 'z', sizeof texts_kit_rooms);
    for (size_t index = 0; index < POSTING_EVENT_TEXTS_COUNT; index++) {
        rooms[index] = (posting_event_texts_room){.text = texts_kit_rooms[index], .cap = TEXTS_KIT_ROOM};
    }
}

static void t_event_texts_are_cut_out_in_their_order(ctest_t *test) {
    posting_event_texts_head head = {.event_id = {1}, .bytes = {3, 0, 2, 0, 0, 0, 1}, .cut_fields = 0x7F};
    posting_event_texts_head read = posting_event_texts_head_of(&head);
    posting_event_texts_room rooms[POSTING_EVENT_TEXTS_COUNT];
    texts_kit_open(rooms);
    CHECK(test, posting_event_texts_valid(&read, rooms, 6));
    posting_event_texts_put(&read, rooms, TEXTS_KIT_TAIL);
    CHECK_EQ_STR(test, texts_kit_rooms[0], "abc");
    CHECK_EQ_STR(test, texts_kit_rooms[1], "");
    CHECK_EQ_STR(test, texts_kit_rooms[2], "de");
    CHECK_EQ_STR(test, texts_kit_rooms[6], "f");
    posting_event_texts_put(&read, rooms, NULL);
    CHECK_EQ_STR(test, texts_kit_rooms[0], "");
}

static void t_event_texts_broken_heads_are_refused(ctest_t *test) {
    posting_event_texts_head head = {.event_id = {1}, .bytes = {8}};
    posting_event_texts_room rooms[POSTING_EVENT_TEXTS_COUNT];
    texts_kit_open(rooms);
    CHECK(test, posting_event_texts_valid(&head, rooms, 8));
    CHECK(test, !posting_event_texts_valid(&head, rooms, 7));
    head.bytes[0] = 9;
    CHECK(test, !posting_event_texts_valid(&head, rooms, 9));
    head.bytes[0] = 0;
    head.cut_fields = 0x80;
    CHECK(test, !posting_event_texts_valid(&head, rooms, 0));
    head.cut_fields = 0;
    head.reserved[7] = 1;
    CHECK(test, !posting_event_texts_valid(&head, rooms, 0));
    head.reserved[7] = 0;
    head.event_id[0] = 0;
    CHECK(test, !posting_event_texts_valid(&head, rooms, 0));
}

CTEST_SUITE("posting_event_texts",
            {"are_cut_out_in_their_order", t_event_texts_are_cut_out_in_their_order},
            {"broken_heads_are_refused", t_event_texts_broken_heads_are_refused})
