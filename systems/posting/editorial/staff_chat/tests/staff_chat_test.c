#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_inputs/editorial_inputs.h"
#include "systems/posting/editorial/staff_chat/staff_chat.h"

static const int64_t STAFF = -1001234567890;
static posting_route_table chat_places;

static core_str_t text_of(const char *text) { return (core_str_t){.ptr = text, .len = strlen(text)}; }

static posting_route_ids ids_of(uint8_t kind, const char *text) {
    posting_route_ids ids = {.present = 1u, .count = 2u, .channel = 1u};
    size_t len = strlen(text);
    ids.items[0] = (posting_route_id){.kind = EDITORIAL_ROUTE_ID_KIND_MAX, .len = 1u, .value = "x"};
    ids.items[1].kind = kind;
    memcpy(&ids.items[1].len, &len, sizeof ids.items[1].len);
    memcpy(ids.items[1].value, text, len);
    return ids;
}

static void t_staff_chat_takes_one_form_only(ctest_t *test) {
    static const char *const wrong[] = {
        "", "0", "1234567890", "-", "-0", "-01234567890", "1001234567890", "-10012345678901", "-1000000000000",
        "-2001234567890", "-01001234567890", "@winter_ball", "t.me/c/1234567890/4", "https://t.me/c/1234567890", "-100123456789/",
        "-10012345678..", "-1001234567%2e", "-100123456789?", "-100123456789 ", " -100123456789", "-100123456789\n", "-100123456789O",
        "+1001234567890", "--100123456789", "-1001234567.90",
    };
    int64_t chat = 0;
    CHECK(test, staff_chat_read(text_of("-1001234567890"), &chat));
    CHECK_EQ_I64(test, chat, STAFF);
    CHECK(test, staff_chat_read(text_of("-1234567890"), &chat) && chat == -1234567890);
    CHECK(test, staff_chat_read(text_of("-1"), &chat) && chat == -1);
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        chat = 7;
        CHECK_EQ_STR(test, staff_chat_read(text_of(wrong[index]), &chat) ? wrong[index] : "refused", "refused");
        CHECK_EQ_I64(test, chat, 7);
    }
    CHECK(test, !staff_chat_read((core_str_t){.ptr = "-100123456789\0", .len = 14u}, &chat));
    CHECK(test, !staff_chat_read((core_str_t){.ptr = NULL, .len = 14u}, &chat));
}

static void t_staff_chat_compares_numbers_not_letters(ctest_t *test) {
    CHECK_EQ_U64(test, staff_chat_check(text_of("-1001234567890"), STAFF), STAFF_CHAT_SAME);
    CHECK_EQ_U64(test, staff_chat_check(text_of("-01001234567890"), STAFF), STAFF_CHAT_SAME);
    CHECK_EQ_U64(test, staff_chat_check(text_of("-1001234567891"), STAFF), STAFF_CHAT_FREE);
    CHECK_EQ_U64(test, staff_chat_check(text_of("1001234567890"), STAFF), STAFF_CHAT_FREE);
    CHECK_EQ_U64(test, staff_chat_check(text_of("@winter_ball"), STAFF), STAFF_CHAT_NAMED);
    CHECK_EQ_U64(test, staff_chat_check(text_of("-0000000001001234567890"), STAFF), STAFF_CHAT_NAMED);
    CHECK_EQ_U64(test, staff_chat_check(text_of("@winter_ball"), 0), STAFF_CHAT_FREE);
    CHECK_EQ_U64(test, staff_chat_check(text_of(""), STAFF), STAFF_CHAT_FREE);
}

static void t_staff_chat_looks_at_every_place(ctest_t *test) {
    posting_route_ids *const slots[] = {&chat_places.channel_route_ids[0], &chat_places.channel_route_ids[POSTING_ROUTE_CHANNELS - 1],
                                        &chat_places.route_slot_ids[0], &chat_places.route_slot_ids[POSTING_ROUTE_ROUTES - 1]};
    for (size_t index = 0; index < sizeof slots / sizeof slots[0]; index++) {
        memset(&chat_places, 0, sizeof chat_places);
        CHECK_EQ_U64(test, staff_chat_meets(&chat_places, STAFF), STAFF_CHAT_FREE);
        *slots[index] = ids_of(EDITORIAL_ROUTE_ID_CHAT, "-1001234567890");
        CHECK_EQ_U64(test, staff_chat_meets(&chat_places, STAFF), STAFF_CHAT_SAME);
        CHECK_EQ_U64(test, staff_chat_meets(&chat_places, STAFF - 1), STAFF_CHAT_FREE);
        *slots[index] = ids_of(EDITORIAL_ROUTE_ID_CHAT, "@winter_ball");
        CHECK_EQ_U64(test, staff_chat_meets(&chat_places, STAFF), STAFF_CHAT_NAMED);
        *slots[index] = ids_of(EDITORIAL_ROUTE_ID_CHAT + 1, "winter-page");
        CHECK_EQ_U64(test, staff_chat_meets(&chat_places, STAFF), STAFF_CHAT_FREE);
    }
}

static void t_staff_chat_the_same_place_is_worse_than_a_name(ctest_t *test) {
    memset(&chat_places, 0, sizeof chat_places);
    chat_places.channel_route_ids[0] = ids_of(EDITORIAL_ROUTE_ID_CHAT, "@winter_ball");
    chat_places.route_slot_ids[3] = ids_of(EDITORIAL_ROUTE_ID_CHAT, "-1001234567890");
    CHECK_EQ_U64(test, staff_chat_meets(&chat_places, STAFF), STAFF_CHAT_SAME);
    chat_places.route_slot_ids[3] = ids_of(EDITORIAL_ROUTE_ID_CHAT, "-1001234567891");
    CHECK_EQ_U64(test, staff_chat_meets(&chat_places, STAFF), STAFF_CHAT_NAMED);
}

CTEST_SUITE("staff_chat",
            {"takes_one_form_only", t_staff_chat_takes_one_form_only},
            {"compares_numbers_not_letters", t_staff_chat_compares_numbers_not_letters},
            {"looks_at_every_place", t_staff_chat_looks_at_every_place},
            {"the_same_place_is_worse_than_a_name", t_staff_chat_the_same_place_is_worse_than_a_name})
